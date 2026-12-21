#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
enum { DON_OUTBOX_MAX=64 };
typedef struct { uint32_t seq; const char *id; bool eligible; } don_outbox_plan_t;
static inline int don_outbox_next(const don_outbox_plan_t a[DON_OUTBOX_MAX])
{
    int pick=-1;
    for(unsigned i=0;i<DON_OUTBOX_MAX;i++){
        if(!a[i].seq||!a[i].eligible)continue;
        bool blocked=false;
        for(unsigned j=0;j<DON_OUTBOX_MAX;j++)if(a[j].seq&&a[j].seq<a[i].seq&&
                                                  !strcmp(a[j].id,a[i].id)){blocked=true;break;}
        if(!blocked&&(pick<0||a[i].seq<a[pick].seq))pick=(int)i;
    }
    return pick;
}
