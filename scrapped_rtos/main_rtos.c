#include <stdio.h>
#include "ipc/frame_pool.h"
#include "ipc/queues.h"
#include "tasks/sensor_task.h"
#include "tasks/pipeline_task.h"
#include "tasks/uart_tx_task.h"

#ifdef FREERTOS_BUILD
#  include "FreeRTOS.h"
#  include "task.h"
#  include "queue.h"
#endif

// =============================================================================
// main_rtos — FreeRTOS Entry Point
// =============================================================================

// Define the queues (declared extern in queues.h)
RtosQueue raw_reading_queue;
RtosQueue tx_frame_queue;

#ifdef FREERTOS_BUILD
// Stack overflow hook (required since configCHECK_FOR_STACK_OVERFLOW = 2)
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName) {
    (void)xTask;
    // On hardware: disable interrupts, log to UART, halt.
    printf("[FATAL] Stack overflow in task: %s\n", pcTaskName);
    for (;;);
}
#endif

int main(void) {
    printf("============================================\n");
    printf(" Phase 2 Firmware — RTOS Integration\n");
    printf("============================================\n\n");

    // 1. Initialise pool
    frame_pool_init();
    printf("[Init] Frame pool ready (%d slots)\n", FRAME_POOL_SIZE);

#ifdef FREERTOS_BUILD
    // 2. Create IPC primitives
    raw_reading_queue = xQueueCreate(RAW_READING_QUEUE_DEPTH, sizeof(RawReading));
    tx_frame_queue    = xQueueCreate(TX_FRAME_QUEUE_DEPTH, sizeof(FrameRef));
    printf("[Init] Queues created\n");

    // 3. Create tasks
    sensor_task_create();
    pipeline_task_create();
    uart_tx_task_create();
    printf("[Init] Tasks created. Starting scheduler...\n");

    // 4. Start scheduler (never returns)
    vTaskStartScheduler();
#else
    printf("[Init] PC Stub Mode (FreeRTOS disabled)\n");
    printf("Build with -DFREERTOS_BUILD and link FreeRTOS source to run.\n");
    
    // Simulate compilation check of task logic
    // (This ensures our C code is syntactically valid even without FreeRTOS)
    
    // We don't actually run the tasks here because they contain infinite loops
    // and queue blocking calls that would hang without the scheduler.
    // The logic was already verified in Phase 1's main_stm32.c superloop.
#endif

    return 0;
}
