#ifndef QUEUES_H
#define QUEUES_H

// =============================================================================
// FreeRTOS IPC Handles — all inter-task communication in one place
//
// Queue topology:
//
//   sensor_task  -->  [raw_reading_queue]  -->  pipeline_task
//   pipeline_task --> [tx_frame_queue]     -->  uart_tx_task
//
// raw_reading_queue: carries RawReading structs (small, value-copy is fine)
// tx_frame_queue:   carries FrameRef (pointer into frame_pool, not value copy)
//                   flaw fix #3: avoids memcpy of 64-byte slot on every send
// =============================================================================

// NOTE: On PC this file is not compiled against a real FreeRTOS.
// It provides the type definitions and extern declarations so that
// pipeline_task.c and uart_tx_task.c can reference the queue handles,
// and main_rtos.c creates them at startup.

// Guard: only include FreeRTOS headers when compiling for the actual target.
// On PC we define stub types for documentation/reference purposes.
#ifdef FREERTOS_BUILD
#  include "FreeRTOS.h"
#  include "queue.h"
#  include "semphr.h"
   typedef QueueHandle_t  RtosQueue;
   typedef SemaphoreHandle_t RtosSemaphore;
#else
// PC-side stubs (type aliases only — never dereferenced)
   typedef void* RtosQueue;
   typedef void* RtosSemaphore;
#endif

#include <stdint.h>
#include "frame_pool.h"
#include "../../../phase1/brain/sensor_schema.h"

// ---------- Raw reading (sensor_task -> pipeline_task) ----------
typedef struct {
    uint8_t  schema_id;   // Which sensor produced this
    uint32_t timestamp;   // HAL_GetTick() at time of read
    union {
        float   f;
        int32_t i;
    } value;
    uint8_t  is_float;    // 1 = use value.f, 0 = use value.i
} RawReading;

// ---------- Queue depths ----------
#define RAW_READING_QUEUE_DEPTH  8   // Up to 8 unprocessed sensor readings
#define TX_FRAME_QUEUE_DEPTH     4   // Matches FRAME_POOL_SIZE

// ---------- Extern handles (created in main_rtos.c) ----------
extern RtosQueue raw_reading_queue;
extern RtosQueue tx_frame_queue;

#endif // QUEUES_H
