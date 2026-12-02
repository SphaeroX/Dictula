/* CRC-32/ISO-HDLC (Ethernet, zlib): poly 0x04C11DB7 reflected, init/xorout 0xFFFFFFFF. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define CRC32_INIT 0xFFFFFFFFu

/* Continue a running CRC; start with CRC32_INIT and finish with crc32_final(). */
uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t len);

static inline uint32_t crc32_final(uint32_t crc)
{
    return crc ^ 0xFFFFFFFFu;
}

uint32_t crc32_compute(const uint8_t *data, size_t len);
