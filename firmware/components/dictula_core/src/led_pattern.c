#include "led_pattern.h"

#include <stddef.h>

typedef struct {
    uint8_t leds;
    uint16_t ms;
} step_t;

typedef struct {
    const step_t *steps;
    uint8_t n;
    bool loop;
} pattern_t;

#define R LED_RED
#define G LED_GREEN
#define N(a) (uint8_t)(sizeof(a) / sizeof((a)[0]))

/* Kurze Blitze: Dauerlicht kostet ~4 mA, Schleifen bleiben unter 10 % Einschaltdauer. */
static const step_t s_armed[] = {{G, 20}, {0, 180}};
static const step_t s_recording[] = {{R, 40}, {0, 960}};
static const step_t s_saved[] = {{G, 300}};
static const step_t s_discarded[] = {{R, 80}, {0, 120}, {R, 80}};
static const step_t s_status_ok[] = {{G, 80}, {0, 120}, {G, 80}};
static const step_t s_full[] = {{R, 100}, {0, 150}, {R, 100}, {0, 150}, {R, 100}};
static const step_t s_battery[] = {{R, 50}, {0, 200}, {R, 50}};
static const step_t s_adv[] = {{G, 20}, {0, 1980}};
static const step_t s_sync[] = {{G, 40}, {0, 460}};
static const step_t s_segment[] = {{G, 60}};
static const step_t s_error[] = {{R | G, 500}, {0, 500}, {R | G, 500}, {0, 500}, {R | G, 500}};

static const pattern_t k_patterns[LED_PAT_COUNT] = {
    [LED_PAT_OFF] = {NULL, 0, true},
    [LED_PAT_ARMED] = {s_armed, N(s_armed), true},
    [LED_PAT_RECORDING] = {s_recording, N(s_recording), true},
    [LED_PAT_SAVED] = {s_saved, N(s_saved), false},
    [LED_PAT_DISCARDED] = {s_discarded, N(s_discarded), false},
    [LED_PAT_STATUS_OK] = {s_status_ok, N(s_status_ok), false},
    [LED_PAT_STORAGE_FULL] = {s_full, N(s_full), false},
    [LED_PAT_BATTERY_LOW] = {s_battery, N(s_battery), false},
    [LED_PAT_ADVERTISING] = {s_adv, N(s_adv), true},
    [LED_PAT_SYNC] = {s_sync, N(s_sync), true},
    [LED_PAT_ERROR] = {s_error, N(s_error), false},
    [LED_PAT_SEGMENT] = {s_segment, N(s_segment), false},
};

static uint32_t total_ms(const pattern_t *p)
{
    uint32_t t = 0;
    for (uint8_t i = 0; i < p->n; i++) {
        t += p->steps[i].ms;
    }
    return t;
}

/* Liefert die LEDs zum Zeitpunkt `elapsed` im Muster; *done = Einmal-Muster vorbei. */
static uint8_t eval(const pattern_t *p, uint32_t elapsed, bool *done)
{
    *done = false;
    if (p->n == 0) {
        return 0;
    }
    uint32_t total = total_ms(p);
    if (p->loop) {
        elapsed %= total;
    } else if (elapsed >= total) {
        *done = true;
        return 0;
    }
    for (uint8_t i = 0; i < p->n; i++) {
        if (elapsed < p->steps[i].ms) {
            return p->steps[i].leds;
        }
        elapsed -= p->steps[i].ms;
    }
    return 0;
}

bool led_pattern_loops(led_pattern_id_t p)
{
    return k_patterns[p].loop;
}

void led_engine_init(led_engine_t *e)
{
    *e = (led_engine_t){LED_PAT_OFF, 0, LED_PAT_OFF, 0};
}

void led_engine_play(led_engine_t *e, led_pattern_id_t p, uint32_t now_ms)
{
    if (k_patterns[p].loop) {
        e->bg = p;
        e->bg_start = now_ms;
    } else {
        e->fg = p;
        e->fg_start = now_ms;
    }
}

void led_engine_indicate(led_engine_t *e, led_pattern_id_t p, bool on, uint32_t now_ms)
{
    if (on && e->bg == LED_PAT_OFF) {
        led_engine_play(e, p, now_ms);
    } else if (!on && e->bg == p) {
        led_engine_play(e, LED_PAT_OFF, now_ms);
    }
}

bool led_engine_busy(led_engine_t *e, uint32_t now_ms)
{
    if (e->fg == LED_PAT_OFF) {
        return false;
    }
    bool done;
    (void)eval(&k_patterns[e->fg], now_ms - e->fg_start, &done);
    if (done) {
        /* Hintergrund beginnt nach dem Einmal-Muster von vorn. */
        e->bg_start = e->fg_start + total_ms(&k_patterns[e->fg]);
        e->fg = LED_PAT_OFF;
        return false;
    }
    return true;
}

uint8_t led_engine_output(led_engine_t *e, uint32_t now_ms)
{
    bool done;
    if (led_engine_busy(e, now_ms)) {
        return eval(&k_patterns[e->fg], now_ms - e->fg_start, &done);
    }
    return eval(&k_patterns[e->bg], now_ms - e->bg_start, &done);
}
