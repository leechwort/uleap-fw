#include "synth_core.h"
#include "sequencer.h"
#include "effects.h"
#include "leaf.h"
#include "leaf-envelopes.h"
#include "utils.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "cmsis_os2.h"

/* ---------------------------------------------------------------------------
 * Constants
 * --------------------------------------------------------------------------*/
#define SAMPLERATE        44000
#define LEAF_MEMPOOL_SIZE  30000
#define DMA_BUFFER_SIZE    8192   /* Total DMA buffer size (must be even) */
#define MAX_POLYPHONY      4      /* Maximum simultaneous oscillator voices */

/* ---------------------------------------------------------------------------
 * LEAF
 * --------------------------------------------------------------------------*/
static char mempool[LEAF_MEMPOOL_SIZE];
LEAF leaf;

/* ---------------------------------------------------------------------------
 * Track 0 — tCycle melody
 * --------------------------------------------------------------------------*/
static tCycle        *osc[MAX_POLYPHONY];
static uint8_t        osc_count = 0;
static tHybridADSR   *env;

/* ---------------------------------------------------------------------------
 * Track 1 — t808Kick drum (self-contained, triggered via NoteEvent.velocity)
 * --------------------------------------------------------------------------*/
static t808KickSmall *kick;

/* Shared */
static tTriLFO       *lfo;
static tSVF          *filter;

/* ---------------------------------------------------------------------------
 * Queue array — one per track
 * --------------------------------------------------------------------------*/
osMessageQueueId_t g_note_queues[MAX_TRACKS];

static float rnd_func(void)
{
    return ((float)rand() / (float)RAND_MAX);
}

/* ---------------------------------------------------------------------------
 * DMA double-buffer
 * --------------------------------------------------------------------------*/
static uint16_t dma_buffer[DMA_BUFFER_SIZE];

volatile uint8_t  need_samples          = 0;
volatile uint32_t buffer_overrun_count  = 0;
volatile uint32_t half_complete_count   = 0;
volatile uint32_t full_complete_count   = 0;
volatile uint32_t buffers_filled_count  = 0;

/* Queue shared with the sequencer */
osMessageQueueId_t g_note_queue = NULL;

extern I2S_HandleTypeDef hi2s1;

/* ---------------------------------------------------------------------------
 * DMA callbacks
 * --------------------------------------------------------------------------*/
void I2S_TxHalfCpltCallback(I2S_HandleTypeDef *hi2s)
{
    half_complete_count++;
    if (need_samples == 0)
        need_samples = 1;   /* fill first half */
    else
        buffer_overrun_count++;
}

void I2S_TxCpltCallback(I2S_HandleTypeDef *hi2s)
{
    full_complete_count++;
    if (need_samples == 0)
        need_samples = 2;   /* fill second half */
    else
        buffer_overrun_count++;
}

/* ---------------------------------------------------------------------------
 * Synth_Init
 * --------------------------------------------------------------------------*/
void Synth_Init(void)
{
    /* Stop any previous I2S transfers (from blocking tests) */
    HAL_I2S_DMAStop(&hi2s1);
    //HAL_I2S_DMAStop(&hi2s1);
    HAL_Delay(10);

    LEAF_init(&leaf, SAMPLERATE, mempool, LEAF_MEMPOOL_SIZE, &rnd_func);

    for (int v = 0; v < MAX_POLYPHONY; v++) {
        tCycle_init(&osc[v], &leaf);
        tCycle_setFreq(osc[v], 440.0f);
    }

    tTriLFO_init(&lfo, &leaf);
    tTriLFO_setFreq(lfo, 0.5f);

    tSVF_init(&filter, SVFTypeLowpass, 400.0f, 3.0f, &leaf);

    tHybridADSR_init(&env,  5.0f, 80.0f, 0.7f, 150.0f, &leaf);

    /* Track 1: 808 kick (table-free variant) */
    t808KickSmall_init(&kick, &leaf);
    t808KickSmall_setToneFreq(kick, 55.0f);
    t808KickSmall_setToneDecay(kick, 600.0f);   /* ms — tADSRS decay unit */

    Effects_Init();

    HAL_GPIO_WritePin(AUDIO_MUTE_CONTROL_GPIO_Port, AUDIO_MUTE_CONTROL_Pin, GPIO_PIN_SET);
    HAL_Delay(10);

    HAL_I2S_RegisterCallback(&hi2s1, HAL_I2S_TX_COMPLETE_CB_ID,      I2S_TxCpltCallback);
    HAL_I2S_RegisterCallback(&hi2s1, HAL_I2S_TX_HALF_COMPLETE_CB_ID, I2S_TxHalfCpltCallback);

    /* Pre-fill buffer with silence */
    memset(dma_buffer, 0, sizeof(dma_buffer));

    if (HAL_I2S_Transmit_DMA(&hi2s1, dma_buffer, DMA_BUFFER_SIZE) != HAL_OK)
        Error_Handler();
}

