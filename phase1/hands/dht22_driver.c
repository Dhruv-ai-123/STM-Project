#include "dht22_driver.h"
#include <string.h>  // memset

// =============================================================================
// DHT22 driver implementation
//
// PC mock path: dht22_inject_mock_bits() -> dht22_read() -> decode_40bits()
// Hardware path: start_signal() -> wait_ack() -> clock_40_bits() -> decode_40bits()
//
// The decode path is shared — it''s the thing that actually matters for logic tests.
// =============================================================================

// ---------- Mock state ----------
static bool    mock_mode      = false;
static uint8_t mock_bits[40]  = {0};

void dht22_set_mock_mode(bool enabled) {
    mock_mode = enabled;
}

void dht22_inject_mock_bits(const uint8_t bits[40]) {
    memcpy(mock_bits, bits, 40);
    mock_mode = true;
}

// ---------- Hardware helpers (stubbed on PC via hal_stub) ----------

// 1-microsecond delay: on hardware this uses a timer peripheral.
// On PC: noop — timing is not meaningful without hardware.
static inline void delay_us(uint32_t us) {
    (void)us;
    // On hardware: __HAL_TIM_SET_COUNTER(&htim2, 0);
    //              while (__HAL_TIM_GET_COUNTER(&htim2) < us);
}

// Pull bus LOW (set as push-pull output driven low)
static inline void bus_low(void) {
    HAL_GPIO_WritePin(DHT22_GPIO_PORT, DHT22_GPIO_PIN, GPIO_PIN_RESET);
}

// Release bus (set as open-drain input — sensor can pull it)
static inline void bus_release(void) {
    HAL_GPIO_WritePin(DHT22_GPIO_PORT, DHT22_GPIO_PIN, GPIO_PIN_SET);
}

// Read current bus state
static inline GPIO_PinState bus_read(void) {
    return HAL_GPIO_ReadPin(DHT22_GPIO_PORT, DHT22_GPIO_PIN);
}

// ---------- Start signal + ACK wait (hardware path only) ----------
static DHT22Result send_start_and_wait_ack(void) {
    // 1. Pull LOW for 1ms (minimum start signal per datasheet)
    bus_low();
    HAL_Delay(1);

    // 2. Release and wait for sensor to pull low (within 20-40us)
    bus_release();
    delay_us(40);

    // 3. Sensor should hold LOW for ~80us
    uint32_t timeout = 200;  // ~200us timeout
    while (bus_read() == GPIO_PIN_SET) {
        if (--timeout == 0) return DHT22_ERR_TIMEOUT;
        delay_us(1);
    }

    // 4. Sensor releases HIGH for ~80us
    timeout = 200;
    while (bus_read() == GPIO_PIN_RESET) {
        if (--timeout == 0) return DHT22_ERR_TIMEOUT;
        delay_us(1);
    }

    // 5. Wait for sensor to drop low again (start of first data bit)
    timeout = 200;
    while (bus_read() == GPIO_PIN_SET) {
        if (--timeout == 0) return DHT22_ERR_TIMEOUT;
        delay_us(1);
    }

    return DHT22_OK;
}

// ---------- Clock 40 bits from bus (hardware path only) ----------
static DHT22Result clock_40_bits(uint8_t bits_out[40]) {
    for (int i = 0; i < 40; i++) {
        // Each bit starts with a ~50us LOW period (already entered at loop top)
        // Wait for it to go HIGH
        uint32_t timeout = 100;
        while (bus_read() == GPIO_PIN_RESET) {
            if (--timeout == 0) return DHT22_ERR_TIMEOUT;
            delay_us(1);
        }

        // Measure HIGH duration:
        //   26-28us -> bit 0
        //   70us    -> bit 1
        // We sample after 40us: if still HIGH -> 1, else -> 0
        delay_us(40);
        bits_out[i] = (bus_read() == GPIO_PIN_SET) ? 1 : 0;

        // Wait for HIGH to end (next bit''s LOW period)
        timeout = 100;
        while (bus_read() == GPIO_PIN_SET) {
            if (--timeout == 0) return DHT22_ERR_TIMEOUT;
            delay_us(1);
        }
    }
    return DHT22_OK;
}

// ---------- Decode 40 bits into DHT22Data ----------
static DHT22Result decode_40_bits(const uint8_t bits[40], DHT22Data *out) {
    // Pack bits into 5 bytes (MSB first per DHT22 datasheet)
    uint8_t raw[5] = {0};
    for (int i = 0; i < 40; i++) {
        raw[i / 8] = (uint8_t)((raw[i / 8] << 1) | (bits[i] & 1));
    }

    // Checksum: sum of first 4 bytes, take low 8 bits
    uint8_t checksum = (uint8_t)(raw[0] + raw[1] + raw[2] + raw[3]);
    if (checksum != raw[4]) return DHT22_ERR_CHECKSUM;

    // Humidity: raw[0] is high byte, raw[1] is low byte
    // Value = (raw[0] << 8 | raw[1]) / 10.0
    uint16_t hum_raw = (uint16_t)((raw[0] << 8) | raw[1]);
    out->humidity_pct = hum_raw / 10.0f;

    // Temperature: raw[2] bit15 is sign bit (negative if set)
    // Remaining 15 bits / 10.0 = temperature in degC
    uint16_t temp_raw = (uint16_t)(((raw[2] & 0x7F) << 8) | raw[3]);
    out->temperature_c = temp_raw / 10.0f;
    if (raw[2] & 0x80) out->temperature_c = -out->temperature_c;

    // Sanity check decoded values
    if (out->humidity_pct    < 0.0f || out->humidity_pct    > 100.0f) return DHT22_ERR_INVALID_DATA;
    if (out->temperature_c   < -40.0f || out->temperature_c >  80.0f) return DHT22_ERR_INVALID_DATA;

    return DHT22_OK;
}

// ---------- Public: build a test payload ----------
void dht22_build_mock_payload(float temp_c, float humidity_pct,
                               uint8_t bits_out[40]) {
    bool negative = (temp_c < 0);
    if (negative) temp_c = -temp_c;

    uint16_t hum_raw  = (uint16_t)(humidity_pct * 10.0f);
    uint16_t temp_raw = (uint16_t)(temp_c       * 10.0f);
    if (negative) temp_raw |= 0x8000;

    uint8_t raw[5];
    raw[0] = (uint8_t)(hum_raw  >> 8);
    raw[1] = (uint8_t)(hum_raw  & 0xFF);
    raw[2] = (uint8_t)(temp_raw >> 8);
    raw[3] = (uint8_t)(temp_raw & 0xFF);
    raw[4] = (uint8_t)(raw[0] + raw[1] + raw[2] + raw[3]);

    // Unpack to individual bits MSB-first
    for (int b = 0; b < 5; b++) {
        for (int bit = 7; bit >= 0; bit--) {
            bits_out[b * 8 + (7 - bit)] = (raw[b] >> bit) & 1;
        }
    }
}

// ---------- Public: main read function ----------
DHT22Result dht22_read(DHT22Data *out) {
    if (!out) return DHT22_ERR_INVALID_DATA;

    uint8_t bits[40];

    if (mock_mode) {
        // PC path: use pre-injected bits directly
        memcpy(bits, mock_bits, 40);
    } else {
        // Hardware path: drive GPIO and clock bits from sensor
        DHT22Result r = send_start_and_wait_ack();
        if (r != DHT22_OK) return r;
        r = clock_40_bits(bits);
        if (r != DHT22_OK) return r;
    }

    return decode_40_bits(bits, out);
}
