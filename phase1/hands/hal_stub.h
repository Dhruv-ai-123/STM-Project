#ifndef HAL_STUB_H
#define HAL_STUB_H

// =============================================================================
// HAL Stub Layer — PC-compilable replacements for STM32 HAL primitives
//
// On a real STM32 target these are provided by stm32f4xx_hal.h (CubeHAL).
// On PC they are stubbed so all driver logic compiles and runs without hardware.
//
// Stub strategy:
//   - HAL_GetTick()      -> returns an incrementing software counter (ms)
//   - HAL_Delay()        -> busy-loops on the tick counter
//   - GPIO read/write    -> stubbed to configurable in-memory state
//   - ADC poll           -> returns a fixed stub value (overridable per test)
//   - UART transmit      -> writes bytes into a global stub TX buffer
//
// Real HAL calls are wrapped by the driver files. To run on hardware, replace
// this header include with the CubeHAL header and the driver files compile
// unchanged — no #ifdef hardware guards scattered through driver code.
// =============================================================================

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// ---------- HAL status (mirrors STM32 HAL_StatusTypeDef) ----------
typedef enum {
    HAL_OK      = 0x00U,
    HAL_ERROR   = 0x01U,
    HAL_BUSY    = 0x02U,
    HAL_TIMEOUT = 0x03U
} HAL_StatusTypeDef;

// ---------- GPIO ----------
typedef enum { GPIO_PIN_RESET = 0, GPIO_PIN_SET = 1 } GPIO_PinState;
typedef uint32_t GPIO_TypeDef;  // Stub: just a number we don't use
#define GPIOA ((GPIO_TypeDef *)0x40020000UL)  // Fake address, never dereferenced on PC

// GPIO stub state — tests can write to this to simulate pin reads
extern GPIO_PinState hal_stub_gpio_in;

void     HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin);
void     HAL_GPIO_TogglePin(GPIO_TypeDef *port, uint16_t pin);

// ---------- Tick / Delay ----------
// HAL_GetTick returns milliseconds since stub_tick_start (auto-incremented).
// Tests can manually set hal_stub_tick_ms for deterministic timing.
extern volatile uint32_t hal_stub_tick_ms;

uint32_t HAL_GetTick(void);
void     HAL_Delay(uint32_t delay_ms);

// Advance the stub clock by N ms (for unit test determinism)
void     hal_stub_advance_tick(uint32_t ms);

// ---------- ADC ----------
// Stub returns hal_stub_adc_value on every poll call.
// Set this before calling ldr_read() in tests.
extern uint32_t hal_stub_adc_value;

// Stub ADC handle type (real HAL uses ADC_HandleTypeDef)
typedef struct { uint32_t Instance; } ADC_HandleTypeDef;
extern ADC_HandleTypeDef hadc1;

HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *hadc);
HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef *hadc, uint32_t timeout);
uint32_t          HAL_ADC_GetValue(ADC_HandleTypeDef *hadc);
HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef *hadc);

// ---------- UART ----------
// Stub UART handle type (real HAL uses UART_HandleTypeDef)
typedef struct { uint32_t Instance; } UART_HandleTypeDef;
extern UART_HandleTypeDef huart2;

// Stub TX buffer: bytes "transmitted" accumulate here for test inspection
#define HAL_STUB_UART_TX_BUF_SIZE 512
extern uint8_t  hal_stub_uart_tx_buf[HAL_STUB_UART_TX_BUF_SIZE];
extern uint32_t hal_stub_uart_tx_len;

HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *huart,
                                     const uint8_t *pData, uint16_t Size,
                                     uint32_t Timeout);

// ---------- Misc ----------
// __attribute__((packed)) is supported by GCC on PC — no stub needed.
// __weak is not needed in the stub layer (no HAL override mechanism on PC).

#ifdef __cplusplus
}
#endif

#endif // HAL_STUB_H
