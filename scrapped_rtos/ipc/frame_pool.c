#include "frame_pool.h"
#include <string.h>

// =============================================================================
// Static pool implementation — zero malloc, fully deterministic
// =============================================================================

static FrameSlot pool[FRAME_POOL_SIZE];

void frame_pool_init(void) {
    memset(pool, 0, sizeof(pool));
    for (uint32_t i = 0; i < FRAME_POOL_SIZE; i++) {
        pool[i].in_use = false;
    }
}

FrameSlot *frame_pool_acquire(void) {
    // Linear scan — with 4 slots this is O(1) in practice
    for (uint32_t i = 0; i < FRAME_POOL_SIZE; i++) {
        if (!pool[i].in_use) {
            pool[i].in_use = true;
            pool[i].length = 0;
            return &pool[i];
        }
    }
    return NULL;  // Pool exhausted — caller drops frame
}

void frame_pool_release(FrameSlot *slot) {
    if (!slot) return;
    slot->in_use = false;
    slot->length = 0;
}

uint32_t frame_pool_in_use(void) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < FRAME_POOL_SIZE; i++) {
        if (pool[i].in_use) count++;
    }
    return count;
}
