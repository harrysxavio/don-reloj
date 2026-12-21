#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Advertising errors are recoverable and must not poison NimBLE for this boot.
   Retry with backoff; after 5 failures stop until a local user asks to retry. */
typedef struct { int64_t next; unsigned count; } don_mando_retry_t;
static inline bool don_mando_retry_paused(const don_mando_retry_t *r){return r->count>=5;}
static inline bool don_mando_retry_due(const don_mando_retry_t *r,int64_t now)
{
    return !don_mando_retry_paused(r)&&now>=r->next;
}
static inline void don_mando_retry_reset(don_mando_retry_t *r,int64_t now)
{
    *r=(don_mando_retry_t){.next=now};
}
static inline void don_mando_retry_fail(don_mando_retry_t *r,int64_t now)
{
    if(r->count<5)r->count++;
    static const unsigned delay[]={350,700,1400,2200,3000};
    r->next=now+delay[r->count-1];
}
