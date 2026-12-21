#pragma once

#include "don_imu.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Gesture recognition uses signed accel (minus the initial gravity vector)
 * and gyro in the watch frame, not just the size of a shake. It runs only on
 * an explicitly armed screen. Call feed on the UI thread every ~25 ms. */
enum {
    DON_GESTURE_SLOTS = 12,
    DON_GESTURE_POINTS = 10,
    DON_GESTURE_AXES = 6,
    DON_GESTURE_RAW = 64
};

#define DON_GESTURE_FORMAT UINT32_C(0x44474c31) /* DGL1 */

typedef struct {
    int8_t value[DON_GESTURE_POINTS][DON_GESTURE_AXES]; /* -100..100 */
    uint8_t duration; /* centiseconds, 7..125; zero denotes empty */
} don_gesture_shape_t;

typedef struct {
    uint32_t format;
    don_gesture_shape_t sample[DON_GESTURE_SLOTS][2];
} don_gesture_bank_t;

typedef enum {
    DON_GESTURE_NONE,
    DON_GESTURE_READY,
    DON_GESTURE_REPEAT,
    DON_GESTURE_SAVED,
    DON_GESTURE_RETRY,
    DON_GESTURE_DUPLICATE,
    DON_GESTURE_FIRED
} don_gesture_event_t;

typedef enum { DON_GL_QUIET, DON_GL_WAIT, DON_GL_RECORD } don_gl_phase_t;
typedef struct {
    int16_t value[DON_GESTURE_AXES];
    uint16_t t;
} don_gl_raw_t;

typedef struct {
    don_gesture_shape_t first;
    don_gl_raw_t raw[DON_GESTURE_RAW];
    uint64_t last, quiet_at, onset, active_at, cooldown;
    int16_t previous[3], baseline[3];
    unsigned slot, count, last_active, active_count;
    bool active, training, has_first, quiet, seen, ready_announced;
    don_gl_phase_t phase;
} don_gesture_session_t;

static inline void don_gesture_bank_init(don_gesture_bank_t *bank)
{
    memset(bank,0,sizeof(*bank));
    bank->format=DON_GESTURE_FORMAT;
}
static inline unsigned don_gl_abs(int v) { return (unsigned)(v<0?-v:v); }

static inline bool don_gl_shape_valid(const don_gesture_shape_t *shape)
{
    if(shape->duration&&(shape->duration<7||shape->duration>125))return false;
    unsigned total=0;
    for(unsigned i=0;i<DON_GESTURE_POINTS;i++){
        for(unsigned j=0;j<DON_GESTURE_AXES;j++){
            unsigned k=don_gl_abs(shape->value[i][j]);
            if(k>100)return false;
            total+=k;
        }
    }
    return shape->duration?total>=120:total==0;
}
static inline bool don_gesture_bank_valid(const don_gesture_bank_t *bank)
{
    if(!bank||bank->format!=DON_GESTURE_FORMAT)return false;
    for(unsigned i=0;i<DON_GESTURE_SLOTS;i++){
        const don_gesture_shape_t *p=bank->sample[i];
        if(!don_gl_shape_valid(&p[0])||!don_gl_shape_valid(&p[1])||
           ((p[0].duration==0)!=(p[1].duration==0)))return false;
    }
    return true;
}
static inline bool don_gesture_bound(const don_gesture_bank_t *bank,unsigned slot)
{
    return bank&&bank->format==DON_GESTURE_FORMAT&&slot<DON_GESTURE_SLOTS&&
           bank->sample[slot][0].duration&&bank->sample[slot][1].duration;
}
static inline void don_gesture_forget(don_gesture_bank_t *bank,unsigned slot)
{
    if(bank&&slot<DON_GESTURE_SLOTS)memset(bank->sample[slot],0,sizeof(bank->sample[slot]));
}
static inline void don_gesture_listen(don_gesture_session_t *session)
{
    memset(session,0,sizeof(*session));
    session->active=true;
}
static inline void don_gesture_train(don_gesture_session_t *session,unsigned slot)
{
    don_gesture_listen(session);
    session->active=slot<DON_GESTURE_SLOTS;
    session->training=true;
    session->slot=slot;
}
static inline uint64_t don_gl_energy3(const int16_t *v)
{
    return (uint64_t)((int64_t)v[0]*v[0]+(int64_t)v[1]*v[1]+(int64_t)v[2]*v[2]);
}
static inline uint64_t don_gl_delta3(const int16_t *a,const int16_t *b)
{
    int32_t x=(int32_t)a[0]-b[0],y=(int32_t)a[1]-b[1],z=(int32_t)a[2]-b[2];
    return (uint64_t)((int64_t)x*x+(int64_t)y*y+(int64_t)z*z);
}
static inline void don_gl_seek_quiet(don_gesture_session_t *s)
{
    s->phase=DON_GL_QUIET;
    s->quiet=false;
    s->count=s->last_active=s->active_count=0;
}

