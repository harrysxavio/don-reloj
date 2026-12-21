#pragma once
#include <stdbool.h>
#include <stdint.h>

#define DON_IDLE_DEFAULT 30u
typedef struct {
    uint32_t last_activity;
    bool panel_off, ignore_contact;
} don_screen_idle_t;

static inline bool don_idle_timeout_valid(unsigned seconds)
{
    return seconds==15u||seconds==30u||seconds==60u;
}
static inline unsigned don_idle_timeout_next(unsigned seconds)
{
    return seconds==15u?30u:seconds==30u?60u:15u;
}
static inline bool don_idle_due(don_screen_idle_t *s,uint32_t now,unsigned seconds,bool hold_awake)
{
    if(hold_awake)s->last_activity=now;
    if(!don_idle_timeout_valid(seconds))seconds=DON_IDLE_DEFAULT;
    return !hold_awake&&!s->panel_off&&(uint32_t)(now-s->last_activity)>=seconds*1000u;
}
/* Do not forward any part of the contact that woke the screen. */
static inline bool don_idle_filter_touch(don_screen_idle_t *s,bool pressed,uint32_t now,bool *wake)
{
    *wake=s->panel_off&&pressed;
    if(pressed){
        s->last_activity=now;
        if(s->panel_off)s->ignore_contact=true;
    }
    if(!s->ignore_contact)return false;
    if(!pressed){
        s->ignore_contact=false;
        s->last_activity=now;
    }
    return true;
}
