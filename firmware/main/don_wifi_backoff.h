#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t deadline_ms;
    uint8_t failures;
    bool pending, manual;
} don_wifi_backoff_t;

static inline void don_wifi_backoff_cancel(don_wifi_backoff_t *s)
{
    s->pending=false;
}

static inline void don_wifi_backoff_clear(don_wifi_backoff_t *s)
{
    *s=(don_wifi_backoff_t){0};
}

static inline void don_wifi_backoff_queue(don_wifi_backoff_t *s, uint32_t now, bool manual)
{
    if(s->pending) return; /* duplicate disconnect events must not postpone retry */
    static const uint16_t delays_ms[]={2000,5000,10000,20000,30000};
    uint8_t n=s->failures;
    s->deadline_ms=now+(manual?750u:delays_ms[n]);
    if(!manual&&n<4) s->failures=n+1;
    s->manual=manual;
    s->pending=true;
}

static inline bool don_wifi_backoff_take(don_wifi_backoff_t *s, uint32_t now, bool *manual)
{
    /* The 32-bit monotonic clock wraps; maximal deadline is only 30 seconds. */
    if(!s->pending||now-s->deadline_ms>=UINT32_C(0x80000000)) return false;
    s->pending=false;
    *manual=s->manual;
    return true;
}
