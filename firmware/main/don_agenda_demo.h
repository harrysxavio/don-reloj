#ifndef DON_AGENDA_DEMO_H
#define DON_AGENDA_DEMO_H
#include <stdbool.h>
#include <stdint.h>

enum { DON_AGENDA_WARNING_MS=60000, DON_AGENDA_START_MS=31*60000 };
typedef enum { DON_AGENDA_IDLE, DON_AGENDA_ARMED, DON_AGENDA_NOTICE, DON_AGENDA_ACK } don_agenda_stage_t;
typedef struct { uint32_t began; don_agenda_stage_t stage; bool sound_pending; } don_agenda_demo_t;

static inline void don_agenda_begin(don_agenda_demo_t *d,uint32_t now)
{
    *d=(don_agenda_demo_t){.began=now,.stage=DON_AGENDA_ARMED};
}
static inline void don_agenda_cancel(don_agenda_demo_t *d){*d=(don_agenda_demo_t){0};}
static inline uint32_t don_agenda_remaining_ms(const don_agenda_demo_t *d,uint32_t now)
{
    uint32_t elapsed=now-d->began; /* Wrap-safe for this 31-minute test. */
    return d->stage==DON_AGENDA_IDLE||elapsed>=DON_AGENDA_START_MS?0:DON_AGENDA_START_MS-elapsed;
}
static inline don_agenda_stage_t don_agenda_update(don_agenda_demo_t *d,uint32_t now)
{
    if(d->stage==DON_AGENDA_IDLE)return DON_AGENDA_IDLE;
    uint32_t elapsed=now-d->began;
    if(elapsed>=DON_AGENDA_START_MS)don_agenda_cancel(d);
    else if(d->stage==DON_AGENDA_ARMED&&elapsed>=DON_AGENDA_WARNING_MS){
        d->stage=DON_AGENDA_NOTICE;d->sound_pending=true;
    }
    return d->stage;
}
static inline bool don_agenda_sound_due(const don_agenda_demo_t *d){return d->stage==DON_AGENDA_NOTICE&&d->sound_pending;}
static inline void don_agenda_sound_handled(don_agenda_demo_t *d){d->sound_pending=false;}
static inline void don_agenda_ack(don_agenda_demo_t *d)
{
    if(d->stage==DON_AGENDA_NOTICE){d->stage=DON_AGENDA_ACK;d->sound_pending=false;}
}
#endif
