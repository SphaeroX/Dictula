#include "rtcmem.h"

#include "esp_attr.h"
#include "esp_system.h"

static RTC_NOINIT_ATTR rtc_state_t s_state;

rtc_state_t *rtcmem(void)
{
    return &s_state;
}

bool rtcmem_deep_wake(void)
{
    return esp_reset_reason() == ESP_RST_DEEPSLEEP && rtc_state_valid(&s_state);
}
