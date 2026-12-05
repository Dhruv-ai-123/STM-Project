#ifndef ADAPTIVE_CONTROLLER_H
#define ADAPTIVE_CONTROLLER_H

// =============================================================================
// Adaptive pipeline mode controller
//
// Architecture ref: ARCHITECTURE.md §3.2
// Two independent pressure signals:
//   1. Buffer occupancy  -> degrade at 80%, recover at 40%
//   2. CRC failure rate  -> alert at >5% over rolling 50-frame window, recover <1%
//
// Mode output drives whether aggregation runs (FULL) or is skipped (DEGRADED).
// COBS framing is always-on regardless of mode.
//
// Note for Phase 2 (RTOS): thresholds are re-expressed in task ticks via
// pdMS_TO_TICKS() in the RTOS port. The superloop version uses occupancy counts.
// =============================================================================

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MODE_FULL     = 0,  // Low pressure: aggregation ON
    MODE_DEGRADED = 1,  // High pressure: aggregation OFF (raw readings sent)
} PipelineMode;

// Thresholds (from architecture §3.2 "empirical hysteresis thresholds")
#define CTRL_DEGRADE_OCCUPANCY_PCT   80  // % buffer full -> degrade
#define CTRL_RECOVER_OCCUPANCY_PCT   40  // % buffer full -> recover
#define CTRL_CRC_WINDOW_SIZE         50  // Rolling window frame count
#define CTRL_CRC_ALERT_PCT            5  // % fail rate -> alert (logged, not mode change)
#define CTRL_CRC_RECOVER_PCT          1  // % fail rate -> recover alert

// Internal controller state (one instance per pipeline)
typedef struct {
    PipelineMode mode;

    // Buffer occupancy signal
    uint32_t buf_capacity;     // Total buffer capacity in frames
    uint32_t buf_used;         // Current frames in buffer

    // CRC rolling window
    uint8_t  crc_window[CTRL_CRC_WINDOW_SIZE];  // 0=pass, 1=fail — circular
    uint32_t crc_window_head;
    uint32_t crc_window_count;
    uint32_t crc_fail_total;   // Fails in current window

    // Alert state
    bool     crc_alert_active;

    // Self-telemetry counters (architecture §layer_upgrades.md "self-telemetry")
    uint32_t total_frames_sent;
    uint32_t total_crc_fails;
    uint32_t mode_changes;
} AdaptiveController;

// Initialise controller. Call once at startup.
void ctrl_init(AdaptiveController *c, uint32_t buf_capacity);

// Update buffer occupancy signal. Call every time the ring buffer level changes.
// Returns the new mode (may have changed).
PipelineMode ctrl_update_occupancy(AdaptiveController *c, uint32_t buf_used);

// Record a CRC result (pass=true, fail=false) for a received/sent frame.
// Returns true if a CRC alert should be logged.
bool ctrl_record_crc(AdaptiveController *c, bool pass);

// Get current mode.
PipelineMode ctrl_get_mode(const AdaptiveController *c);

// Get buffer occupancy percentage (0-100).
uint8_t ctrl_get_occupancy_pct(const AdaptiveController *c);

// Get CRC failure percentage over current rolling window (0-100).
uint8_t ctrl_get_crc_fail_pct(const AdaptiveController *c);

#ifdef __cplusplus
}
#endif

#endif // ADAPTIVE_CONTROLLER_H
