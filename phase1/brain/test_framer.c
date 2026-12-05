#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "framer.h"
#include "crc16.h"

int main() {
    printf("=========================================\n");
    printf(" WIRE SAFETY TEST (COBS + CRC-16)        \n");
    printf("=========================================\n\n");

    sensor_frame_fixed_t frame_in = {0};
    
    // 1. Pack Frame (computes CRC)
    FrameResult res = frame_pack_fixed(&frame_in, 1, 42, 1000, 0.0f, 505, false, FLAG_AGGREGATED);
    assert(res == FRAME_OK);

    uint8_t cobs_buffer[64];
    size_t cobs_len = 0;
    
    // 2. Encode
    res = cobs_encode((uint8_t*)&frame_in, sizeof(frame_in), cobs_buffer, sizeof(cobs_buffer), &cobs_len);
    assert(res == FRAME_OK && cobs_len > 0);
    printf("[PASS] Frame Encoded (len: %zu bytes, includes COBS delimiter)\n", cobs_len);

    // 3. Decode (Perfect Transmission)
    sensor_frame_fixed_t frame_out = {0};
    size_t decoded_len = 0;
    // Decode expects length WITHOUT the trailing 0x00 delimiter
    res = cobs_decode(cobs_buffer, cobs_len - 1, (uint8_t*)&frame_out, sizeof(frame_out), &decoded_len);
    assert(res == FRAME_OK);
    
    // 4. Verify CRC
    res = frame_verify_fixed(&frame_out);
    assert(res == FRAME_OK);
    assert(frame_out.seq_num == 42 && frame_out.value.i == 505);
    printf("[PASS] Frame Decoded successfully (CRC Match)\n");

    // 5. Corrupt a bit and test CRC rejection
    // Recopy to reset
    memcpy(&frame_out, &frame_in, sizeof(frame_in));
    uint8_t *raw_ptr = (uint8_t*)&frame_out;
    raw_ptr[4] ^= 0x01; // Flip one bit in payload
    res = frame_verify_fixed(&frame_out);
    assert(res == FRAME_ERR_CRC_MISMATCH); // Should fail CRC!
    printf("[PASS] CRC-16 correctly rejected corrupted frame\n");

    // 6. Truncation test during decode
    res = cobs_decode(cobs_buffer, cobs_len - 3, (uint8_t*)&frame_out, sizeof(frame_out), &decoded_len);
    // Depending on COBS implementation, this might fail decode or decode successfully but fail CRC
    if (res == FRAME_OK) {
        res = frame_verify_fixed(&frame_out);
        assert(res == FRAME_ERR_CRC_MISMATCH);
    } else {
        assert(res == FRAME_ERR_DECODE_FAIL);
    }
    printf("[PASS] Truncated frame safely rejected\n");

    printf("\nAll Wire Safety tests passed!\n");
    return 0;
}
