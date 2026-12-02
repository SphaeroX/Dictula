#include "adpcm.h"

static const int8_t k_index[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

static const int16_t k_step[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,   21,    23,
    25,    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,   73,    80,
    88,    97,    107,   118,   130,   143,   157,   173,   190,   209,   230,  253,   279,
    307,   337,   371,   408,   449,   494,   544,   598,   658,   724,   796,  876,   963,
    1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,  2272,  2499,  2749, 3024,  3327,
    3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,  9493, 10442, 11487,
    12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

static void advance(adpcm_state_t *st, uint8_t code, int32_t vpdiff)
{
    int32_t p = st->pred + ((code & 8) ? -vpdiff : vpdiff);
    if (p > 32767) {
        p = 32767;
    } else if (p < -32768) {
        p = -32768;
    }
    st->pred = (int16_t)p;
    int32_t idx = st->index + k_index[code & 0x0F];
    if (idx < 0) {
        idx = 0;
    } else if (idx > 88) {
        idx = 88;
    }
    st->index = (uint8_t)idx;
}

uint8_t adpcm_encode_sample(adpcm_state_t *st, int16_t x)
{
    int32_t step = k_step[st->index];
    int32_t diff = (int32_t)x - st->pred;
    uint8_t code = 0;
    if (diff < 0) {
        code = 8;
        diff = -diff;
    }
    int32_t vpdiff = step >> 3;
    if (diff >= step) {
        code |= 4;
        diff -= step;
        vpdiff += step;
    }
    step >>= 1;
    if (diff >= step) {
        code |= 2;
        diff -= step;
        vpdiff += step;
    }
    step >>= 1;
    if (diff >= step) {
        code |= 1;
        vpdiff += step;
    }
    advance(st, code, vpdiff);
    return code;
}

int16_t adpcm_decode_sample(adpcm_state_t *st, uint8_t code)
{
    int32_t step = k_step[st->index];
    int32_t vpdiff = step >> 3;
    if (code & 4) {
        vpdiff += step;
    }
    if (code & 2) {
        vpdiff += step >> 1;
    }
    if (code & 1) {
        vpdiff += step >> 2;
    }
    advance(st, code, vpdiff);
    return st->pred;
}

size_t adpcm_encode_frame(adpcm_state_t *st, const int16_t *in, uint8_t *out)
{
    out[0] = (uint8_t)st->pred;
    out[1] = (uint8_t)((uint16_t)st->pred >> 8);
    out[2] = st->index;
    out[3] = 0;
    for (int i = 0; i < ADPCM_FRAME_SAMPLES; i += 2) {
        uint8_t lo = adpcm_encode_sample(st, in[i]);
        uint8_t hi = adpcm_encode_sample(st, in[i + 1]);
        out[4 + i / 2] = (uint8_t)(lo | (hi << 4));
    }
    return ADPCM_FRAME_BYTES;
}

int adpcm_decode_frame(const uint8_t *in, size_t len, int16_t *out)
{
    if (len != ADPCM_FRAME_BYTES || in[2] > 88) {
        return -1;
    }
    adpcm_state_t st = {(int16_t)(in[0] | (in[1] << 8)), in[2]};
    for (int i = 0; i < ADPCM_FRAME_SAMPLES; i += 2) {
        out[i] = adpcm_decode_sample(&st, in[4 + i / 2] & 0x0F);
        out[i + 1] = adpcm_decode_sample(&st, in[4 + i / 2] >> 4);
    }
    return 0;
}
