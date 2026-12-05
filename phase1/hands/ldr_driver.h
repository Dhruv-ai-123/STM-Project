#ifndef LDR_DRIVER_H
#define LDR_DRIVER_H

// =============================================================================
// LDR (Light-Dependent Resistor) Driver
//
// Hardware: LDR + voltage divider into PA0 (ADC1 Channel 0, 12-bit)
// On STM32F401: ADC1 is 12-bit, range 0-4095 (0V=0, 3.3V=4095)
//
// PC stub: reads from hal_stub_adc_value (set it in tests to control output)
// Hardware: polls ADC1 via HAL_ADC_Start / PollForConversion / GetValue
// =============================================================================

#include <stdint.h>
#include "hal_stub.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LDR_OK = 0,
    LDR_ERR_TIMEOUT,
    LDR_ERR_HAL,
} LDRResult;

// Initialise ADC (no-op on stub; on hardware calls MX_ADC1_Init)
void ldr_init(void);

// Read raw 12-bit ADC value (0-4095).
// Returns LDR_OK and sets *raw_out on success.
LDRResult ldr_read_raw(int32_t *raw_out);

// Read and convert to lux (rough approximation via voltage divider formula).
// For precise calibration this should be replaced with a lookup table.
LDRResult ldr_read_lux(float *lux_out);

#ifdef __cplusplus
}
#endif

#endif // LDR_DRIVER_H
