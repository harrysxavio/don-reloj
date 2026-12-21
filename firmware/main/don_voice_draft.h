#ifndef DON_VOICE_DRAFT_H
#define DON_VOICE_DRAFT_H
#include <stdbool.h>
#include <stdint.h>

typedef enum { DON_DICT_EMPTY, DON_DICT_QUEUED, DON_DICT_RUNNING, DON_DICT_OK, DON_DICT_FAILED } don_dict_state_t;
typedef struct { don_dict_state_t field[2]; int first; } don_voice_draft_t;
static inline bool don_voice_pending(const don_voice_draft_t *d,int i)
{
    return d->field[i]==DON_DICT_QUEUED || d->field[i]==DON_DICT_RUNNING;
}
static inline bool don_voice_offer(don_voice_draft_t *d,int i)
{
    if(i<0||i>1||don_voice_pending(d,i))return false;
    if(d->field[1-i]!=DON_DICT_QUEUED)d->first=i;
    d->field[i]=DON_DICT_QUEUED;
    return true;
}
static inline int don_voice_claim(don_voice_draft_t *d)
{
    if(d->field[0]==DON_DICT_RUNNING||d->field[1]==DON_DICT_RUNNING)return -1;
    int i=d->field[d->first]==DON_DICT_QUEUED?d->first:1-d->first;
    if(d->field[i]!=DON_DICT_QUEUED)return -1;
    d->field[i]=DON_DICT_RUNNING;
    return i;
}
static inline bool don_voice_finish(don_voice_draft_t *d,int i,bool ok)
{
    if(i<0||i>1||d->field[i]!=DON_DICT_RUNNING)return false;
    d->field[i]=ok?DON_DICT_OK:DON_DICT_FAILED;
    return true;
}
#endif
