#include "battery_model.h"

#include <string.h>

#include "crc32.h"

#define UAMS_PER_UAH 3600000ull /* µA·ms je µAh */

void bm_init(battery_model_t *bm, uint64_t cap_uah, uint64_t level_uah)
{
    memset(bm, 0, sizeof *bm);
    bm->cap_uah = cap_uah;
    bm->level_uah = level_uah > cap_uah ? cap_uah : level_uah;
}

void bm_account(battery_model_t *bm, bm_state_t state, uint32_t ms)
{
    if (state == BM_STATE_USB) {
        bm->usb_run_ms += ms;
        bm->chg_rem += (uint64_t)BM_CHARGE_UA * ms;
        bm->level_uah += bm->chg_rem / UAMS_PER_UAH;
        bm->chg_rem %= UAMS_PER_UAH;
        if (bm->level_uah > bm->cap_uah || bm->usb_run_ms >= BM_USB_FULL_MS) {
            bm->level_uah = bm->cap_uah;
        }
        if (bm->usb_run_ms >= BM_USB_FULL_MS) {
            bm->brownout = false;
        }
        return;
    }
    bm->usb_run_ms = 0;
    bm->rem_uams += (uint64_t)BM_CURRENT_UA[state] * ms;
    uint64_t used = bm->rem_uams / UAMS_PER_UAH;
    bm->rem_uams %= UAMS_PER_UAH;
    bm->level_uah = used >= bm->level_uah ? 0 : bm->level_uah - used;
}

uint8_t bm_percent(const battery_model_t *bm)
{
    if (bm->cap_uah == 0) {
        return 0;
    }
    return (uint8_t)(bm->level_uah * 100u / bm->cap_uah);
}

bool bm_low(const battery_model_t *bm)
{
    return bm->brownout || bm_percent(bm) <= BM_LOW_PERCENT;
}

void bm_brownout(battery_model_t *bm)
{
    uint64_t low = bm->cap_uah * (BM_LOW_PERCENT / 2u) / 100u;
    if (bm->level_uah > low) {
        bm->level_uah = low;
    }
    bm->brownout = true;
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) {
        p[i] = (uint8_t)(v >> (8 * i));
    }
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void bm_save(const battery_model_t *bm, uint8_t out[BM_BLOB_SIZE])
{
    put32(out, (uint32_t)bm->level_uah);
    put32(out + 4, (uint32_t)bm->cap_uah);
    put32(out + 8, bm->brownout ? 1u : 0u);
    put32(out + 12, crc32_compute(out, 12));
}

bool bm_load(battery_model_t *bm, const uint8_t *in, size_t len)
{
    if (len != BM_BLOB_SIZE || get32(in + 12) != crc32_compute(in, 12)) {
        return false;
    }
    bm_init(bm, get32(in + 4), get32(in));
    bm->brownout = get32(in + 8) != 0;
    return true;
}

void bm_set_full(battery_model_t *bm)
{
    bm->level_uah = bm->cap_uah;
    bm->rem_uams = 0;
    bm->chg_rem = 0;
    bm->brownout = false;
}
