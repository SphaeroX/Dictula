#include "rtc_state.h"

#include <stddef.h>

#include "crc32.h"

static uint32_t calc(const rtc_state_t *s)
{
    return crc32_compute((const uint8_t *)s, offsetof(rtc_state_t, crc));
}

void rtc_state_seal(rtc_state_t *s, uint32_t boot_id, uint32_t battery_level_uah)
{
    s->magic = RTC_STATE_MAGIC;
    s->boot_id = boot_id;
    s->battery_level_uah = battery_level_uah;
    s->deep_cycles++;
    s->crc = calc(s);
}

bool rtc_state_valid(const rtc_state_t *s)
{
    return s->magic == RTC_STATE_MAGIC && s->crc == calc(s);
}
