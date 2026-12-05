#include "sensor_task.h"
#include "../../../phase1/brain/schema_registry.h"
#include "../ipc/queues.h"
#include "../../../phase1/hands/dht22_driver.h"
#include "../../../phase1/hands/ldr_driver.h"
#include "../config/freertos_config.h"

#ifdef FREERTOS_BUILD
#  include "FreeRTOS.h"
#  include "task.h"
#  include "queue.h"
#endif

#include <stdio.h>  // printf diagnostics (UART on hardware)

// =============================================================================
// sensor_task implementation
// =============================================================================

#define SENSOR_PERIOD_MS  2000  // DHT22 minimum read interval

void sensor_task(void *pvParameters) {
    (void)pvParameters;

#ifdef FREERTOS_BUILD
    TickType_t last_wake = xTaskGetTickCount();
#endif

    for (;;) {
        // ---------- DHT22 ----------
        DHT22Data dht22;
        if (dht22_read(&dht22) == DHT22_OK) {
            // Post temperature
            RawReading temp_reading = {
                .schema_id = SCHEMA_ID_DHT22_TEMP,
                .timestamp = HAL_GetTick(),
                .value     = { .f = dht22.temperature_c },
                .is_float  = 1
            };
#ifdef FREERTOS_BUILD
            xQueueSend(raw_reading_queue, &temp_reading, 0);  // Non-blocking: drop if full
#else
            (void)temp_reading;
#endif

            // Post humidity
            RawReading hum_reading = {
                .schema_id = SCHEMA_ID_DHT22_HUM,
                .timestamp = HAL_GetTick(),
                .value     = { .f = dht22.humidity_pct },
                .is_float  = 1
            };
#ifdef FREERTOS_BUILD
            xQueueSend(raw_reading_queue, &hum_reading, 0);
#else
            (void)hum_reading;
#endif
        } else {
            printf("[sensor_task] DHT22 read error\n");
        }

        // ---------- LDR ----------
        int32_t ldr_raw = 0;
        if (ldr_read_raw(&ldr_raw) == LDR_OK) {
            RawReading ldr_reading = {
                .schema_id = SCHEMA_ID_LDR,
                .timestamp = HAL_GetTick(),
                .value     = { .i = ldr_raw },
                .is_float  = 0
            };
#ifdef FREERTOS_BUILD
            xQueueSend(raw_reading_queue, &ldr_reading, 0);
#else
            (void)ldr_reading;
#endif
        } else {
            printf("[sensor_task] LDR read error\n");
        }

#ifdef FREERTOS_BUILD
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
#endif
    }
}

void sensor_task_create(void) {
#ifdef FREERTOS_BUILD
    xTaskCreate(sensor_task, "SensorTask",
                STACK_SENSOR_WORDS, NULL,
                PRIORITY_SENSOR, NULL);
#endif
}

