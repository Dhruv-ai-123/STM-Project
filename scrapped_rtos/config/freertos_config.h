#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

// =============================================================================
// FreeRTOS Configuration — STM32F401 Black Pill
//
// Flaw fix #4 from implementation plan:
//   configCHECK_FOR_STACK_OVERFLOW = 2  (fills stack with known pattern,
//   checks canary on every context switch — catches overflows silently
//   before they corrupt adjacent RAM)
//
// Flaw fix #2: explicit priority table
//   uart_tx_task  : configMAX_PRIORITIES - 1  (highest — TX must never wait)
//   pipeline_task : configMAX_PRIORITIES - 2
//   sensor_task   : configMAX_PRIORITIES - 3  (lowest — bit-bang timing self-contained)
// =============================================================================

// ---------- Core ----------
#define configUSE_PREEMPTION                    1
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configCPU_CLOCK_HZ                      84000000UL  // STM32F401 @ 84 MHz
#define configTICK_RATE_HZ                      1000        // 1ms tick
#define configMAX_PRIORITIES                    8
#define configMINIMAL_STACK_SIZE                128         // Words (512 bytes)
#define configTOTAL_HEAP_SIZE                   (16 * 1024) // 16KB heap
#define configMAX_TASK_NAME_LEN                 16
#define configUSE_16_BIT_TICKS                  0

// ---------- Task priorities (derived from configMAX_PRIORITIES) ----------
#define PRIORITY_UART_TX    (configMAX_PRIORITIES - 1)  // 7 — highest
#define PRIORITY_PIPELINE   (configMAX_PRIORITIES - 2)  // 6
#define PRIORITY_SENSOR     (configMAX_PRIORITIES - 3)  // 5 — lowest of our tasks

// ---------- Stack sizes (in words; 1 word = 4 bytes on Cortex-M4) ----------
#define STACK_UART_TX_WORDS    512    // 2KB — simple dequeue + DMA kick
#define STACK_PIPELINE_WORDS  1024   // 4KB — validate + aggregate + frame
#define STACK_SENSOR_WORDS     512   // 2KB — GPIO bit-bang + ADC poll

// ---------- Stack overflow detection ----------
// Mode 2: fills stack with 0xA5 pattern at task creation, checks on switch.
// Hook: vApplicationStackOverflowHook() in main_rtos.c sends diagnostic to UART.
#define configCHECK_FOR_STACK_OVERFLOW          2

// ---------- Queue / semaphore support ----------
#define configUSE_MUTEXES                       1
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           1
#define configQUEUE_REGISTRY_SIZE               8

// ---------- Run-time stats (optional, disable for production) ----------
#define configGENERATE_RUN_TIME_STATS           0
#define configUSE_STATS_FORMATTING_FUNCTIONS    0

// ---------- Co-routine (not used) ----------
#define configUSE_CO_ROUTINES                   0
#define configMAX_CO_ROUTINE_PRIORITIES         1

// ---------- Software timers ----------
#define configUSE_TIMERS                        1
#define configTIMER_TASK_PRIORITY               (configMAX_PRIORITIES - 1)
#define configTIMER_QUEUE_LENGTH                10
#define configTIMER_TASK_STACK_DEPTH            configMINIMAL_STACK_SIZE

// ---------- Interrupt nesting (Cortex-M4 specific) ----------
#define configPRIO_BITS                         4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY         15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY    5
#define configKERNEL_INTERRUPT_PRIORITY         (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))

// ---------- API includes ----------
#define INCLUDE_vTaskPrioritySet                1
#define INCLUDE_uxTaskPriorityGet               1
#define INCLUDE_vTaskDelete                     1
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_xResumeFromISR                  1
#define INCLUDE_vTaskDelayUntil                 1
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskGetCurrentTaskHandle       1
#define INCLUDE_xTaskGetIdleTaskHandle          0
#define INCLUDE_uxTaskGetStackHighWaterMark     1  // Useful for tuning stack sizes
#define INCLUDE_xTaskGetSchedulerState          1

#endif // FREERTOS_CONFIG_H
