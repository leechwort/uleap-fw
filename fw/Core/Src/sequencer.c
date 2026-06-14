/*
 * sequencer.c — Step sequencer for synthesizer
 *
 * Posts NoteEvent messages to synth_core via FreeRTOS message queues.
 * Track 0: melody (tCycle)
 * Track 1: bass/pad (tPBSaw)
 */

#include "sequencer.h"
#include "cmsis_os2.h"
#include <stdio.h>

/* Simple note frequencies (Hz) for melody track */
static const float melody_notes[] = {
    440.0f,   /* A4 */
    494.0f,   /* B4 */
    523.3f,   /* C5 */
    587.3f,   /* D5 */
    659.3f,   /* E5 */
    0.0f      /* rest */
};

static const int melody_pattern[] = {
    0, 2, 4, 5,  /* A4, C5, E5, D5 */
    5, 4, 2, 0,  /* D5, E5, C5, A4 */
};
static const int melody_durations[] = {
    300, 300, 300, 300,
    300, 300, 300, 300,
};

/* Bass track — single note (low frequency) */
static const float bass_note = 110.0f;  /* A2 */
static const int bass_pattern[] = {
    0, 0,  /* two beats */
};
static const int bass_durations[] = {
    1000, 1000,
};

void Sequencer_Init(void)
{
    /* Nothing to initialize before kernel start */
}

void Sequencer_Task(void *argument)
{
    (void)argument;

    /* Wait until Synth_Task has created the queues */
    printf("[SEQ] Waiting for queue...\n");
    while (g_note_queues[0] == NULL)
        osDelay(1);
    printf("[SEQ] Queue ready, starting melody\n");

    int step = 0;
    int pattern_len = sizeof(melody_pattern) / sizeof(melody_pattern[0]);

    for (;;) {
        int note_idx = melody_pattern[step % pattern_len];
        int duration = melody_durations[step % pattern_len];

        if (melody_notes[note_idx] > 0.0f) {
            /* Note ON */
            NoteEvent on_evt = {
                .velocity     = 100,
                .note_count   = 1,
                .frequencies  = {melody_notes[note_idx], 0, 0, 0}
            };
            printf("[SEQ] Note ON: freq=%.1f Hz, vel=100\n", melody_notes[note_idx]);
            osMessageQueuePut(g_note_queues[0], &on_evt, 0U, 0U);
        }

        osDelay(duration);

        /* Note OFF */
        NoteEvent off_evt = {
            .velocity    = 0,
            .note_count  = 0,
        };
        printf("[SEQ] Note OFF\n");
        osMessageQueuePut(g_note_queues[0], &off_evt, 0U, 0U);

        step++;
    }
}

void Sequencer_Task2(void *argument)
{
    (void)argument;

    /* Wait until Synth_Task has created the queues */
    while (g_note_queues[1] == NULL)
        osDelay(1);

    int step = 0;
    int pattern_len = sizeof(bass_pattern) / sizeof(bass_pattern[0]);

    for (;;) {
        int duration = bass_durations[step % pattern_len];

        /* Bass NOTE ON */
        NoteEvent on_evt = {
            .velocity    = 80,
            .note_count  = 1,
            .frequencies = {bass_note, 0, 0, 0}
        };
        osMessageQueuePut(g_note_queues[1], &on_evt, 0U, 0U);

        osDelay(duration);

        /* Bass NOTE OFF */
        NoteEvent off_evt = {
            .velocity   = 0,
            .note_count = 0,
        };
        osMessageQueuePut(g_note_queues[1], &off_evt, 0U, 0U);

        step++;
    }
}
