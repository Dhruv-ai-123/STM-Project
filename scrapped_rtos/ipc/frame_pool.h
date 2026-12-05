#ifndef FRAME_POOL_H
#define FRAME_POOL_H

// =============================================================================
// Static Frame Pool — flaw fix #3 from implementation plan
//
// FreeRTOS queues copy data by VALUE. Passing a 256-byte COBS frame through
// a queue on every send is wasteful and risks stack overflow in pipeline_task.
//
// Solution: a fixed pool of FRAME_POOL_SIZE pre-allocated frame slots.
// pipeline_task acquires a slot, fills it, then posts the POINTER to the
// uart_tx_task queue. uart_tx_task reads, transmits, releases the slot.
//
// Pool size = 4 (empirical: worst-case pipeline produces 3 frames per cycle
// before uart_tx_task can drain them; 4th slot is safety margin).
//
// This is a SPSC-friendly design — one allocator thread, one releaser thread.
// The FreeRTOS binary semaphore guards against concurrent allocation.
// =============================================================================

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Maximum encoded frame size (COBS of 39-byte var frame + delimiter)
#define FRAME_POOL_SLOT_SIZE  64u
#define FRAME_POOL_SIZE        4u

typedef struct {
    uint8_t  data[FRAME_POOL_SLOT_SIZE];
    uint32_t length;   // Actual bytes valid in data[]
    bool     in_use;
} FrameSlot;

// Pointer passed through the FreeRTOS TX queue
typedef struct {
    FrameSlot *slot;
} FrameRef;

// Initialise pool (call once before scheduler starts)
void frame_pool_init(void);

// Acquire a free slot. Returns NULL if all slots are in use.
// Non-blocking — caller should handle NULL gracefully (drop frame, log stat).
FrameSlot *frame_pool_acquire(void);

// Release a slot back to the pool. Call from uart_tx_task after TX completes.
void frame_pool_release(FrameSlot *slot);

// Diagnostics: number of currently in-use slots (0-FRAME_POOL_SIZE)
uint32_t frame_pool_in_use(void);

#ifdef __cplusplus
}
#endif

#endif // FRAME_POOL_H
