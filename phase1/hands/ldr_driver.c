#include "ldr_driver.h"
#include <math.h>  // log10f for lux approximation

// =============================================================================
// LDR driver implementation
// ADC calls go through hal_stub.h on PC, real HAL on hardware.
// =============================================================================

#define LDR_R_FIXED_OHMS   10000.0f   // Fixed resistor in voltage divider (10kOhm)
#define LDR_VCC             3.3f       // Supply voltage
#define LDR_ADC_MAX         4095.0f    // 12-bit ADC full-scale

void ldr_init(void) {
    // On hardware: MX_ADC1_Init() is called by CubeMX-generated main.c
    // Stub: nothing to do
}

LDRResult ldr_read_raw(int32_t *raw_out) {
    if (!raw_out) return LDR_ERR_HAL;

    if (HAL_ADC_Start(&hadc1) != HAL_OK)              return LDR_ERR_HAL;
    if (HAL_ADC_PollForConversion(&hadc1, 10) != HAL_OK) return LDR_ERR_TIMEOUT;

    *raw_out = (int32_t)HAL_ADC_GetValue(&hadc1);

    HAL_ADC_Stop(&hadc1);
    return LDR_OK;
}

LDRResult ldr_read_lux(float *lux_out) {
    if (!lux_out) return LDR_ERR_HAL;

    int32_t raw = 0;
    LDRResult r = ldr_read_raw(&raw);
    if (r != LDR_OK) return r;

    // Convert ADC count -> voltage -> LDR resistance -> lux
    // V_ldr = Vcc * raw / ADC_MAX
    // R_ldr = R_fixed * V_ldr / (Vcc - V_ldr)
    // lux  ~ 500 / R_ldr  (rough empirical approximation)
    float v_ldr = LDR_VCC * ((float)raw / LDR_ADC_MAX);
    float denom = LDR_VCC - v_ldr;
    if (denom < 0.001f) denom = 0.001f;  // Clamp: avoid division by zero in full-light
    float r_ldr = LDR_R_FIXED_OHMS * v_ldr / denom;
    if (r_ldr < 1.0f)   r_ldr = 1.0f;   // Clamp: log domain guard

    *lux_out = 500.0f / r_ldr;
    return LDR_OK;
}
