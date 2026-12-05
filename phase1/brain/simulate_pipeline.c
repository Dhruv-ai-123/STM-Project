#include <stdio.h>
// #include <stdlib.h>
#include "adaptive_controller.h"
#include "aggregator.h"
#include "framer.h"
#include "schema_registry.h"
#include <stdbool.h>
#include <stdint.h>

#define RING_BUFFER_SIZE 20
#ifndef SHEDDING_ENABLED
#define SHEDDING_ENABLED 1
#endif

// Simulate a raw sensor reading struct
typedef struct {
  uint8_t schema_id;
  float value_f;
  int32_t value_i;
  uint32_t timestamp;
} RawReading;

// Simple Ring Buffer
RawReading ring_buf[RING_BUFFER_SIZE];
int head = 0;
int tail = 0;
int buf_used = 0;

bool rb_push(RawReading r) {
  if (buf_used >= RING_BUFFER_SIZE)
    return false;
  ring_buf[head] = r;
  head = (head + 1) % RING_BUFFER_SIZE;
  buf_used++;
  return true;
}

bool rb_pop(RawReading *r) {
  if (buf_used == 0)
    return false;
  *r = ring_buf[tail];
  tail = (tail + 1) % RING_BUFFER_SIZE;
  buf_used--;
  return true;
}

// Mock UART TX
void mock_uart_tx(sensor_frame_fixed_t *frame, PipelineMode mode) {
  if (frame->schema_id == SCHEMA_ID_DHT22_TEMP) {
    printf("[UART TX] Temp: %.2f *C (Mode: %s)\n", frame->value.f,
           mode == MODE_FULL ? "FULL (Aggregated)" : "DEGRADED (Load Shedding)");
  } else if (frame->schema_id == SCHEMA_ID_LDR) {
    printf("[UART TX] LDR: %d (Mode: %s)\n", frame->value.i,
           mode == MODE_FULL ? "FULL (Aggregated)" : "DEGRADED (Load Shedding)");
  }
}

int main() {
  printf("=========================================\n");
  printf(" PIPELINE SIMULATION (With Ring Buffer)  \n");
  printf("=========================================\n\n");

  registry_init();

  AdaptiveController ctrl = {0};
  ctrl_init(&ctrl, RING_BUFFER_SIZE);

  FloatAggState temp_agg = {0};
  IntAggState ldr_agg = {0};
  agg_float_reset(&temp_agg);
  agg_int_reset(&ldr_agg);

  uint32_t time_ms = 0;
  uint16_t seq = 0;
  uint32_t dropped_packets = 0;
  uint32_t overflow_drops = 0;
  uint32_t validation_drops = 0;

  // Simulate 50 "ticks" of time
  for (int tick = 0; tick < 50; tick++) {
    time_ms += 100; // 100ms per tick

    // Update mode based on current buffer size BEFORE producing
    PipelineMode current_mode = ctrl_update_occupancy(&ctrl, buf_used);

    // 1. PRODUCER: Hardware Interrupts pushing data
    // Inject a wild out-of-bounds LDR reading on tick 5
    RawReading ldr_reading = {SCHEMA_ID_LDR, 0.0f, (tick == 5) ? 5000 : 500 + (tick % 50), time_ms};
    if (SHEDDING_ENABLED && current_mode == MODE_DEGRADED) {
      dropped_packets++;
    } else {
      if (!rb_push(ldr_reading)) overflow_drops++;
    }

    // Fix C: Accelerated DHT22 (every 2 ticks) to prove float path works
    if (tick % 2 == 0) {
      RawReading temp_reading = {SCHEMA_ID_DHT22_TEMP, 24.0f + (tick * 0.1f), 0, time_ms};
      if (SHEDDING_ENABLED && current_mode == MODE_DEGRADED) {
        dropped_packets++;
      } else {
        if (!rb_push(temp_reading)) overflow_drops++;
      }
    }

    // Simulate a "CPU Spike" where the consumer can't keep up for a bit
    // We skip consuming on ticks 10 to 35 to force a massive backlog
    bool cpu_busy = (tick >= 10 && tick <= 35);

    // 2. CONSUMER: The Brain processing the queue
    if (!cpu_busy) {
      for (int i = 0; i < 2; i++) {
        RawReading item;
        if (rb_pop(&item)) {
          // Update Adaptive Controller with current buffer occupancy
          current_mode = ctrl_update_occupancy(&ctrl, buf_used);

          SensorSchema *schema = registry_get(item.schema_id);
          ValidationResult v_res;

          if (schema->type == SCHEMA_TYPE_FLOAT) {
            v_res = schema_validate(schema, &item.value_f, item.timestamp);
          } else {
            v_res = schema_validate(schema, &item.value_i, item.timestamp);
          }

          if (v_res == VALID_OK) {
            sensor_frame_fixed_t frame;
            bool send_frame = false;

            // In our Load Shedding architecture, we ALWAYS aggregate valid data.
            // Degraded mode simply sheds load at the ingress gate (producer).
            AggResult agg;
            if (schema->type == SCHEMA_TYPE_FLOAT) {
              agg = agg_float_push(&temp_agg, item.value_f);
            } else {
              agg = agg_int_push(&ldr_agg, item.value_i);
            }

            if (agg.window_full) {
              frame_pack_fixed(
                  &frame, item.schema_id, seq++, item.timestamp,
                  schema->type == SCHEMA_TYPE_FLOAT ? agg.mean : 0.0f,
                  schema->type == SCHEMA_TYPE_INT ? (int32_t)(agg.mean + (agg.mean >= 0 ? 0.5f : -0.5f)) : 0,
                  schema->type == SCHEMA_TYPE_FLOAT, FLAG_AGGREGATED);
              send_frame = true;
              
              // CRITICAL FIX: Decimation reset! 10 samples in -> 1 frame out.
              if (schema->type == SCHEMA_TYPE_FLOAT) {
                  agg_float_reset(&temp_agg);
              } else {
                  agg_int_reset(&ldr_agg);
              }
            }

            if (send_frame) {
              mock_uart_tx(&frame, current_mode);
            }
          } else {
            validation_drops++;
          }
        }
      }
    }

    printf("Tick %2d | Buf: %2d/%2d | Ingress Mode: %s | Shed: %d | OVF: %d | Junk: %d\n", tick,
           buf_used, RING_BUFFER_SIZE,
           current_mode == MODE_FULL ? "FULL" : "DEGRADED", dropped_packets, overflow_drops, validation_drops);
  }

  return 0;
}
