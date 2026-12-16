#include "pdm_decim.h"

#include "pdm_filters.h"

/* Stufe 1: je Byteposition im Fenster eine Tabelle (Summe ±h über die 8 Bits). */
static int32_t s_lut[PDM_MAX_BYTES][256];

static void build_lut(const int32_t *h, unsigned nbytes)
{
    for (unsigned j = 0; j < nbytes; j++) {
        for (unsigned v = 0; v < 256; v++) {
            int32_t s = 0;
            for (unsigned i = 0; i < 8; i++) {
                /* Bit i von Byte j (j = 0 neuestes, Bit 0 neuestes) ist Abgriff 8j+i */
                s += ((v >> i) & 1u) ? h[8 * j + i] : -h[8 * j + i];
            }
            s_lut[j][v] = s;
        }
    }
}

void pdm_decim_init(pdm_decim_t *d, pdm_clk_t clk, bool lsb_first)
{
    *d = (pdm_decim_t){0};
    d->lsb_first = lsb_first;
    if (clk == PDM_CLK_1536K) {
        d->nbytes = 32;
        d->words_per_out = 2;
        build_lut(pdm_h1_1536k, 32);
    } else {
        d->nbytes = 16;
        d->words_per_out = 1;
        build_lut(pdm_h1_768k, 16);
    }
}

static uint16_t rev16(uint16_t x)
{
    x = (uint16_t)(((x & 0x5555u) << 1) | ((x >> 1) & 0x5555u));
    x = (uint16_t)(((x & 0x3333u) << 2) | ((x >> 2) & 0x3333u));
    x = (uint16_t)(((x & 0x0F0Fu) << 4) | ((x >> 4) & 0x0F0Fu));
    return (uint16_t)((x << 8) | (x >> 8));
}

static void push_byte(pdm_chan_t *c, uint8_t nbytes, uint8_t b)
{
    c->win[c->pos] = b;
    c->win[c->pos + nbytes] = b;
    c->pos = (uint8_t)(c->pos + 1 == nbytes ? 0 : c->pos + 1);
}

static int32_t stage1(const pdm_chan_t *c, uint8_t nbytes)
{
    const uint8_t *newest = &c->win[c->pos + nbytes - 1];
    int32_t s = 0;
    for (unsigned j = 0; j < nbytes; j++) {
        s += s_lut[j][*(newest - j)];
    }
    return s;
}

/* Gibt true zurück, wenn ein 16-kHz-Wert entstanden ist (*out). */
static bool stage2(pdm_chan_t *c, int32_t x, int32_t *out)
{
    c->ring[c->rpos] = x;
    c->ring[c->rpos + PDM_H2_TAPS] = x;
    c->rpos = (uint8_t)(c->rpos + 1 == PDM_H2_TAPS ? 0 : c->rpos + 1);
    if (++c->phase < 3) {
        return false;
    }
    c->phase = 0;
    const int32_t *newest = &c->ring[c->rpos + PDM_H2_TAPS - 1];
    int64_t acc = 0;
    for (unsigned k = 0; k < PDM_H2_TAPS; k++) {
        acc += (int64_t)pdm_h2[k] * *(newest - k);
    }
    int64_t y = (acc >> 15) * 256;
    if (y > INT32_MAX) {
        y = INT32_MAX;
    } else if (y < INT32_MIN) {
        y = INT32_MIN;
    }
    *out = (int32_t)y;
    return true;
}

size_t pdm_decim_process(pdm_decim_t *d, const uint16_t *words, size_t n, int32_t *lr,
                         size_t max_frames)
{
    size_t frames = 0;
    for (size_t i = 0; i < n; i++) {
        uint8_t ch = d->next_ch;
        d->next_ch ^= 1u;
        pdm_chan_t *c = &d->ch[ch];
        uint16_t w = d->lsb_first ? rev16(words[i]) : words[i];
        push_byte(c, d->nbytes, (uint8_t)(w >> 8)); /* höheres Byte ist älter */
        push_byte(c, d->nbytes, (uint8_t)w);
        if (++c->words < d->words_per_out) {
            continue;
        }
        c->words = 0;
        int32_t y;
        if (!stage2(c, stage1(c, d->nbytes), &y)) {
            continue;
        }
        if (ch == 0) {
            d->pend[0] = y;
        } else if (frames < max_frames) {
            lr[2 * frames] = d->pend[0];
            lr[2 * frames + 1] = y;
            frames++;
        }
    }
    return frames;
}
