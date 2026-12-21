#pragma once
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include "don_reminder.h"
#define DON_FOCUS_MAX 5u
static inline bool don_focus_eligible(const char *owner,const char *status)
{
    return !strcmp(owner,"Yo")&&(!strcmp(status,"Pendiente")||!strcmp(status,"En curso"));
}
static inline bool don_focus_marked(const char *date,const char *today)
{
    return today&&today[0]&&date&&!strcmp(date,today);
}
static inline long long don_focus_hour(const don_reminder_config_t *config,const struct tm *t)
{
    if(!t||t->tm_year<123||t->tm_year>200||t->tm_yday<0||t->tm_yday>365||
       t->tm_wday<0||t->tm_wday>6||t->tm_hour<8||t->tm_hour>23||t->tm_min<0||t->tm_min>59)return 0;
    if(config&&config->work){
        if(!don_reminder_slot(config,t))return 0;
    }else if(t->tm_hour>=20)return 0;
    return (don_reminder_days(t->tm_year+1900)+t->tm_yday)*24+t->tm_hour;
}
