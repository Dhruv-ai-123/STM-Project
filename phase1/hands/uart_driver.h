#ifndef UART_DRIVER_H
#define UART_DRIVER_H

// =============================================================================
// UART TX Driver with SPSC Lock-Free Ring Buffer
//
// Architecture ref: ARCHITECTURE.md §3.1 ("lock-free SPSC ring buffer for
// interrupt-driven UART TX, power-of-2 size for masking")
// Reference: QuantumLeaps/lock-free-ring-buffer (head/tail index pattern)
//            embeddedartistry/embedded-resources (static allocation model)
//
// On hardware:
//   - Producer (superloop / pipeline task) calls uart_tx_enqueue()
//   - Consumer (UART TX Complete ISR: HAL_UART_TxCpltCallback) calls uart_tx_dequeue()
//   - Head/tail indices are volatile; on Cortex-M4 the write to a naturally-
//     aligned 32-bit variable is atomic -> no mutex needed for SPSC.
//
// On PC (stub):
//   - No interrupts; uart_tx_flush_all() drains the buffer manually
//   - Bytes flushed go into hal_stub_uart_tx_buf for test inspection
//
// Buffer size MUST be a power of 2 (mask = size - 1 trick).
// =============================================================================

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// ---------- Ring buffer config ----------
#define UART_TX_BUF_SIZE  256u   // Must be power of 2; 256 = 2 full COBS frames
#define UART_TX_BUF_MASK  (UART_TX_BUF_SIZE - 1u)

// ---------- Buffer occupancy for adaptive controller ----------
typedef struct {
    uint32_t used;      // Bytes currently in buffer
    uint32_t capacity;  // Always UART_TX_BUF_SIZE
    uint8_t  pct;       // 0-100 occupancy percentage
} UARTBufStatus;

// ---------- Init ----------
// Must be called once before any enqueue/dequeue.
void uart_tx_init(void);

// ---------- Producer API (superloop / pipeline task) ----------
// Enqueue a byte. Returns false if buffer full (caller should update adaptive ctrl).
bool uart_tx_enqueue(uint8_t byte);

// Enqueue a full frame (convenience wrapper — atomically enqueues N bytes).
// Returns number of bytes actually enqueued (may be < len if buffer nearly full).
uint32_t uart_tx_enqueue_buf(const uint8_t *data, uint32_t len);

// ---------- Consumer API (ISR / stub flush) ----------
// Dequeue one byte. Returns false if buffer empty.
bool uart_tx_dequeue(uint8_t *byte_out);

// On PC: drain entire buffer into HAL stub TX (simulates ISR-driven DMA).
void uart_tx_flush_all(void);

// ---------- Status ----------
UARTBufStatus uart_tx_status(void);

#ifdef __cplusplus
}
#endif

#endif // UART_DRIVER_H
