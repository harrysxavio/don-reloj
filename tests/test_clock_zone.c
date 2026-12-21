#define _POSIX_C_SOURCE 200809L
#include "don_clock_zone.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    char text[6];
    assert(setenv("TZ",DON_SANTIAGO_TZ,1)==0);
    tzset();
    assert(!don_clock_hhmm(0,text)&&!strcmp(text,"--:--"));
    /* UTC inputs and Santiago clock before/after official seasonal changes. */
    const struct {time_t utc;const char *want;} checks[]={
        {1796565420,"10:57"},
        {1811858220,"09:57"},
        {1806807540,"23:59"},
        {1806807600,"23:00"},
        {1820116740,"23:59"},
        {1820116800,"01:00"},
        {1838257200,"23:00"},
        {1851566400,"01:00"},
        {1870311600,"23:00"}
    };
    for(unsigned i=0;i<sizeof(checks)/sizeof(*checks);i++){
        assert(don_clock_hhmm(checks[i].utc,text));
        if(strcmp(text,checks[i].want)){
            fprintf(stderr,"input %lld gave %s wanted %s\n",(long long)checks[i].utc,text,checks[i].want);
            return 1;
        }
    }
    puts("Santiago display time: March/winter shifts, dst cutovers, and unset clock PASS");
}
