#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

typedef struct { int64_t last_civil_slot; } don_reminder_state_t;
typedef struct {
    uint16_t interval,start,end; /* minutes, local civil time */
    uint8_t days; /* Sunday bit 0, Saturday bit 6 */
    bool work;
} don_reminder_config_t;

#define DON_REMINDER_DEFAULT { .interval=30, .start=450, .end=1050, .days=0x3e, .work=true }

static inline bool don_reminder_config_valid(const don_reminder_config_t *c)
{
    return c&&c->interval>=30&&c->interval<=1440&&c->interval%30==0&&
           c->start<1440&&c->end<1440&&c->start!=c->end&&c->days&&!(c->days&0x80);
}
static inline int64_t don_reminder_days(int year)
{
    int64_t prev=(int64_t)year-1;
    return prev*365+prev/4-prev/100+prev/400;
}
static inline int64_t don_reminder_slot(const don_reminder_config_t *c,const struct tm *l)
{
    if(!don_reminder_config_valid(c)||!l||l->tm_wday<0||l->tm_wday>6||
       l->tm_hour<0||l->tm_hour>23||l->tm_min<0||l->tm_min>59||
       l->tm_year<0||l->tm_year>10000||l->tm_yday<0||
       l->tm_yday>=don_reminder_days(l->tm_year+1901)-don_reminder_days(l->tm_year+1900))return 0;
    int weekday=l->tm_wday;
    unsigned m=(unsigned)l->tm_hour*60+(unsigned)l->tm_min;
    int64_t day=don_reminder_days(l->tm_year+1900)+l->tm_yday;
    if(!c->work){
        const int64_t absolute=day*1440+m;
        return absolute/c->interval*c->interval;
    }
    if(c->start<c->end) {
        if(m<c->start||m>=c->end)return 0;
    } else if(m<c->start) {
        if(m>=c->end)return 0;
        m+=1440;--day;weekday=(weekday+6)%7;
    }
    if(!(c->days&(1u<<weekday)))return 0;
    return day*1440+c->start+(m-c->start)/c->interval*c->interval;
}
static inline bool don_reminder_fire(don_reminder_state_t *s,const don_reminder_config_t *c,const struct tm *l)
{
    const int64_t slot=don_reminder_slot(c,l);
    if(!s||slot<=s->last_civil_slot)return false;
    s->last_civil_slot=slot;
    return true;
}
/* The snooze can ring inside the same regular interval, but never outside an enabled work window. */
static inline bool don_reminder_due(don_reminder_state_t *s,const don_reminder_config_t *c,
                                   const struct tm *l,time_t now,time_t *snooze)
{
    if(!s||!snooze)return false;
    if(*snooze) {
        if(now<*snooze||!don_reminder_slot(c,l))return false;
        *snooze=0;
        (void)don_reminder_fire(s,c,l);
        return true;
    }
    return don_reminder_fire(s,c,l);
}
static inline bool don_reminder_consume(don_reminder_state_t *s,const struct tm *l)
{
    const don_reminder_config_t c=DON_REMINDER_DEFAULT;
    return don_reminder_fire(s,&c,l);
}
