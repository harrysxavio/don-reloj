#pragma once

#include <stdbool.h>

/* Optional shared-I2C RTC. Call after display/BSP initialization.
 * The PCF stores UTC; the caller controls local display timezone. */
bool don_clock_rtc_restore(void); /* true only if restored to an unset system clock */
bool don_clock_rtc_save(void); /* call after a successful SNTP time setting */
