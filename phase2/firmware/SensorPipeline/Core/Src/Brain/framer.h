#ifndef FRAMER_H
#define FRAMER_H

// =============================================================================
// Frame packing + COBS encoding/decoding
//
// Architecture ref: ARCHITECTURE.md §3.3 (frame structs) + §3.2 (COBS always-on)
// layer_upgrades.md: seq_num added (monotonic counter for loss detection)
//
// Two frame families:
//   sensor_frame_fixed_t  (15 bytes) — float/int sensors
//   sensor_frame_var_t    (39 bytes) — bounded variable-length (future barcode)
//   boot_frame_t          (5 bytes)  — sent once on MCU boot for host resync
//
// COBS: Consistent Overhead Byte Stuffing
//   Reference: jacquesf/COBS-Consistent-Overhead-Byte-Stuffing (algorithm shape)
//   - Replaces all 0x00 bytes in payload with chain offsets
//   - Appends 0x00 as frame delimiter
//   - Overhead: at most ceil(n/254)+1 bytes for payload of n bytes
//   - Fully deterministic, no dynamic allocation
// =============================================================================

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// ---------- Frame type tags ----------
#define FRAME_TYPE_DATA  0x01
#define FRAME_TYPE_BOOT  0xFF

// ---------- Flag bits (flags byte in sensor_frame_fixed_t) ----------
#define FLAG_AGGREGATED  (1u << 0)  // This value is a rolling window result
#define FLAG_DEGRADED    (1u << 1)  // Pipeline was in degraded mode when sent
#define FLAG_STUCK       (1u << 2)  // Validator detected stuck/frozen sensor

// ---------- Frame Family 1: Fixed-width numeric (15 bytes packed) ----------
typedef struct __attribute__((packed)) {
    uint8_t  frame_type;  // FRAME_TYPE_DATA = 0x01
    uint8_t  schema_id;   // Index into schema registry (0=DHT22, 1=LDR, ...)
    uint16_t seq_num;     // Monotonic frame counter (wraps at 65535)
    uint32_t timestamp;   // ms since boot (HAL_GetTick on MCU, simulated on PC)
    union {
        float   f;
        int32_t i;
    } value;              // 4 bytes — float or int32, decided by schema type tag
    uint8_t  flags;       // FLAG_* bitmask
    uint16_t crc;         // CRC16-CCITT of all preceding bytes
} sensor_frame_fixed_t;   // Total: 15 bytes

// ---------- Frame Family 2: Variable-length alphanumeric (39 bytes packed) ----------
typedef struct __attribute__((packed)) {
    uint8_t  frame_type;
    uint8_t  schema_id;
    uint16_t seq_num;
    uint32_t timestamp;
    uint8_t  length;       // Actual payload length (1-32)
    char     payload[32];  // Statically bounded — no dynamic allocation
    uint8_t  flags;
    uint16_t crc;
} sensor_frame_var_t;      // Total: 39 bytes

// ---------- Boot handshake frame (5 bytes packed) ----------
typedef struct __attribute__((packed)) {
    uint8_t  frame_type;   // FRAME_TYPE_BOOT = 0xFF
    uint16_t session_id;   // Random 16-bit generated at boot; host uses to tag readings
    uint16_t crc;          // CRC16-CCITT of frame_type + session_id
} boot_frame_t;            // Total: 5 bytes

// ---------- COBS output buffer size ----------
// Worst case: 1 overhead byte per 254 payload bytes + 1 delimiter
// For our largest frame (39 bytes): 39 + 2 = 41 bytes max
#define COBS_MAX_ENCODED_SIZE(payload_len) ((payload_len) + ((payload_len) / 254) + 2)
#define FRAME_FIXED_COBS_BUF  COBS_MAX_ENCODED_SIZE(sizeof(sensor_frame_fixed_t))
#define FRAME_VAR_COBS_BUF    COBS_MAX_ENCODED_SIZE(sizeof(sensor_frame_var_t))
#define FRAME_BOOT_COBS_BUF   COBS_MAX_ENCODED_SIZE(sizeof(boot_frame_t))

// ---------- Return codes ----------
typedef enum {
    FRAME_OK = 0,
    FRAME_ERR_NULL,
    FRAME_ERR_BUF_TOO_SMALL,
    FRAME_ERR_DECODE_FAIL,
    FRAME_ERR_CRC_MISMATCH,
} FrameResult;

// ---------- Public API ----------

// Pack a fixed frame (fills crc field internally using crc16_compute).
FrameResult frame_pack_fixed(sensor_frame_fixed_t *frame,
                              uint8_t schema_id, uint16_t seq_num,
                              uint32_t timestamp, float value_f, int32_t value_i,
                              bool is_float, uint8_t flags);

// Pack a boot frame.
FrameResult frame_pack_boot(boot_frame_t *frame, uint16_t session_id);

// COBS encode: writes encoded bytes + trailing 0x00 into out_buf.
// out_len receives the total number of bytes written (including the delimiter).
FrameResult cobs_encode(const uint8_t *in, size_t in_len,
                        uint8_t *out_buf, size_t out_buf_size, size_t *out_len);

// COBS decode: reads up to a 0x00 delimiter, writes decoded payload into out_buf.
// in_len should NOT include the trailing 0x00.
FrameResult cobs_decode(const uint8_t *in, size_t in_len,
                        uint8_t *out_buf, size_t out_buf_size, size_t *out_len);

// Verify CRC of a fixed frame received after COBS decode.
// Returns FRAME_OK if CRC matches, FRAME_ERR_CRC_MISMATCH otherwise.
FrameResult frame_verify_fixed(const sensor_frame_fixed_t *frame);
FrameResult frame_verify_boot(const boot_frame_t *frame);

#ifdef __cplusplus
}
#endif

#endif // FRAMER_H
