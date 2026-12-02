/* Zustand im RTC-Speicher (überlebt Deep Sleep, nicht Power-on; CRC prüft Gültigkeit). */
#pragma once
#include <stdbool.h>

#include "rtc_state.h"

rtc_state_t *rtcmem(void);
/* true, wenn dieser Start ein Deep-Sleep-Wake mit gültigem RTC-Zustand ist. */
bool rtcmem_deep_wake(void);
