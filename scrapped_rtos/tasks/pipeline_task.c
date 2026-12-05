#include "pipeline_task.h"
#include "../ipc/queues.h"
#include "../ipc/frame_pool.h"
#include "../config/freertos_config.h"
#include "../../../phase1/brain/sensor_schema.h"
#include "../../../phase1/brain/schema_registry.h"
#include "../../../phase1/brain/aggregator.h"
#include "../../../phase1/brain/framer.h"
#include "../../../phase1/brain/crc16.h"
#include "../../../phase1/brain/adaptive_controller.h"
#include "../../../phase1/hands/hal_stub.h"

#ifdef FREERTOS_BUILD
#  include "FreeRTOS.h"
#  include "task.h"
#  include "queue.h"
#endif

#include <stdio.h>
#include <string.h>

// =============================================================================
// pipeline_task implementation
// =============================================================================

// Per-sensor aggregation state (statically allocated)
static FloatAggState dht22_temp_agg;
static FloatAggState dht22_hum_agg;
static IntAggState   ldr_agg;

// Adaptive controller — occupancy fed by frame pool usage
static AdaptiveController ctrl;

// Monotonic frame counter
static uint16_t seq_num = 0;

// Drop counter (pool exhausted events)
static uint32_t pool_drops = 0;

// ---------- Pack, COBS encode, and post a frame to TX queue ----------
static void post_frame(uint8_t schema_id, float val_f, int32_t val_i,
                       bool is_float, uint8_t flags) {
    FrameSlot *slot = frame_pool_acquire();
    if (!slot) {
        pool_drops++;
        printf("[pipeline] WARN: frame pool exhausted — drop #%lu\n",
               (unsigned long)pool_drops);
        return;
    }

    sensor_frame_fixed_t frame;
    frame_pack_fixed(&frame, schema_id, seq_num++,
                     HAL_GetTick(), val_f, val_i, is_float, flags);

    size_t cobs_len = 0;
    FrameResult r = cobs_encode((const uint8_t *)&frame, sizeof(frame),
                                 slot->data, FRAME_POOL_SLOT_SIZE, &cobs_len);
    if (r != FRAME_OK) {
        frame_pool_release(slot);
        return;
    }
    slot->length = (uint32_t)cobs_len;

#ifdef FREERTOS_BUILD
    FrameRef ref = { .slot = slot };
    if (xQueueSend(tx_frame_queue, &ref, 0) != pdTRUE) {
        // TX queue full — release slot and count drop
        frame_pool_release(slot);
        pool_drops++;
    }
#else
    // PC: just release immediately (no TX task running)
    printf("[pipeline] frame schema_id=%u seq=%u len=%lu\n",
           schema_id, seq_num - 1, (unsigned long)cobs_len);
    frame_pool_release(slot);
#endif

    // Update adaptive controller with pool pressure
    ctrl_update_occupancy(&ctrl, frame_pool_in_use());
}

// ---------- Process one RawReading ----------
#ifndef FREERTOS_BUILD
__attribute__((unused))
#endif
static void process_reading(const RawReading *r) {
    SensorSchema *schema = registry_get(r->schema_id);
    if (!schema) return;

    ValidationResult vr;
    if (r->is_float) {
        vr = schema_validate(schema, &r->value.f, r->timestamp);
    } else {
        vr = schema_validate(schema, &r->value.i, r->timestamp);
    }

    if (vr != VALID_OK) return;  // Drop invalid readings silently

    PipelineMode mode  = ctrl_get_mode(&ctrl);
    uint8_t      flags = (mode == MODE_DEGRADED) ? FLAG_DEGRADED : 0;

    if (mode == MODE_FULL) {
        // Aggregate — only send when window full
        AggResult agg = {0};
        bool      agg_ready = false;

        if (r->is_float) {
            if (r->schema_id == SCHEMA_ID_DHT22_TEMP) {
                agg = agg_float_push(&dht22_temp_agg, r->value.f);
            } else if (r->schema_id == SCHEMA_ID_DHT22_HUM) {
                agg = agg_float_push(&dht22_hum_agg, r->value.f);
            }
            agg_ready = agg.window_full;
        } else {
            agg = agg_int_push(&ldr_agg, r->value.i);
            agg_ready = agg.window_full;
        }

        if (agg_ready) {
            flags |= FLAG_AGGREGATED;
            if (r->is_float) {
                post_frame(r->schema_id, agg.mean, 0, true, flags);
            } else {
                post_frame(r->schema_id, 0.0f, (int32_t)agg.mean, false, flags);
            }
        }
    } else {
        // Degraded: send raw reading immediately, no aggregation
        if (r->is_float) {
            post_frame(r->schema_id, r->value.f, 0, true, flags);
        } else {
            post_frame(r->schema_id, 0.0f, r->value.i, false, flags);
        }
    }
}

void pipeline_task(void *pvParameters) {
    (void)pvParameters;

    // Initialise brain layer
    registry_init();
    agg_float_reset(&dht22_temp_agg);
    agg_float_reset(&dht22_hum_agg);
    agg_int_reset(&ldr_agg);
    ctrl_init(&ctrl, FRAME_POOL_SIZE);  // Capacity = pool size (flaw fix #5)

#ifdef FREERTOS_BUILD
    RawReading reading;
    for (;;) {
        // Block waiting for a reading — no busy-wait
        if (xQueueReceive(raw_reading_queue, &reading,
                          pdMS_TO_TICKS(3000)) == pdTRUE) {
            process_reading(&reading);
        }
        // 3s timeout is a watchdog: if no readings arrive the sensor task
        // is probably stuck; pipeline logs and continues.
    }
#endif
}

void pipeline_task_create(void) {
#ifdef FREERTOS_BUILD
    xTaskCreate(pipeline_task, "PipelineTask",
                STACK_PIPELINE_WORDS, NULL,
                PRIORITY_PIPELINE, NULL);
#endif
}

