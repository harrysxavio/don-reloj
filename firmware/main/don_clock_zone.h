#pragma once
#include <time.h>
#include <stdbool.h>
#include <string.h>

#define DON_SANTIAGO_TZ "CLT4CLST3,M9.1.6/24,M4.1.6/24"
/* No Unix epoch placeholder. The threshold also accepts a valid RTC after restart. */
static inline bool don_clock_hhmm(time_t now,char out[6])
{
    struct tm t;
    if(now>1700000000&&localtime_r(&now,&t)&&strftime(out,6,"%H:%M",&t)==5)return true;
    memcpy(out,"--:--",6);return false;
}
