#include "ble_policy.h"

#include <string.h>

static bool before(uint32_t now, uint32_t until)
{
    return (int32_t)(until - now) > 0;
}

void blep_init(ble_policy_t *p)
{
    memset(p, 0, sizeof *p);
}

static void open_adv(ble_policy_t *p, uint32_t now, uint32_t dur)
{
    uint32_t until = now + dur;
    if (!p->adv_valid || before(p->adv_until, until)) {
        p->adv_until = until;
        p->adv_valid = true;
    }
}

static void open_pair(ble_policy_t *p, uint32_t now)
{
    p->pair_until = now + BLEP_PAIR_WINDOW_MS;
    p->pair_valid = true;
    open_adv(p, now, BLEP_PAIR_WINDOW_MS);
}

void blep_event(ble_policy_t *p, blep_event_t ev, uint32_t now_ms)
{
    switch (ev) {
    case BLEP_EV_CLICK:
        open_adv(p, now_ms, BLEP_ADV_WINDOW_MS);
        if (p->nclicks == 3) {
            p->clicks[0] = p->clicks[1];
            p->clicks[1] = p->clicks[2];
            p->nclicks = 2;
        }
        p->clicks[p->nclicks++] = now_ms;
        if (p->nclicks == 3 && p->clicks[2] - p->clicks[0] < BLEP_TRIPLE_WINDOW_MS) {
            open_pair(p, now_ms);
            p->nclicks = 0;
        }
        break;
    case BLEP_EV_RECORD_DONE:
        open_adv(p, now_ms, BLEP_ADV_WINDOW_MS);
        break;
    case BLEP_EV_PAIR_REQUEST:
        open_pair(p, now_ms);
        break;
    }
}

bool blep_pairing_open(const ble_policy_t *p, uint32_t now_ms)
{
    return p->pair_valid && before(now_ms, p->pair_until);
}

bool blep_advertise(const ble_policy_t *p, uint32_t now_ms, bool usb, bool connected)
{
    if (connected) {
        return false;
    }
    return usb || (p->adv_valid && before(now_ms, p->adv_until));
}

bool blep_radio_needed(const ble_policy_t *p, uint32_t now_ms, bool usb, bool connected)
{
    return connected || blep_advertise(p, now_ms, usb, false);
}

bool blep_peer_allowed(const ble_policy_t *p, uint32_t now_ms, bool bonded)
{
    return bonded || blep_pairing_open(p, now_ms);
}
