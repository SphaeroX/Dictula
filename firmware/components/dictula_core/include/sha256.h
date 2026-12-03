/* SHA-256 (FIPS 180-4), portabel und schrittweise; prüft Firmware-Images beim Update (Task_19). */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t h[8];
    uint64_t bits;
    uint8_t buf[64];
    uint8_t n;
} sha256_ctx_t;

void sha256_init(sha256_ctx_t *c);
void sha256_update(sha256_ctx_t *c, const uint8_t *data, size_t len);
void sha256_final(sha256_ctx_t *c, uint8_t out[32]);
void sha256(const uint8_t *data, size_t len, uint8_t out[32]);
