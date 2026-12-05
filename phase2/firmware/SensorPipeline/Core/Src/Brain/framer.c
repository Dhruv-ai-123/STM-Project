#include "framer.h"
#include "crc16.h"
#include <string.h>  // memcpy, memset

// =============================================================================
// Frame packing + COBS encode/decode implementation
// COBS algorithm: jacquesf/COBS-Consistent-Overhead-Byte-Stuffing (reference)
// Key insight: replace every 0x00 byte with an "offset to next 0x00 or end"
// =============================================================================

// ---------- frame_pack_fixed ----------
FrameResult frame_pack_fixed(sensor_frame_fixed_t *frame,
                              uint8_t schema_id, uint16_t seq_num,
                              uint32_t timestamp, float value_f, int32_t value_i,
                              bool is_float, uint8_t flags) {
    if (!frame) return FRAME_ERR_NULL;

    frame->frame_type = FRAME_TYPE_DATA;
    frame->schema_id  = schema_id;
    frame->seq_num    = seq_num;
    frame->timestamp  = timestamp;
    frame->flags      = flags;

    if (is_float) {
        frame->value.f = value_f;
    } else {
        frame->value.i = value_i;
    }

    // CRC covers everything except the crc field itself
    size_t header_len = sizeof(sensor_frame_fixed_t) - sizeof(uint16_t);
    frame->crc = crc16_compute((const uint8_t *)frame, header_len);

    return FRAME_OK;
}

// ---------- frame_pack_boot ----------
FrameResult frame_pack_boot(boot_frame_t *frame, uint16_t session_id) {
    if (!frame) return FRAME_ERR_NULL;
    frame->frame_type = FRAME_TYPE_BOOT;
    frame->session_id = session_id;
    size_t header_len = sizeof(boot_frame_t) - sizeof(uint16_t);
    frame->crc = crc16_compute((const uint8_t *)frame, header_len);
    return FRAME_OK;
}

// ---------- COBS encode ----------
// Algorithm (from jacquesf reference):
//   1. Walk through input bytes.
//   2. Keep a "code pointer" at the last overhead byte position.
//   3. When a 0x00 is encountered OR we've written 254 non-zero bytes,
//      write the distance to the current position at the code pointer,
//      move code pointer to current position, write 0x01 as placeholder.
//   4. At the end, fill in the final code byte.
//   5. Append a 0x00 frame delimiter.
FrameResult cobs_encode(const uint8_t *in, size_t in_len,
                        uint8_t *out_buf, size_t out_buf_size, size_t *out_len) {
    if (!in || !out_buf || !out_len) return FRAME_ERR_NULL;

    // Worst-case output length: in_len + ceil(in_len/254) + 1 delimiter
    size_t worst = in_len + (in_len / 254) + 2;
    if (out_buf_size < worst) return FRAME_ERR_BUF_TOO_SMALL;

    size_t read  = 0;
    size_t write = 0;
    size_t code_pos = 0;  // Position of the current overhead byte in out_buf
    uint8_t code = 1;     // Distance to next zero (starts at 1)

    out_buf[write++] = 0;  // Placeholder for first overhead byte
    code_pos = 0;

    while (read < in_len) {
        if (in[read] == 0x00) {
            // Fill in how far we got since last overhead byte
            out_buf[code_pos] = code;
            code_pos = write;
            out_buf[write++] = 0x01;  // Placeholder for next overhead byte
            code = 1;
        } else {
            out_buf[write++] = in[read];
            code++;
            if (code == 0xFF) {
                // Hit the 254-byte run limit; force an overhead byte
                out_buf[code_pos] = code;
                code_pos = write;
                out_buf[write++] = 0x01;
                code = 1;
            }
        }
        read++;
    }

    // Fill in the last overhead byte
    out_buf[code_pos] = code;
    // Append frame delimiter
    out_buf[write++] = 0x00;

    *out_len = write;
    return FRAME_OK;
}

// ---------- COBS decode ----------
// Inverse: walk through COBS-encoded bytes, replace overhead bytes with
// the bytes they encode (0x00 if original was 0x00, skip if 254-run marker).
FrameResult cobs_decode(const uint8_t *in, size_t in_len,
                        uint8_t *out_buf, size_t out_buf_size, size_t *out_len) {
    if (!in || !out_buf || !out_len) return FRAME_ERR_NULL;

    size_t read  = 0;
    size_t write = 0;

    while (read < in_len) {
        uint8_t code = in[read++];
        if (code == 0) return FRAME_ERR_DECODE_FAIL;  // Unexpected delimiter inside frame

        // Copy (code-1) non-zero bytes
        for (uint8_t i = 1; i < code; i++) {
            if (read >= in_len) return FRAME_ERR_DECODE_FAIL;
            if (write >= out_buf_size) return FRAME_ERR_BUF_TOO_SMALL;
            out_buf[write++] = in[read++];
        }

        // If code < 0xFF, the original byte at this position was 0x00
        // (unless we''re at the very end of the stream)
        if (code < 0xFF && read < in_len) {
            if (write >= out_buf_size) return FRAME_ERR_BUF_TOO_SMALL;
            out_buf[write++] = 0x00;
        }
    }

    *out_len = write;
    return FRAME_OK;
}

// ---------- CRC verification ----------
FrameResult frame_verify_fixed(const sensor_frame_fixed_t *frame) {
    if (!frame) return FRAME_ERR_NULL;
    size_t header_len = sizeof(sensor_frame_fixed_t) - sizeof(uint16_t);
    uint16_t expected = crc16_compute((const uint8_t *)frame, header_len);
    return (expected == frame->crc) ? FRAME_OK : FRAME_ERR_CRC_MISMATCH;
}

FrameResult frame_verify_boot(const boot_frame_t *frame) {
    if (!frame) return FRAME_ERR_NULL;
    size_t header_len = sizeof(boot_frame_t) - sizeof(uint16_t);
    uint16_t expected = crc16_compute((const uint8_t *)frame, header_len);
    return (expected == frame->crc) ? FRAME_OK : FRAME_ERR_CRC_MISMATCH;
}
