#ifndef AGGREGATOR_H
#define AGGREGATOR_H

// =============================================================================
// Sliding-window aggregator — O(1) amortized rolling min/mean/max
//
// Architecture ref: ARCHITECTURE.md §3.2 + §4 ("rolling mean/min/max, O(1)
// via a statically sized circular array/monotonic-deque, window size of 10")
//
// Two independent axes (from architecture §2 point 5):
//   - Cadence CONTINUOUS  -> aggregation applies
//   - Cadence ONE_SHOT    -> aggregation skipped by the caller; don't call here
//
// Mean  : O(1) running sum, subtract oldest + add newest
// Min   : Monotonic increasing deque of indices (front = current min)
// Max   : Monotonic decreasing deque of indices (front = current max)
//
// Static allocation only — no malloc anywhere.
// =============================================================================

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AGG_WINDOW_SIZE 10  // Number of readings in the sliding window

// Output of one aggregation step
typedef struct {
    float    min;
    float    mean;
    float    max;
    uint8_t  sample_count;  // How many samples are in the window (ramps 0->10)
    bool     window_full;   // true once the first 10 readings are in
} AggResult;

// Internal state for a float sliding window
// All memory is statically sized — never touches the heap.
typedef struct {
    float    buf[AGG_WINDOW_SIZE];   // Circular sample buffer
    int      min_dq[AGG_WINDOW_SIZE]; // Monotonic deque indices for min
    int      max_dq[AGG_WINDOW_SIZE]; // Monotonic deque indices for max
    int      min_front, min_back;     // Deque head/tail
    int      max_front, max_back;
    double   running_sum;             // double to reduce float accumulation error
    int      head;                    // Next write position in buf
    int      count;                   // Current number of valid samples in window
} FloatAggState;

// Equivalent for int32 sensors (e.g. LDR raw ADC)
typedef struct {
    int32_t  buf[AGG_WINDOW_SIZE];
    int      min_dq[AGG_WINDOW_SIZE];
    int      max_dq[AGG_WINDOW_SIZE];
    int      min_front, min_back;
    int      max_front, max_back;
    int64_t  running_sum;             // int64 to prevent overflow on large ADC values
    int      head;
    int      count;
} IntAggState;

// Push a new float reading and get updated min/mean/max.
AggResult agg_float_push(FloatAggState *s, float value);

// Push a new int32 reading and get updated min/mean/max.
AggResult agg_int_push(IntAggState *s, int32_t value);

// Reset state (call when schema config changes or sensor reconnects)
void agg_float_reset(FloatAggState *s);
void agg_int_reset(IntAggState *s);

#ifdef __cplusplus
}
#endif

#endif // AGGREGATOR_H