/* ---------------------------------------------------------------------------
 * Synth_Task
 * --------------------------------------------------------------------------*/
void Synth_Task(void *argument)
{
    for (int t = 0; t < MAX_TRACKS; t++)
        g_note_queues[t] = osMessageQueueNew(8, sizeof(NoteEvent), NULL);

    while (1)
    {
        /* --- Track 0: consume NoteEvent (tCycle melody) ------------------- */
        NoteEvent evt;
        if (osMessageQueueGet(g_note_queues[0], &evt, NULL, 0U) == osOK)
        {
            if (evt.velocity > 0 && evt.note_count > 0)
            {
                printf("[SYNTH] Note ON: freq=%.1f Hz, vel=%d\n", evt.frequencies[0], evt.velocity);
                osc_count = (evt.note_count < MAX_POLYPHONY)
                            ? evt.note_count : MAX_POLYPHONY;
                for (uint8_t v = 0; v < osc_count; v++)
                    tCycle_setFreq(osc[v], evt.frequencies[v]);
                tHybridADSR_on(env, evt.velocity / 127.0f);
            }
            else
            {
                printf("[SYNTH] Note OFF\n");
                tHybridADSR_off(env);
            }
        }

        /* --- Track 1: consume NoteEvent (t808Kick trigger) --------------- */
        NoteEvent pad_evt;
        if (osMessageQueueGet(g_note_queues[1], &pad_evt, NULL, 0U) == osOK)
        {
            if (pad_evt.velocity > 0)
                t808KickSmall_on(kick, pad_evt.velocity / 127.0f);
            /* velocity == 0 (note-off): kick self-decays, nothing to do */
        }

        /* --- Fill DMA buffer half when requested -------------------------- */
        if (need_samples != 0)
        {
            uint8_t  half      = need_samples;
            need_samples       = 0;
            uint32_t num_frames = DMA_BUFFER_SIZE / 4;
            uint16_t *write_ptr = (half == 1) ? dma_buffer
                                               : dma_buffer + DMA_BUFFER_SIZE / 2;

            for (uint32_t f = 0; f < num_frames; f++)
            {
                /* LFO → filter cutoff sweep (100–8000 Hz) */
                float lfo_val = tTriLFO_tick(lfo);
                float cutoff  = 4050.0f + lfo_val * 3950.0f;
                tSVF_setFreq(filter, cutoff);

                /* Track 0: tCycle melody */
                float env_out = tHybridADSR_tick(env);
                float osc_out = 0.0f;
                uint8_t voices = (osc_count > 0) ? osc_count : 1;
                for (uint8_t v = 0; v < voices; v++)
                    osc_out += tCycle_tick(osc[v]);
                osc_out *= (1.0f / (float)voices) * env_out;

                /* Track 1: t808KickSmall — always ticking, self-enveloped */
                float kick_out = t808KickSmall_tick(kick);

                /* Mix tracks (melody 65%, kick 35%) then filter + effects */
                //float mixed    = osc_out * 0.65f + kick_out * 0.65f;
                //float mixed = kick_out;
                float filtered = tSVF_tickLP(filter, 0.55*osc_out);
                float sample   = Effects_Process(filtered) + kick_out * 0.55f;
                //float sample = kick_out;

                int16_t out = (int16_t)(sample * 32767.0f * 0.50f);
                write_ptr[f * 2 + 0] = (uint16_t)out;
                write_ptr[f * 2 + 1] = (uint16_t)out;
            }

            buffers_filled_count++;
        }

        /* Yield so equal-priority tasks (sequencer) get CPU time.
         * osDelay(1) blocks for one tick (1ms) — audio half-buffer is ~46ms
         * at 44kHz / 8192 samples, so this adds no audible latency. */
        osDelay(1);
    }
}
