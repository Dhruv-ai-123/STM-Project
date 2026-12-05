#include "uart_driver.h"
#include "hal_stub.h"
#include <string.h>

// =============================================================================
// SPSC lock-free ring buffer for UART TX
//
// Index scheme (QuantumLeaps pattern):
//   head = next write position (producer owns)
//   tail = next read  position (consumer owns)
//   empty: head == tail
//   full:  (head - tail) == UART_TX_BUF_SIZE
//   used:  (head - tail) & MASK   [works because indices never wrap negatively]
//
// On Cortex-M4: 32-bit aligned volatile reads/writes are single-instruction
// -> naturally atomic for SPSC without a mutex.
// On PC: single-threaded -> no real concurrency concern, but we keep the
// volatile keyword and the same index pattern for correctness symmetry.
// =============================================================================

static uint8_t           buf[UART_TX_BUF_SIZE];
static volatile uint32_t head = 0;  // Producer writes here
static volatile uint32_t tail = 0;  // Consumer reads from here

void uart_tx_init(void) {
    head = 0;
    tail = 0;
    memset(buf, 0, sizeof(buf));
}

// ---------- Producer ----------
bool uart_tx_enqueue(uint8_t byte) {
    uint32_t h = head;
    uint32_t t = tail;
    uint32_t used = (h - t) & 0xFFFFFFFFu;  // Unsigned wraparound safe

    if (used >= UART_TX_BUF_SIZE) return false;  // Full

    buf[h & UART_TX_BUF_MASK] = byte;
    // Memory barrier on Cortex-M4: __DMB() before updating head.
    // On PC: no-op. The volatile write is sufficient for single-thread.
    head = h + 1;
    return true;
}

uint32_t uart_tx_enqueue_buf(const uint8_t *data, uint32_t len) {
    uint32_t enqueued = 0;
    for (uint32_t i = 0; i < len; i++) {
        if (!uart_tx_enqueue(data[i])) break;
        enqueued++;
    }
    return enqueued;
}

// ---------- Consumer (ISR on hardware / manual flush on PC) ----------
bool uart_tx_dequeue(uint8_t *byte_out) {
    uint32_t h = head;
    uint32_t t = tail;
    if (h == t) return false;  // Empty

    *byte_out = buf[t & UART_TX_BUF_MASK];
    // On Cortex-M4: __DMB() before updating tail.
    tail = t + 1;
    return true;
}

// PC-only: drain everything into the HAL stub TX buffer
void uart_tx_flush_all(void) {
    uint8_t byte;
    while (uart_tx_dequeue(&byte)) {
        HAL_UART_Transmit(&huart2, &byte, 1, 1);
    }
}

// ---------- Status ----------
UARTBufStatus uart_tx_status(void) {
    uint32_t h    = head;
    uint32_t t    = tail;
    uint32_t used = (h - t) & 0xFFFFFFFFu;
    if (used > UART_TX_BUF_SIZE) used = UART_TX_BUF_SIZE;  // Clamp (shouldn''t happen)

    UARTBufStatus s;
    s.capacity = UART_TX_BUF_SIZE;
    s.used     = used;
    s.pct      = (uint8_t)((used * 100u) / UART_TX_BUF_SIZE);
    return s;
}
