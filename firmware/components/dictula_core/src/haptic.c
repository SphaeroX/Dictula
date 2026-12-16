#include "haptic.h"

#include <stddef.h>

typedef struct {
    bool on;
    uint16_t ms;
} hstep_t;

typedef struct {
    const hstep_t *steps;
    uint8_t n;
} hpattern_t;

#define N(a) (uint8_t)(sizeof(a) / sizeof((a)[0]))

static const hstep_t s_start[] = {{true, 60}};
static const hstep_t s_saved[] = {{true, 50}, {false, 100}, {true, 50}};
static const hstep_t s_discarded[] = {{true, 250}};
static const hstep_t s_segment[] = {{true, 40}};
static const hstep_t s_error[] = {
    {true, 200}, {false, 150}, {true, 200}, {false, 150}, {true, 200}};

static const hpattern_t k_patterns[HAPTIC_COUNT] = {
    [HAPTIC_OFF] = {NULL, 0},
    [HAPTIC_REC_START] = {s_start, N(s_start)},
    [HAPTIC_SAVED] = {s_saved, N(s_saved)},
    [HAPTIC_DISCARDED] = {s_discarded, N(s_discarded)},
    [HAPTIC_SEGMENT] = {s_segment, N(s_segment)},
    [HAPTIC_ERROR] = {s_error, N(s_error)},
};

void haptic_init(haptic_t *h)
{
    h->pat = HAPTIC_OFF;
    h->start = 0;
}

void haptic_play(haptic_t *h, haptic_pattern_t p, uint32_t now_ms)
{
    h->pat = p < HAPTIC_COUNT ? p : HAPTIC_OFF;
    h->start = now_ms;
}

uint32_t haptic_duration_ms(haptic_pattern_t p)
{
    if (p >= HAPTIC_COUNT) {
        return 0;
    }
    uint32_t t = 0;
    for (uint8_t i = 0; i < k_patterns[p].n; i++) {
        t += k_patterns[p].steps[i].ms;
    }
    return t;
}

bool haptic_busy(const haptic_t *h, uint32_t now_ms)
{
    return h->pat != HAPTIC_OFF && now_ms - h->start < haptic_duration_ms(h->pat);
}

bool haptic_output(const haptic_t *h, uint32_t now_ms, bool mics_on)
{
    if (mics_on || !haptic_busy(h, now_ms)) {
        return false;
    }
    uint32_t t = now_ms - h->start;
    const hpattern_t *p = &k_patterns[h->pat];
    for (uint8_t i = 0; i < p->n; i++) {
        if (t < p->steps[i].ms) {
            return p->steps[i].on;
        }
        t -= p->steps[i].ms;
    }
    return false;
}

uint16_t haptic_duty_permille(uint32_t vsys_mv)
{
    if (vsys_mv == 0) {
        return 0;
    }
    uint32_t d = HAPTIC_TARGET_MV * 1000u / vsys_mv;
    return (uint16_t)(d > 1000u ? 1000u : d);
}
