#include "hal_stub.h"
#include <string.h>  // memcpy

// =============================================================================
// HAL Stub implementation — all state lives in this translation unit
// =============================================================================

// ---------- GPIO state ----------
GPIO_PinState hal_stub_gpio_in = GPIO_PIN_SET;  // Default: line idle high

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state) {
    (void)port; (void)pin;
    hal_stub_gpio_in = state;  // Write feeds back into read for loopback tests
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin) {
    (void)port; (void)pin;
    return hal_stub_gpio_in;
}

void HAL_GPIO_TogglePin(GPIO_TypeDef *port, uint16_t pin) {
    (void)port; (void)pin;
    hal_stub_gpio_in = (hal_stub_gpio_in == GPIO_PIN_SET) ? GPIO_PIN_RESET : GPIO_PIN_SET;
}

// ---------- Tick / Delay ----------
volatile uint32_t hal_stub_tick_ms = 0;

uint32_t HAL_GetTick(void) {
    return hal_stub_tick_ms;
}

void HAL_Delay(uint32_t delay_ms) {
    uint32_t end = hal_stub_tick_ms + delay_ms;
    while (hal_stub_tick_ms < end) {
        hal_stub_tick_ms++;  // Spin-advance on PC (no real timer)
    }
}

void hal_stub_advance_tick(uint32_t ms) {
    hal_stub_tick_ms += ms;
}

// ---------- ADC ----------
uint32_t hal_stub_adc_value = 2048;  // Mid-scale 12-bit default
ADC_HandleTypeDef hadc1 = {0};

HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *hadc) {
    (void)hadc; return HAL_OK;
}

HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef *hadc, uint32_t timeout) {
    (void)hadc; (void)timeout; return HAL_OK;
}

uint32_t HAL_ADC_GetValue(ADC_HandleTypeDef *hadc) {
    (void)hadc; return hal_stub_adc_value;
}

HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef *hadc) {
    (void)hadc; return HAL_OK;
}

// ---------- UART ----------
uint8_t  hal_stub_uart_tx_buf[HAL_STUB_UART_TX_BUF_SIZE];
uint32_t hal_stub_uart_tx_len = 0;
UART_HandleTypeDef huart2 = {0};

HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *huart,
                                     const uint8_t *pData, uint16_t Size,
                                     uint32_t Timeout) {
    (void)huart; (void)Timeout;
    uint32_t space = HAL_STUB_UART_TX_BUF_SIZE - hal_stub_uart_tx_len;
    uint32_t to_copy = (Size < space) ? Size : space;
    memcpy(hal_stub_uart_tx_buf + hal_stub_uart_tx_len, pData, to_copy);
    hal_stub_uart_tx_len += to_copy;
    return HAL_OK;
}
