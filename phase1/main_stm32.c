// =============================================================================
// Phase 1 — STM32 Superloop Entry Point
//
// Superloop execution order (every 2 seconds, DHT22 limited):
//   1. DHT22 read  -> validate -> aggregate -> if VALID_OK: pack + COBS + enqueue
//   2. LDR read    -> validate -> aggregate -> if VALID_OK: pack + COBS + enqueue
//   3. Adaptive controller checks UART buffer occupancy -> set mode
//   4. uart_tx_flush_all() (PC stub) / ISR handles it on hardware
//
// On hardware this file becomes the project main.c.
// On PC it compiles to demonstrate the full superloop logic with stubs.
// =============================================================================

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>   // printf (PC only — remove on hardware)

// Brain layer
#include "brain/sensor_schema.h"
#include "brain/schema_registry.h"
#include "brain/aggregator.h"
#include "brain/framer.h"
#include "brain/crc16.h"
#include "brain/adaptive_controller.h"

// Hands layer
#include "hands/hal_stub.h"
#include "hands/dht22_driver.h"
#include "hands/ldr_driver.h"
#include "hands/uart_driver.h"

// ---------- Global state ----------
static FloatAggState dht22_temp_agg;
static FloatAggState dht22_hum_agg;
static IntAggState   ldr_agg;
static AdaptiveController ctrl;
static uint16_t seq_num = 0;

// Simple pseudo-random session_id for boot frame (on hardware use RNG peripheral)
static uint16_t generate_session_id(void) {
    return (uint16_t)(HAL_GetTick() ^ 0xA5A5u);
}

// ---------- Send a packed fixed frame via UART ----------
static void send_fixed_frame(uint8_t schema_id, float val_f, int32_t val_i,
                               bool is_float, uint8_t flags) {
    sensor_frame_fixed_t frame;
    uint8_t cobs_buf[FRAME_FIXED_COBS_BUF];
    size_t  cobs_len = 0;

    frame_pack_fixed(&frame, schema_id, seq_num++,
                     HAL_GetTick(), val_f, val_i, is_float, flags);

    if (cobs_encode((uint8_t *)&frame, sizeof(frame),
                    cobs_buf, sizeof(cobs_buf), &cobs_len) == FRAME_OK) {
        uint32_t sent = uart_tx_enqueue_buf(cobs_buf, (uint32_t)cobs_len);
        (void)sent;

        // Update adaptive controller with new occupancy
        UARTBufStatus status = uart_tx_status();
        ctrl_update_occupancy(&ctrl, status.used);

        // Record CRC for rolling alert window (frame is always CRC-valid here)
        ctrl_record_crc(&ctrl, true);
    }
}

// ---------- Boot sequence ----------
static void system_boot(void) {
    // Initialise all subsystems
    registry_init();
    agg_float_reset(&dht22_temp_agg);
    agg_float_reset(&dht22_hum_agg);
    agg_int_reset(&ldr_agg);
    uart_tx_init();
    ldr_init();
    ctrl_init(&ctrl, UART_TX_BUF_SIZE);

    // Send boot handshake frame so host can open a new session
    boot_frame_t boot;
    uint8_t cobs_buf[FRAME_BOOT_COBS_BUF];
    size_t  cobs_len = 0;

    frame_pack_boot(&boot, generate_session_id());
    if (cobs_encode((uint8_t *)&boot, sizeof(boot),
                    cobs_buf, sizeof(cobs_buf), &cobs_len) == FRAME_OK) {
        uart_tx_enqueue_buf(cobs_buf, (uint32_t)cobs_len);
    }

    printf("[BOOT] session_id=0x%04X seq starts at 0\n", boot.session_id);
}

