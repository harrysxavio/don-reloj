#pragma once
#include <stdint.h>

enum { DON_MOTION_COUNT=5, DON_MOTION_FRAMES=9 };
static inline unsigned don_motion_pick(unsigned last,uint32_t random_value)
{
    if(last>=DON_MOTION_COUNT)return random_value%DON_MOTION_COUNT;
    const unsigned candidate=random_value%(DON_MOTION_COUNT-1);
    return candidate>=last?candidate+1:candidate;
}
static inline unsigned don_motion_frame(int32_t elapsed,unsigned step_ms)
{
    if(!step_ms||elapsed<=0)return 0;
    const unsigned frame=(unsigned)elapsed/step_ms;
    return frame<DON_MOTION_FRAMES?frame:DON_MOTION_FRAMES-1;
}
