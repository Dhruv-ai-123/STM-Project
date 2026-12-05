#include "aggregator.h"
#include <string.h>  // memset

// =============================================================================
// Sliding-window aggregator implementation
// Uses two monotonic deques (one for min, one for max) + a running sum.
//
// Key fix vs naive approach: the "oldest" element index is tracked separately
// from head. When the window is full, the element being overwritten is at
// index (s->head) — which is the CURRENT head before we advance it.
// We record oldest_idx BEFORE writing the new value so we know what to evict.
// =============================================================================

static float   f_buf_at(const FloatAggState *s, int idx) { return s->buf[idx]; }
static int32_t i_buf_at(const IntAggState  *s, int idx)  { return s->buf[idx]; }

// ---------- Float aggregator ----------

void agg_float_reset(FloatAggState *s) {
    memset(s, 0, sizeof(FloatAggState));
}

AggResult agg_float_push(FloatAggState *s, float value) {
    int write_idx = s->head;

    // --- 1. If window full: evict the oldest sample BEFORE overwriting ---
    if (s->count == AGG_WINDOW_SIZE) {
        // The oldest sample is at write_idx (it''s about to be overwritten)
        s->running_sum -= s->buf[write_idx];

        // Evict from min deque front if it points to the element we''re evicting
        if (s->min_front != s->min_back &&
            s->min_dq[s->min_front % AGG_WINDOW_SIZE] == write_idx) {
            s->min_front++;
        }
        // Evict from max deque front
        if (s->max_front != s->max_back &&
            s->max_dq[s->max_front % AGG_WINDOW_SIZE] == write_idx) {
            s->max_front++;
        }
    } else {
        s->count++;
    }

    // --- 2. Write new value ---
    s->buf[write_idx] = value;
    s->running_sum += value;

    // --- 3. Maintain min deque (monotone increasing values) ---
    // Remove candidates from back that are >= new value (they can never be min)
    while (s->min_front != s->min_back) {
        int back_pos = (s->min_back - 1 + AGG_WINDOW_SIZE * 2) % (AGG_WINDOW_SIZE * 2);
        // Wrap back_pos for array indexing
        if (f_buf_at(s, s->min_dq[back_pos % AGG_WINDOW_SIZE]) >= value) {
            s->min_back--;
        } else {
            break;
        }
    }
    s->min_dq[s->min_back % AGG_WINDOW_SIZE] = write_idx;
    s->min_back++;

    // --- 4. Maintain max deque (monotone decreasing values) ---
    while (s->max_front != s->max_back) {
        int back_pos = (s->max_back - 1 + AGG_WINDOW_SIZE * 2) % (AGG_WINDOW_SIZE * 2);
        if (f_buf_at(s, s->max_dq[back_pos % AGG_WINDOW_SIZE]) <= value) {
            s->max_back--;
        } else {
            break;
        }
    }
    s->max_dq[s->max_back % AGG_WINDOW_SIZE] = write_idx;
    s->max_back++;

    // --- 5. Advance circular head ---
    s->head = (s->head + 1) % AGG_WINDOW_SIZE;

    // --- 6. Build result ---
    AggResult r;
    r.sample_count = (uint8_t)s->count;
    r.window_full  = (s->count == AGG_WINDOW_SIZE);
    r.min  = f_buf_at(s, s->min_dq[s->min_front % AGG_WINDOW_SIZE]);
    r.max  = f_buf_at(s, s->max_dq[s->max_front % AGG_WINDOW_SIZE]);
    r.mean = (float)(s->running_sum / s->count);
    return r;
}

// ---------- Int32 aggregator (same logic, int types) ----------

void agg_int_reset(IntAggState *s) {
    memset(s, 0, sizeof(IntAggState));
}

AggResult agg_int_push(IntAggState *s, int32_t value) {
    int write_idx = s->head;

    if (s->count == AGG_WINDOW_SIZE) {
        s->running_sum -= s->buf[write_idx];
        if (s->min_front != s->min_back &&
            s->min_dq[s->min_front % AGG_WINDOW_SIZE] == write_idx) {
            s->min_front++;
        }
        if (s->max_front != s->max_back &&
            s->max_dq[s->max_front % AGG_WINDOW_SIZE] == write_idx) {
            s->max_front++;
        }
    } else {
        s->count++;
    }

    s->buf[write_idx] = value;
    s->running_sum += value;

    while (s->min_front != s->min_back) {
        int back_pos = (s->min_back - 1 + AGG_WINDOW_SIZE * 2) % (AGG_WINDOW_SIZE * 2);
        if (i_buf_at(s, s->min_dq[back_pos % AGG_WINDOW_SIZE]) >= value) {
            s->min_back--;
        } else {
            break;
        }
    }
    s->min_dq[s->min_back % AGG_WINDOW_SIZE] = write_idx;
    s->min_back++;

    while (s->max_front != s->max_back) {
        int back_pos = (s->max_back - 1 + AGG_WINDOW_SIZE * 2) % (AGG_WINDOW_SIZE * 2);
        if (i_buf_at(s, s->max_dq[back_pos % AGG_WINDOW_SIZE]) <= value) {
            s->max_back--;
        } else {
            break;
        }
    }
    s->max_dq[s->max_back % AGG_WINDOW_SIZE] = write_idx;
    s->max_back++;

    s->head = (s->head + 1) % AGG_WINDOW_SIZE;

    AggResult r;
    r.sample_count = (uint8_t)s->count;
    r.window_full  = (s->count == AGG_WINDOW_SIZE);
    r.min  = (float)i_buf_at(s, s->min_dq[s->min_front % AGG_WINDOW_SIZE]);
    r.max  = (float)i_buf_at(s, s->max_dq[s->max_front % AGG_WINDOW_SIZE]);
    r.mean = (float)((double)s->running_sum / s->count);
    return r;
}
