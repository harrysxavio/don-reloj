#pragma once
#include <stdbool.h>
static inline bool don_pull_refresh(int x0,int y0,int x1,int y1,bool starts_at_top)
{
    int dx=x1-x0,dy=y1-y0;
    if(dx<0)dx=-dx;
    return starts_at_top&&y0>=57&&y0<=437&&dy>=52&&dy>2*dx;
}
