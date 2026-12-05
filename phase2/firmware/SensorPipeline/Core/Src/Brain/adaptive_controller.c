#include "adaptive_controller.h"
#include <string.h>

// =============================================================================
// Adaptive controller implementation
// Hysteresis prevents mode-thrashing between FULL and DEGRADED.
// =============================================================================

void ctrl_init(AdaptiveController *c, uint32_t buf_capacity) {
    memset(c, 0, sizeof(AdaptiveController));
    c->mode         = MODE_FULL;  // Explicit cold-start mode (arch §5 flaw #4 fix)
    c->buf_capacity = buf_capacity;
    c->crc_alert_active = false;
}

PipelineMode ctrl_update_occupancy(AdaptiveController *c, uint32_t buf_used) {
    c->buf_used = buf_used;

    uint8_t pct = ctrl_get_occupancy_pct(c);

    if (c->mode == MODE_FULL && pct >= CTRL_DEGRADE_OCCUPANCY_PCT) {
        c->mode = MODE_DEGRADED;
        c->mode_changes++;
    } else if (c->mode == MODE_DEGRADED && pct <= CTRL_RECOVER_OCCUPANCY_PCT) {
        c->mode = MODE_FULL;
        c->mode_changes++;
    }
    // Hysteresis: no mode change if between 40% and 80%

    return c->mode;
}

bool ctrl_record_crc(AdaptiveController *c, bool pass) {
    uint8_t fail = pass ? 0 : 1;

    // Evict the oldest entry from the rolling window
    if (c->crc_window_count == CTRL_CRC_WINDOW_SIZE) {
        uint32_t oldest_pos = c->crc_window_head % CTRL_CRC_WINDOW_SIZE;
        if (c->crc_window[oldest_pos] == 1) {
            c->crc_fail_total--;
        }
    } else {
        c->crc_window_count++;
    }

    // Write new result
    uint32_t pos = c->crc_window_head % CTRL_CRC_WINDOW_SIZE;
    c->crc_window[pos] = fail;
    c->crc_window_head++;

    if (!pass) {
        c->crc_fail_total++;
        c->total_crc_fails++;
    }
    c->total_frames_sent++;

    // Evaluate alert state
    uint8_t fail_pct = ctrl_get_crc_fail_pct(c);
    bool alert_triggered = false;

    if (!c->crc_alert_active && fail_pct > CTRL_CRC_ALERT_PCT) {
        c->crc_alert_active = true;
        alert_triggered = true;  // Caller should log this
    } else if (c->crc_alert_active && fail_pct < CTRL_CRC_RECOVER_PCT) {
        c->crc_alert_active = false;
    }

    return alert_triggered;
}

PipelineMode ctrl_get_mode(const AdaptiveController *c) {
    return c->mode;
}

uint8_t ctrl_get_occupancy_pct(const AdaptiveController *c) {
    if (c->buf_capacity == 0) return 0;
    uint32_t pct = (c->buf_used * 100u) / c->buf_capacity;
    return (uint8_t)(pct > 100 ? 100 : pct);
}

uint8_t ctrl_get_crc_fail_pct(const AdaptiveController *c) {
    if (c->crc_window_count == 0) return 0;
    uint32_t pct = (c->crc_fail_total * 100u) / c->crc_window_count;
    return (uint8_t)(pct > 100 ? 100 : pct);
}
