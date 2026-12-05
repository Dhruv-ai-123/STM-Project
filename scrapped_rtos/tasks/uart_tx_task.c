#include "uart_tx_task.h"
#include "../ipc/queues.h"
#include "../ipc/frame_pool.h"
#include "../config/freertos_config.h"
#include "../../../phase1/hands/hal_stub.h"

#ifdef FREERTOS_BUILD
#  include "FreeRTOS.h"
#  include "task.h"
#  include "queue.h"
#endif

#include <stdio.h>

// Total bytes transmitted (for self-telemetry / adaptive controller telemetry)
#ifdef FREERTOS_BUILD
static uint32_t total_tx_bytes = 0;
#endif

void uart_tx_task(void *pvParameters) {
    (void)pvParameters;

#ifdef FREERTOS_BUILD
    FrameRef ref;
    for (;;) {
        // Block indefinitely until a frame arrives in the TX queue
        if (xQueueReceive(tx_frame_queue, &ref, portMAX_DELAY) == pdTRUE) {
            FrameSlot *slot = ref.slot;
            if (slot && slot->length > 0) {
                // On hardware: HAL_UART_Transmit_DMA(&huart2, slot->data, slot->length)
                // then wait for DMA complete semaphore before releasing slot.
                // On stub: synchronous transmit
                HAL_UART_Transmit(&huart2, slot->data, (uint16_t)slot->length, 100);
                total_tx_bytes += slot->length;
            }
            // Release slot AFTER transmission — critical for pool integrity
            frame_pool_release(slot);
        }
    }
#endif
}

void uart_tx_task_create(void) {
#ifdef FREERTOS_BUILD
    xTaskCreate(uart_tx_task, "UARTTxTask",
                STACK_UART_TX_WORDS, NULL,
                PRIORITY_UART_TX, NULL);
#endif
}

