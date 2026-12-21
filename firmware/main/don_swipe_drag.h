#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef enum { DON_SWIPE_AXIS_NONE, DON_SWIPE_AXIS_HORIZONTAL, DON_SWIPE_AXIS_VERTICAL } don_swipe_axis_t;
typedef enum { DON_SWIPE_NONE, DON_SWIPE_LEFT, DON_SWIPE_RIGHT, DON_SWIPE_UP, DON_SWIPE_DOWN } don_swipe_direction_t;
typedef struct {
    int16_t start_x,start_y;
    int32_t dx,dy;
    don_swipe_axis_t axis;
    bool active;
} don_swipe_drag_t;
static inline void don_swipe_drag_cancel(don_swipe_drag_t *d)
{
    d->dx=d->dy=0;d->axis=DON_SWIPE_AXIS_NONE;d->active=false;
}
static inline void don_swipe_drag_begin(don_swipe_drag_t *d,int16_t x,int16_t y)
{
    don_swipe_drag_cancel(d);d->start_x=x;d->start_y=y;d->active=true;
}
static inline void don_swipe_drag_update(don_swipe_drag_t *d,int16_t x,int16_t y)
{
    if(!d->active)return;
    d->dx=(int32_t)x-d->start_x;d->dy=(int32_t)y-d->start_y;
    if(d->axis!=DON_SWIPE_AXIS_NONE)return;
    int32_t ax=d->dx<0?-d->dx:d->dx,ay=d->dy<0?-d->dy:d->dy;
    if(ax>=12&&2*ax>=3*ay)d->axis=DON_SWIPE_AXIS_HORIZONTAL;
    else if(ay>=12&&2*ay>=3*ax)d->axis=DON_SWIPE_AXIS_VERTICAL;
}
static inline don_swipe_direction_t don_swipe_drag_end(don_swipe_drag_t *d,int16_t x,int16_t y)
{
    if(!d->active)return DON_SWIPE_NONE;
    don_swipe_drag_update(d,x,y);d->active=false;
    if(d->axis==DON_SWIPE_AXIS_HORIZONTAL&&d->dx<=-40)return DON_SWIPE_LEFT;
    if(d->axis==DON_SWIPE_AXIS_HORIZONTAL&&d->dx>=40)return DON_SWIPE_RIGHT;
    if(d->axis==DON_SWIPE_AXIS_VERTICAL&&d->dy<=-48)return DON_SWIPE_UP;
    if(d->axis==DON_SWIPE_AXIS_VERTICAL&&d->dy>=48)return DON_SWIPE_DOWN;
    return DON_SWIPE_NONE;
}
