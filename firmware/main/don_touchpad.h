#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Contact-only pointer. The first 5 px keep small tremors from becoming motion.
   Once dragging, motion is relative to the previous sample, never to the screen. */
typedef struct { int x,y; uint32_t started; bool active,moved; } don_touchpad_t;
static inline void don_touchpad_begin(don_touchpad_t *s,int x,int y,uint32_t now)
{
    *s=(don_touchpad_t){.x=x,.y=y,.started=now,.active=true};
}
static inline void don_touchpad_cancel(don_touchpad_t *s){s->active=false;}
static inline int don_touchpad_scale(int d,int gain)
{
    int v=d*gain/2;
    return v>96?96:v<-96?-96:v;
}
static inline bool don_touchpad_move(don_touchpad_t *s,int x,int y,int *dx,int *dy)
{
    if(!s->active)return false;
    int a=x-s->x,b=y-s->y;
    int sum=(a<0?-a:a)+(b<0?-b:b);
    if(!sum||(!s->moved&&sum<6))return false;
    s->moved=true;s->x=x;s->y=y;
    int gain=sum>25?5:sum>10?4:3;
    *dx=don_touchpad_scale(a,gain);
    *dy=don_touchpad_scale(b,gain);
    return true;
}
static inline bool don_touchpad_release(don_touchpad_t *s,uint32_t now)
{
    bool tap=s->active&&!s->moved&&(uint32_t)(now-s->started)<=350;
    don_touchpad_cancel(s);
    return tap;
}
