/* sequencer.h ---------------------------------------------------------------
 * Step sequencer module.
 *
 * The note sequence is defined internally in sequencer.cpp using Gingoduino.
 * Posts NoteEvent messages to synth_core via a FreeRTOS message queue.
 * The sequencer runs in its own RTOS task.
 * ---------------------------------------------------------------------------*/
#ifndef SEQUENCER_H
#define SEQUENCER_H

#include <stdint.h>
#include "cmsis_os2.h"

/* ---------------------------------------------------------------------------
 * Polyphony limit — must match MAX_POLYPHONY in synth_core.c
 * --------------------------------------------------------------------------*/
#define MAX_POLYPHONY 4

/* ---------------------------------------------------------------------------
 * Track count — number of independent instrument tracks
 * --------------------------------------------------------------------------*/
#define MAX_TRACKS    2

/* ---------------------------------------------------------------------------
 * NoteEvent – sent from sequencer to synth core.
 * Plain C struct so synth_core.c (compiled as C) can use it directly.
 * note_count == 0  →  note-off
 * note_count == 1  →  monophonic note-on
 * note_count  > 1  →  chord note-on (up to MAX_POLYPHONY voices)
 * --------------------------------------------------------------------------*/
typedef struct {
    uint8_t  velocity;                    /* 0 = note-off, 1-127 = note-on       */
    uint8_t  note_count;                  /* number of active frequencies         */
    float    frequencies[MAX_POLYPHONY];  /* Hz per voice, Gingoduino-computed    */
} NoteEvent;

/* ---------------------------------------------------------------------------
 * Queue handle – created by Synth_Task(), written by Sequencer_Task().
 * --------------------------------------------------------------------------*/
#ifdef __cplusplus
extern "C" {
#endif

extern osMessageQueueId_t g_note_queues[MAX_TRACKS];

void Sequencer_Init(void);
void Sequencer_Task(void *argument);   /* Track 0: tCycle melody   */
void Sequencer_Task2(void *argument);  /* Track 1: tPBSaw pad      */

#ifdef __cplusplus
}
#endif

#endif /* SEQUENCER_H */
