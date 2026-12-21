#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    DON_BADGE_LOCAL, DON_BADGE_WAIT, DON_BADGE_RUNNING,
    DON_BADGE_CURRENT, DON_BADGE_FAILED, DON_BADGE_OFFLINE
} don_sync_badge_t;

static inline don_sync_badge_t don_sync_badge_pick(bool online,bool working,bool failed,
    bool verified,bool requested,uint32_t completed,uint32_t original,uint32_t elapsed)
{
    if(!online)return DON_BADGE_OFFLINE;
    if(working)return DON_BADGE_RUNNING;
    if(requested&&elapsed<1000)return completed==original?DON_BADGE_WAIT:DON_BADGE_RUNNING;
    if(requested&&completed==original)
        return elapsed<45000?DON_BADGE_WAIT:DON_BADGE_FAILED;
    if(failed)return DON_BADGE_FAILED;
    return verified?DON_BADGE_CURRENT:DON_BADGE_LOCAL;
}