/* Resample on a relative time scale to accept different speeds, then scale
 * accel/gyro separately. Do not magnify tiny gyro/noise for a translation. */
static inline bool don_gl_shape(const don_gesture_session_t *s,don_gesture_shape_t *shape)
{
    if(s->last_active<4||s->active_count<4)return false;
    const unsigned end=s->raw[s->last_active-1].t;
    if(end<70||end>1250)return false;
    unsigned peak[2]={0,0};
    int16_t vals[DON_GESTURE_POINTS][DON_GESTURE_AXES];
    unsigned lo=0;
    for(unsigned i=0;i<DON_GESTURE_POINTS;i++){
        unsigned t=end*i/(DON_GESTURE_POINTS-1);
        while(lo+1<s->last_active-1&&s->raw[lo+1].t<t)lo++;
        const don_gl_raw_t *a=&s->raw[lo],*b=&s->raw[lo+1];
        unsigned span=b->t-a->t;
        for(unsigned j=0;j<DON_GESTURE_AXES;j++){
            int value=a->value[j];
            if(span)value+=((int32_t)b->value[j]-value)*(int)(t-a->t)/(int)span;
            vals[i][j]=(int16_t)value;
            unsigned *p=&peak[j/3], mag=don_gl_abs(value);
            if(mag>*p)*p=mag;
        }
    }
    if(peak[0]<200&&peak[1]<100)return false;
    for(unsigned i=0;i<DON_GESTURE_POINTS;i++){
        for(unsigned j=0;j<DON_GESTURE_AXES;j++){
            unsigned g=j/3;
            int divisor=g?160:350;
            if(peak[g]>(unsigned)divisor)divisor=(int)peak[g];
            shape->value[i][j]=(int8_t)((int)vals[i][j]*100/divisor);
        }
    }
    shape->duration=(uint8_t)((end+5)/10);
    return don_gl_shape_valid(shape);
}

/* Error from 0 (same) to about 1000 (opposite/unrelated). A one-time-point
 * phase offset accommodates slightly early/late wrist snaps. */
static inline unsigned don_gl_error(const don_gesture_shape_t *a,const don_gesture_shape_t *b)
{
    unsigned best=1400;
    for(int shift=-1;shift<=1;shift++){
        unsigned cost=0,total=0;
        for(int i=-1;i<=DON_GESTURE_POINTS;i++){
            int k=i+shift;
            for(unsigned j=0;j<DON_GESTURE_AXES;j++){
                const int x=(i>=0&&i<DON_GESTURE_POINTS)?a->value[i][j]:0;
                const int y=(k>=0&&k<DON_GESTURE_POINTS)?b->value[k][j]:0;
                const unsigned weight=j<3?2u:3u;
                cost+=weight*don_gl_abs(x-y);
                total+=weight*(don_gl_abs(x)+don_gl_abs(y));
            }
        }
        unsigned err=total?1000u*cost/total:1100u;
        if(shift)err+=60;
        if(err<best)best=err;
    }
    unsigned a_spin=0,b_spin=0;
    for(unsigned i=0;i<DON_GESTURE_POINTS;i++){
        for(unsigned j=3;j<DON_GESTURE_AXES;j++){
            unsigned va=don_gl_abs(a->value[i][j]),vb=don_gl_abs(b->value[i][j]);
            if(va>a_spin)a_spin=va;
            if(vb>b_spin)b_spin=vb;
        }
    }
    /* A straight shake can look like part of a snap on the accel alone. */
    if((a_spin>=70&&b_spin<30)||(b_spin>=70&&a_spin<30))best+=275;
    unsigned shorter=a->duration<b->duration?a->duration:b->duration;
    unsigned longer=a->duration>b->duration?a->duration:b->duration;
    if(longer>shorter*2)best+=55;
    if(longer>shorter*3)best+=100;
    return best;
}
static inline unsigned don_gl_to_slot(const don_gesture_shape_t *candidate,
                                       const don_gesture_bank_t *bank,unsigned slot)
{
    const don_gesture_shape_t *saved=bank->sample[slot];
    const unsigned a=don_gl_error(candidate,&saved[0]),b=don_gl_error(candidate,&saved[1]);
    return a<b?a:b;
}
static inline don_gesture_event_t don_gl_result(don_gesture_session_t *s,don_gesture_bank_t *bank,
                                                const don_gesture_shape_t *shape,uint64_t ts,unsigned *slot)
{
    unsigned match=DON_GESTURE_SLOTS,dist=1400,next=1400;
    for(unsigned i=0;i<DON_GESTURE_SLOTS;i++){
        if((s->training&&s->slot==i)||!don_gesture_bound(bank,i))continue;
        unsigned e=don_gl_to_slot(shape,bank,i);
        if(e<dist){next=dist;dist=e;match=i;}else if(e<next)next=e;
    }
    if(s->training){
        if(match<DON_GESTURE_SLOTS&&dist<=515){
            s->has_first=false;
            if(slot)*slot=match;
            return DON_GESTURE_DUPLICATE;
        }
        if(!s->has_first){
            s->first=*shape;s->has_first=true;
            return DON_GESTURE_REPEAT;
        }
        if(don_gl_error(shape,&s->first)>460)return DON_GESTURE_RETRY;
        /* Commit only after two sufficiently similar, non-colliding takes. */
        bank->sample[s->slot][0]=s->first;
        bank->sample[s->slot][1]=*shape;
        s->active=s->has_first=false;
        if(slot)*slot=s->slot;
        return DON_GESTURE_SAVED;
    }
    if(match<DON_GESTURE_SLOTS&&dist<=480&&next>=dist+140){
        s->cooldown=ts+850;
        if(slot)*slot=match;
        return DON_GESTURE_FIRED;
    }
    return DON_GESTURE_NONE;
}

