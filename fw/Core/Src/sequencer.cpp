/* sequencer.cpp -------------------------------------------------------------
 * Step sequencer using the Gingoduino music-theory engine.
 *
 * The sequence is built at runtime from GingoNote + GingoDuration objects.
 * Gingoduino handles pitch / MIDI / timing maths; we just post NoteEvents
 * to the synth core via the g_note_queue FreeRTOS message queue.
 * ---------------------------------------------------------------------------*/

#include "sequencer.h"

/* Gingoduino */
#include "Gingoduino.h"

/* C runtime */
#include <stddef.h>
#include <new>         /* placement new */

using namespace gingoduino;

/* ---------------------------------------------------------------------------
 * Static-storage Gingoduino objects — NOT on the task stack.
 * Initialized lazily inside Sequencer_Task to avoid static-init-order issues.
 * GingoSequence with GINGODUINO_MAX_EVENTS events; safe in BSS/data. */
static uint8_t        s_seq_buf[sizeof(GingoSequence)];
static GingoSequence* s_seq = nullptr;

/* Track 1 (tPBSaw pad) */
static uint8_t        s_pad_buf[sizeof(GingoSequence)];
static GingoSequence* s_pad = nullptr;

/* ---------------------------------------------------------------------------
 * Sequence definition
 *
 * Using GingoEvent::noteEvent / rest factory helpers.
 * GingoTempo(130) → 130 BPM → quarter = 461 ms
 * --------------------------------------------------------------------------*/
static void build_sequence(GingoSequence& seq)
{
    const GingoDuration whole("whole");
    const GingoDuration eighth("eighth");

    /* Chords (polyphonic) */
    seq.add(GingoEvent::chordEvent(GingoChord("Am"), whole, 2, 120));
    seq.add(GingoEvent::chordEvent(GingoChord("Fm"),  whole, 2, 80));
    seq.add(GingoEvent::chordEvent(GingoChord("Em"), whole, 3, 100));
    seq.add(GingoEvent::chordEvent(GingoChord("Bm"),  whole, 2, 80));
}

/* ---------------------------------------------------------------------------
 * Track 1: 808 kick on every half note.
 * We use noteEvent (single note) to carry the trigger — frequency is unused,
 * velocity > 0 means "hit kick", velocity == 0 means note-off (ignored).
 * --------------------------------------------------------------------------*/
static void build_drum_sequence(GingoSequence& seq)
{
    const GingoDuration half("half");

    /* 8 hits per 4-bar loop (one per half note), velocity 100 */
    for (int i = 0; i < 8; i++)
        seq.add(GingoEvent::noteEvent(GingoNote("C"), half, 1, 100));
}

/* ---------------------------------------------------------------------------
 * Sequencer_Init  (called before osKernelStart — nothing to do here)
 * --------------------------------------------------------------------------*/
void Sequencer_Init(void)
{
    /* Sequence is built inline in Sequencer_Task; nothing to pre-init. */
}

/* ---------------------------------------------------------------------------
 * Sequencer_Task
 * --------------------------------------------------------------------------*/
void Sequencer_Task(void *argument)
{
    (void)argument;

    /* Wait until Synth_Task has created the queues */
    while (g_note_queues[0] == NULL)
        osDelay(1);

    /* Construct GingoSequence in static storage (placement new avoids heap
     * and sidesteps the static-init-order problem entirely) */
    GingoTempo   tempo(80.0f);
    GingoTimeSig timeSig(4, 4);
    s_seq = new (s_seq_buf) GingoSequence(tempo, timeSig);
    build_sequence(*s_seq);

    const float ms_per_beat = tempo.msPerBeat();

    for (;;)
    {
        for (uint8_t i = 0; i < s_seq->size(); i++)
        {
            const GingoEvent& evt = s_seq->at(i);
            const float step_ms  = evt.duration().beats() * ms_per_beat;
            const float gate_ms  = (evt.type() == EVENT_REST) ? 0.0f
                                   : step_ms * 0.80f;   /* 80 % gate */

            /* --- Note ON -------------------------------------------------- */
            if (evt.type() == EVENT_NOTE)
            {
                NoteEvent on_evt = {};
                on_evt.velocity       = evt.velocity();
                on_evt.note_count     = 1;
                on_evt.frequencies[0] = evt.frequency();
                osMessageQueuePut(g_note_queues[0], &on_evt, 0U, 0U);
            }
            else if (evt.type() == EVENT_CHORD)
            {
                /* Extract all chord notes via Gingoduino */
                GingoNote chord_notes[MAX_POLYPHONY];
                uint8_t n = evt.chord().notes(chord_notes, MAX_POLYPHONY);

                NoteEvent on_evt = {};
                on_evt.velocity   = evt.velocity();
                on_evt.note_count = n;
                for (uint8_t v = 0; v < n; v++)
                    on_evt.frequencies[v] = chord_notes[v].frequency((int8_t)evt.octave());
                osMessageQueuePut(g_note_queues[0], &on_evt, 0U, 0U);
            }

            /* Hold for gate time */
            if (gate_ms > 0.0f)
                osDelay((uint32_t)gate_ms);

            /* --- Note OFF ------------------------------------------------- */
            {
                NoteEvent off_evt = {};   /* velocity=0, note_count=0 → note-off */
                osMessageQueuePut(g_note_queues[0], &off_evt, 0U, 0U);
            }

            /* Gap: remainder of step */
            const uint32_t gap_ms = (uint32_t)(step_ms - gate_ms);
            if (gap_ms > 0)
                osDelay(gap_ms);
        }
    }
}

/* ---------------------------------------------------------------------------
 * Sequencer_Task2  —  Track 1: tPBSaw pad (posts to g_note_queues[1])
 * Shares the same tempo/time-signature as Task 0, but runs independently.
 * --------------------------------------------------------------------------*/
void Sequencer_Task2(void *argument)
{
    (void)argument;

    /* Wait until Synth_Task has created the queues */
    while (g_note_queues[1] == NULL)
        osDelay(1);

    GingoTempo   tempo(80.0f);
    GingoTimeSig timeSig(4, 4);
    s_pad = new (s_pad_buf) GingoSequence(tempo, timeSig);
    build_drum_sequence(*s_pad);

    const float ms_per_beat = tempo.msPerBeat();

    for (;;)
    {
        for (uint8_t i = 0; i < s_pad->size(); i++)
        {
            const GingoEvent& evt = s_pad->at(i);
            const float step_ms  = evt.duration().beats() * ms_per_beat;

            /* --- Kick trigger (note-on carries velocity, freq unused) ----- */
            if (evt.type() == EVENT_NOTE)
            {
                NoteEvent on_evt = {};
                on_evt.velocity   = evt.velocity();
                on_evt.note_count = 1;
                osMessageQueuePut(g_note_queues[1], &on_evt, 0U, 0U);
            }

            /* Hold for the full step (kick self-decays, no gate needed) */
            osDelay((uint32_t)step_ms);
        }
    }
}
