#ifndef SENSOR_TASK_H
#define SENSOR_TASK_H

// =============================================================================
// sensor_task — reads DHT22 and LDR, posts RawReadings to raw_reading_queue
//
// Priority: PRIORITY_SENSOR (lowest) — flaw fix #2
//   Rationale: bit-bang timing is self-contained inside dht22_read().
//   The task uses vTaskDelayUntil for a strict 2-second period.
//   It does NOT hold the CPU between reads — the pipeline and TX tasks
//   run freely during the 2s sleep window.
//
// DHT22 read takes ~5ms inside taskENTER_CRITICAL().
// Known flaw (documented in plan): UART RX ISR is deaf during this window.
// Accepted tradeoff at Phase 2 — no config frames inbound during read.
// =============================================================================

#ifdef __cplusplus
extern "C" {
#endif

// Create the sensor task. Call from main_rtos.c before vTaskStartScheduler().
void sensor_task_create(void);

// Task function (passed to xTaskCreate — do not call directly)
void sensor_task(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif // SENSOR_TASK_H
