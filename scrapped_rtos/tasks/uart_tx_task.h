#ifndef UART_TX_TASK_H
#define UART_TX_TASK_H

// =============================================================================
// uart_tx_task — dequeues FrameRef, transmits COBS bytes, releases pool slot
//
// Priority: PRIORITY_UART_TX (highest) — flaw fix #2
//   Rationale: TX must never starve. A backed-up TX queue means pipeline_task
//   cannot acquire pool slots, which triggers adaptive controller degradation.
//   By running at highest priority, TX drains as fast as the UART peripheral allows.
//
// On hardware: uses HAL_UART_Transmit_DMA() for non-blocking TX.
//   The DMA complete callback calls xQueueSendFromISR to signal the next send.
// On PC: calls HAL_UART_Transmit() (stub) synchronously.
// =============================================================================

#ifdef __cplusplus
extern "C" {
#endif

void uart_tx_task_create(void);
void uart_tx_task(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif // UART_TX_TASK_H
