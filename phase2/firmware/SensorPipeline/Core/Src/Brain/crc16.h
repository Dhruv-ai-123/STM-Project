#ifndef CRC16_H
#define CRC16_H

// =============================================================================
// CRC16-CCITT (False)
// Polynomial : 0x1021
// Initial    : 0xFFFF
// Input/Output reflected: No
// Final XOR  : 0x0000
//
// Reference: openbmc/libmctp crc-16-ccitt implementation pattern.
// Standard used by XMODEM and many embedded serial protocols.
// =============================================================================

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Compute CRC16 over a byte buffer.
// Pass crc=0xFFFF for the first call; chain calls for streaming data.
uint16_t crc16_update(uint16_t crc, const uint8_t *data, size_t len);

// One-shot: always starts with init=0xFFFF.
uint16_t crc16_compute(const uint8_t *data, size_t len);

#ifdef __cplusplus
}
#endif

#endif // CRC16_H
