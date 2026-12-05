#ifndef PIPELINE_TASK_H
#define PIPELINE_TASK_H

// =============================================================================
// pipeline_task — validate -> aggregate -> frame -> CRC -> post FrameRef to TX queue
//
// Priority: PRIORITY_PIPELINE (middle) — flaw fix #2
//
// Adaptive controller runs here (flaw fix #5):
//   Mode decision executes once per aggregation window (10 readings).
//   Thresholds expressed in task ticks via pdMS_TO_TICKS().
//   No wall-clock assumption — purely tick-based hysteresis.
//
// Frame pool usage (flaw fix #3):
//   Acquires a FrameSlot, fills it with the COBS-encoded frame, posts the
//   FrameRef pointer. If pool is exhausted (all 4 slots in use), the frame
//   is dropped and a drop counter is incremented.
// =============================================================================

#ifdef __cplusplus
extern "C" {
#endif

void pipeline_task_create(void);
void pipeline_task(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif // PIPELINE_TASK_H
