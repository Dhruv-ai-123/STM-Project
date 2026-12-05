#ifndef DHT22_DRIVER_H
#define DHT22_DRIVER_H

// =============================================================================
// DHT22 (AM2302) Temperature + Humidity Driver
//
// Protocol: 1-Wire, Open-Drain, bit-bang via GPIO
// Reference: MrHause/DHT22_STM32_HAL_LIBRARY (timing + bit structure)
//            RJN12/STM32-CODE (concise HAL polling pattern)
//
// Physical timing:
//   - Host pulls line LOW for >= 1ms (start signal)
//   - Host releases, sensor pulls LOW for 80us then HIGH for 80us (ACK)
//   - 40 bits follow: LOW (50us) + HIGH (26-28us = 0, 70us = 1)
//   - Checksum: last 8 bits = sum of first 4 bytes (mod 256)
//
// On PC (HAL stub): the start/ack sequence is bypassed via
// dht22_inject_mock_bits(). Tests call this to inject a known 40-bit
// response, then call dht22_read() which decodes it.
//
// On hardware: replace hal_stub.h include with stm32f4xx_hal.h and
// provide the real GPIO/timer peripheral handles.
// =============================================================================

#include <stdint.h>
#include <stdbool.h>
#include "hal_stub.h"  // Swap for stm32f4xx_hal.h on hardware

#ifdef __cplusplus
extern "C" {
#endif

// Result of one DHT22 read cycle
typedef enum {
    DHT22_OK = 0,
    DHT22_ERR_TIMEOUT,      // Sensor didn''t respond within expected window
    DHT22_ERR_CHECKSUM,     // 40-bit payload checksum mismatch
    DHT22_ERR_INVALID_DATA, // Decoded values outside physical range
} DHT22Result;

// Decoded sensor values (valid only when DHT22_OK)
typedef struct {
    float    temperature_c;  // -40.0 to +80.0 degC
    float    humidity_pct;   // 0.0 to 100.0 %RH
} DHT22Data;

// ---------- Driver configuration ----------
// On hardware, configure these to match your CubeMX pin assignment.
// On PC, these are ignored (stub reads from hal_stub_gpio_in directly).
#define DHT22_GPIO_PORT  GPIOA
#define DHT22_GPIO_PIN   4u      // PA4 — configure as GPIO_MODE_OUTPUT_OD

// ---------- PC test support: inject mock bits ----------
// Call this before dht22_read() to simulate a sensor response.
// bits[0] is the MSB of the first byte (humidity high byte).
// Bit order: bits[0..39] -> humidity_H, humidity_L, temp_H, temp_L, checksum
void dht22_inject_mock_bits(const uint8_t bits[40]);
void dht22_set_mock_mode(bool enabled);  // true = use injected bits, skip GPIO

// ---------- Public API ----------
// Perform a full DHT22 read cycle.
// On hardware: drives GPIO, waits for ACK, clocks 40 bits.
// In mock mode: decodes the injected bit array directly.
DHT22Result dht22_read(DHT22Data *out);

// Helper: build a valid 40-bit mock payload from desired temp/humidity.
// Useful for generating test vectors.
void dht22_build_mock_payload(float temp_c, float humidity_pct,
                               uint8_t bits_out[40]);

#ifdef __cplusplus
}
#endif

#endif // DHT22_DRIVER_H