static inline don_gesture_event_t don_gesture_feed(don_gesture_session_t *s,don_gesture_bank_t *bank,
                                                   const don_imu_sample_t *imu,uint64_t now,
                                                   unsigned *slot)
{
    if(!s||!s->active||!imu||!bank||bank->format!=DON_GESTURE_FORMAT)return DON_GESTURE_NONE;
    /* Gaps from a stalled bus/debugger must not count as time kept still. */
    if(s->seen&&now<=s->last)return DON_GESTURE_NONE;
    if(s->seen&&now-s->last<12)return DON_GESTURE_NONE;
    bool lost=s->seen&&now-s->last>100;
    bool interrupted=lost&&s->phase==DON_GL_RECORD;
    if(lost)don_gl_seek_quiet(s);
    const int16_t sample[DON_GESTURE_AXES]={imu->ax,imu->ay,imu->az,imu->gx,imu->gy,imu->gz};
    uint64_t a2=don_gl_energy3(sample),g2=don_gl_energy3(sample+3);
    const bool steady=g2<60u*60u&&a2>=820u*820u&&a2<=1180u*1180u&&
        (!s->seen||lost||don_gl_delta3(sample,s->previous)<150u*150u);
    memcpy(s->previous,sample,3*sizeof(int16_t));
    s->seen=true;
    s->last=now;
    if(interrupted&&s->training)return DON_GESTURE_RETRY;
    if(now<s->cooldown)return DON_GESTURE_NONE;
    if(s->phase==DON_GL_QUIET){
        if(!steady){s->quiet=false;return DON_GESTURE_NONE;}
        if(!s->quiet){s->quiet=true;s->quiet_at=now;}
        if(now-s->quiet_at<175)return DON_GESTURE_NONE;
        memcpy(s->baseline,sample,3*sizeof(int16_t));
        s->phase=DON_GL_WAIT;
        if(!s->ready_announced){s->ready_announced=true;return DON_GESTURE_READY;}
        return DON_GESTURE_NONE;
    }
    if(s->phase==DON_GL_WAIT){
        bool onset=g2>=105u*105u ||
            (don_gl_delta3(sample,s->baseline)>=245u*245u &&
               (!steady||a2<870u*870u||a2>1130u*1130u));
        if(!onset){
            if(steady){
                for(unsigned j=0;j<3;j++)s->baseline[j]+=(int16_t)(((int)sample[j]-s->baseline[j])/5);
            }
            return DON_GESTURE_NONE;
        }
        s->onset=s->active_at=now;
        s->phase=DON_GL_RECORD;
    }
    if(now-s->onset>1425||s->count==DON_GESTURE_RAW){
        don_gl_seek_quiet(s);
        return s->training?DON_GESTURE_RETRY:DON_GESTURE_NONE;
    }
    if(!steady||!s->count){
        s->active_at=now;
        s->last_active=s->count+1;
        s->active_count++;
    }else if(now-s->active_at>=150){
        don_gesture_shape_t shape={0};
        bool valid=don_gl_shape(s,&shape);
        don_gl_seek_quiet(s);
        if(!valid)return s->training?DON_GESTURE_RETRY:DON_GESTURE_NONE;
        return don_gl_result(s,bank,&shape,now,slot);
    }
    don_gl_raw_t *raw=&s->raw[s->count++];
    raw->t=(uint16_t)(now-s->onset);
    for(unsigned j=0;j<DON_GESTURE_AXES;j++){
        int32_t v=j<3?(int32_t)sample[j]-s->baseline[j]:sample[j];
        if(v>INT16_MAX)v=INT16_MAX;
        if(v<INT16_MIN)v=INT16_MIN;
        raw->value[j]=(int16_t)v;
    }
    return DON_GESTURE_NONE;
}
