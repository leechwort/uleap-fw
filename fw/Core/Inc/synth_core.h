#ifndef SYNTH_CORE_H
#define SYNTH_CORE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "cmsis_os2.h"
#include "sequencer.h"   /* NoteEvent */

/**
 * @brief FreeRTOS message queues — one per instrument track.
 *        g_note_queues[0] = Track 0 (tCycle melody)
 *        g_note_queues[1] = Track 1 (tPBSaw pad)
 *        Created in Synth_Task().
 */
extern osMessageQueueId_t g_note_queues[MAX_TRACKS];

/**
 * @brief Initialize the synthesizer (LEAF, oscillators, DMA, queue).
 *        Call this before starting the FreeRTOS scheduler.
 */
void Synth_Init(void);

/**
 * @brief The main synthesizer task loop.
 *        Handles audio buffer generation and consumes NoteEvents.
 */
void Synth_Task(void *argument);

#ifdef __cplusplus
}
#endif

#endif // SYNTH_CORE_H
