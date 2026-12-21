#include "don_screen_idle.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
int main(void)
{
    don_screen_idle_t s={.last_activity=100};
    assert(!don_idle_due(&s,30099,30,false));
    assert(don_idle_due(&s,30100,30,false));
    s.panel_off=true;
    assert(!don_idle_due(&s,40000,30,false));
    bool wake=false;
    assert(!don_idle_filter_touch(&s,false,40001,&wake)&&!wake);
    assert(don_idle_filter_touch(&s,true,40005,&wake)&&wake);
    s.panel_off=false; /* verified panel command succeeds */
    assert(don_idle_filter_touch(&s,true,40310,&wake)&&!wake);
    assert(don_idle_filter_touch(&s,false,40500,&wake)&&!wake);
    assert(!don_idle_filter_touch(&s,true,40700,&wake)&&!wake);
    assert(!don_idle_due(&s,70700,30,true)); /* recording blocks sleep */
    assert(!don_idle_due(&s,70701,30,false));
    assert(!don_idle_due(&s,100699,30,false));
    assert(don_idle_due(&s,100700,30,false));
    assert(don_idle_timeout_next(15)==30&&don_idle_timeout_next(30)==60&&don_idle_timeout_next(60)==15);
    s.last_activity=UINT32_MAX-999;
    assert(!don_idle_due(&s,13999,15,false));
    assert(don_idle_due(&s,14000,15,false));
    s.last_activity=14000;
    assert(!don_idle_due(&s,43999,0,false)&&don_idle_due(&s,44000,0,false));
    puts("15/30/60 s, watchdog rollover, recording hold, wake contact consumed: OK");
}