// ---------- Process one DHT22 sample ----------
static void process_dht22(void) {
    DHT22Data dht22;
    if (dht22_read(&dht22) != DHT22_OK) {
        printf("[DHT22] read error\n");
        return;
    }

    SensorSchema *temp_schema = registry_get(SCHEMA_ID_DHT22_TEMP);
    SensorSchema *hum_schema  = registry_get(SCHEMA_ID_DHT22_HUM);
    PipelineMode  mode        = ctrl_get_mode(&ctrl);

    // --- Temperature ---
    ValidationResult vr = schema_validate(temp_schema, &dht22.temperature_c, HAL_GetTick());
    if (vr == VALID_OK) {
        uint8_t flags = 0;
        float   send_val = dht22.temperature_c;

        if (mode == MODE_FULL) {
            AggResult agg = agg_float_push(&dht22_temp_agg, dht22.temperature_c);
            if (agg.window_full) {
                send_val = agg.mean;
                flags   |= FLAG_AGGREGATED;
            }
        } else {
            flags |= FLAG_DEGRADED;
        }
        send_fixed_frame(SCHEMA_ID_DHT22_TEMP, send_val, 0, true, flags);
        printf("[DHT22] temp=%.1fC hum=%.1f%% flags=0x%02X\n",
               dht22.temperature_c, dht22.humidity_pct, flags);
    } else {
        printf("[DHT22] temp validation failed: %d\n", vr);
    }

    // --- Humidity ---
    vr = schema_validate(hum_schema, &dht22.humidity_pct, HAL_GetTick());
    if (vr == VALID_OK) {
        uint8_t flags = 0;
        float   send_val = dht22.humidity_pct;

        if (mode == MODE_FULL) {
            AggResult agg = agg_float_push(&dht22_hum_agg, dht22.humidity_pct);
            if (agg.window_full) {
                send_val = agg.mean;
                flags   |= FLAG_AGGREGATED;
            }
        } else {
            flags |= FLAG_DEGRADED;
        }
        send_fixed_frame(SCHEMA_ID_DHT22_HUM, send_val, 0, true, flags);
    }
}

// ---------- Process one LDR sample ----------
static void process_ldr(void) {
    int32_t raw = 0;
    if (ldr_read_raw(&raw) != LDR_OK) {
        printf("[LDR] read error\n");
        return;
    }

    SensorSchema *ldr_schema = registry_get(SCHEMA_ID_LDR);
    PipelineMode  mode       = ctrl_get_mode(&ctrl);

    ValidationResult vr = schema_validate(ldr_schema, &raw, HAL_GetTick());
    if (vr == VALID_OK) {
        uint8_t flags = 0;
        int32_t send_val = raw;

        if (mode == MODE_FULL) {
            AggResult agg = agg_int_push(&ldr_agg, raw);
            if (agg.window_full) {
                send_val = (int32_t)agg.mean;
                flags   |= FLAG_AGGREGATED;
            }
        } else {
            flags |= FLAG_DEGRADED;
        }
        send_fixed_frame(SCHEMA_ID_LDR, 0.0f, send_val, false, flags);
        printf("[LDR]   raw=%d flags=0x%02X\n", raw, flags);
    } else {
        printf("[LDR] validation failed: %d\n", vr);
    }
}

// =============================================================================
// main — superloop
// On hardware: runs forever. On PC: runs 5 iterations and exits.
// =============================================================================
int main(void) {
    printf("============================================\n");
    printf(" Phase 1 STM32 Superloop (PC Stub Mode)\n");
    printf("============================================\n\n");

    system_boot();

    // Enable DHT22 mock mode with a known payload
    uint8_t dht22_bits[40];
    dht22_build_mock_payload(23.5f, 61.0f, dht22_bits);
    dht22_inject_mock_bits(dht22_bits);

    // Set LDR stub value to mid-scale
    hal_stub_adc_value = 2048;

    int loop_count = 0;
    const int MAX_LOOPS = 5;  // On hardware: replace with while(1)

    while (loop_count < MAX_LOOPS) {
        printf("\n--- Loop %d (tick=%u) ---\n", loop_count + 1, HAL_GetTick());

        process_dht22();
        process_ldr();

        // Flush TX buffer (ISR-driven on hardware; manual here)
        uart_tx_flush_all();

        (void)uart_tx_status();  // occupancy already updated inside send_fixed_frame
        printf("[CTRL] mode=%s occupancy=%u%%  uart_tx_bytes_this_run=%u\n",
               ctrl_get_mode(&ctrl) == MODE_FULL ? "FULL" : "DEGRADED",
               ctrl_get_occupancy_pct(&ctrl),
               hal_stub_uart_tx_len);

        hal_stub_advance_tick(2000);  // DHT22 needs >= 2s between reads
        loop_count++;
    }

    printf("\n============================================\n");
    printf(" Superloop complete. Total UART TX bytes: %u\n", hal_stub_uart_tx_len);
    printf("============================================\n");
    return 0;
}
