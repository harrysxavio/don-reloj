/* cc -std=c11 -Wall -Wextra -Werror -Ifirmware/main tests/test_gesture_learn.c -o /tmp/don-gesture */
#include "don_gesture_learn.h"
#include <assert.h>
#include <stdio.h>

typedef struct {
    don_gesture_session_t state;
    don_gesture_bank_t bank;
    uint64_t now;
    unsigned heard, last_slot, faults, saved, ready, duplicates, repeat;
    don_gesture_event_t last_event;
} sim;
static const don_imu_sample_t rest={.az=1000};
static void send(sim *m,don_imu_sample_t x,unsigned ms)
{
    m->now+=ms;
    don_gesture_event_t event=don_gesture_feed(&m->state,&m->bank,&x,m->now,&m->last_slot);
    if(event!=DON_GESTURE_NONE)m->last_event=event;
    m->heard+=event==DON_GESTURE_FIRED;
    m->faults+=event==DON_GESTURE_RETRY;
    m->saved+=event==DON_GESTURE_SAVED;
    m->ready+=event==DON_GESTURE_READY;
    m->duplicates+=event==DON_GESTURE_DUPLICATE;
    m->repeat+=event==DON_GESTURE_REPEAT;
}
static void still(sim *m,unsigned count)
{
    for(unsigned i=0;i<count;i++){
        don_imu_sample_t x=rest;
        x.ax=(int16_t)(23-(int)(i%4)*11);
        x.gx=(int16_t)(14-(int)(i%6)*4);
        send(m,x,25);
    }
}
static void motion(sim *m,unsigned axis,int dir,unsigned count,int force)
{
    for(unsigned i=0;i<count;i++){
        int power=100+(int)(i<=(count-1)/2?i:count-1-i)*30;
        int g=dir*power*force/100+((int)(i%3)-1)*12;
        int a=dir*(power+70)*force/100+((int)(i%2)-1)*12;
        don_imu_sample_t x=rest;
        if(axis==0){x.ax=a;x.gy=g;}
        if(axis==1){x.ay=a;x.gz=g;}
        if(axis==2){x.az+=a;x.gx=g;}
        if(axis==3){x.ax=a*2;x.gy=g/12;}
        send(m,x,21+i%3*4);
    }
    still(m,9);
}
static void train(sim *m,unsigned slot,unsigned axis,int dir)
{
    unsigned old_saved=m->saved;
    don_gesture_train(&m->state,slot);
    still(m,10);
    assert(m->last_event==DON_GESTURE_READY);
    motion(m,axis,dir,13,114);
    assert(m->last_event==DON_GESTURE_REPEAT&&m->state.has_first);
    still(m,10);
    motion(m,axis,dir,16,138);
    assert(m->last_event==DON_GESTURE_SAVED&&m->last_slot==slot);
    assert(m->saved==old_saved+1&&don_gesture_bound(&m->bank,slot));
}
int main(void)
{
    sim s={0};
    don_gesture_bank_init(&s.bank);
    assert(don_gesture_bank_valid(&s.bank)&&sizeof(s.bank)<1600);
    train(&s,0,0,1);
    train(&s,1,0,-1);
    train(&s,2,1,1);
    train(&s,4,3,-1);
    assert(don_gesture_bank_valid(&s.bank));
    assert(!don_gesture_bound(&s.bank,DON_GESTURE_SLOTS));
    don_gesture_bank_t before=s.bank;

    /* Attempting to use the same wrist motion for a new sound fails. */
    don_gesture_train(&s.state,3);
    still(&s,12);
    motion(&s,0,1,16,140);
    assert(s.last_event==DON_GESTURE_DUPLICATE&&s.last_slot==0&&!s.state.has_first);
    assert(!memcmp(&before,&s.bank,sizeof(before)));

    /* A mismatched second take never overwrites the previous gesture. */
    don_gesture_train(&s.state,0);
    still(&s,12);
    motion(&s,2,1,18,130);
    assert(s.last_event==DON_GESTURE_REPEAT);
    still(&s,12);
    motion(&s,2,-1,18,135);
    assert(s.last_event==DON_GESTURE_RETRY&&s.state.has_first);
    assert(!memcmp(&before,&s.bank,sizeof(before)));

    /* Abort on a sensor gap rather than pretending the missing samples were still. */
    don_gesture_train(&s.state,5);
    still(&s,12);
    send(&s,(don_imu_sample_t){.gx=300,.az=700},25);
    send(&s,rest,200);
    assert(s.last_event==DON_GESTURE_RETRY&&!s.state.has_first);
    assert(!memcmp(&before,&s.bank,sizeof(before)));

    /* A tap and ordinary nearly-idle noise do not become gestures. */
    don_gesture_listen(&s.state);
    still(&s,55);
    send(&s,(don_imu_sample_t){.ax=700,.az=1000,.gy=210},25);
    still(&s,60);
    assert(!s.heard);
    motion(&s,2,1,12,135);
    assert(!s.heard);
    still(&s,14);
    motion(&s,0,1,12,133);
    assert(s.heard==1&&s.last_slot==0);
    motion(&s,0,1,12,133); /* no immediate re-trigger; cooldown */
    assert(s.heard==1);
    still(&s,48);
    motion(&s,0,-1,18,126);
    assert(s.heard==2&&s.last_slot==1);
    still(&s,48);
    motion(&s,1,1,15,127);
    assert(s.heard==3&&s.last_slot==2);
    still(&s,48);
    motion(&s,3,-1,18,127);
    assert(s.heard==4&&s.last_slot==4);
    assert(!memcmp(&before,&s.bank,sizeof(before)));

    /* Same diagonal wrist motion with noticeable off-axis variation.
       Preserve direction; do not confuse two gestures at equal distance. */
    don_gesture_bank_t drift;
    don_gesture_bank_init(&drift);
    don_gesture_shape_t original={.duration=30},diagonal={.duration=43};
    for(unsigned i=0;i<DON_GESTURE_POINTS;i++){
        original.value[i][0]=90;
        original.value[i][4]=80;
        diagonal.value[i][0]=58;
        diagonal.value[i][4]=58;
        diagonal.value[i][1]=62;
        diagonal.value[i][5]=65;
    }
    drift.sample[0][0]=drift.sample[0][1]=original;
    assert(don_gl_error(&original,&diagonal)>400&&don_gl_error(&original,&diagonal)<=480);
    unsigned slot=99;
    don_gesture_session_t gesture;
    don_gesture_listen(&gesture);
    assert(don_gl_result(&gesture,&drift,&diagonal,5000,&slot)==DON_GESTURE_FIRED&&slot==0);
    drift.sample[1][0]=drift.sample[1][1]=original;
    drift.sample[1][0].value[0][0]=drift.sample[1][1].value[0][0]=65;
    assert(don_gl_result(&gesture,&drift,&diagonal,6500,&slot)==DON_GESTURE_NONE);
    don_gesture_forget(&drift,1);
    for(unsigned i=0;i<DON_GESTURE_POINTS;i++){
        for(unsigned j=0;j<DON_GESTURE_AXES;j++)diagonal.value[i][j]=-diagonal.value[i][j];
    }
    assert(don_gl_result(&gesture,&drift,&diagonal,8000,&slot)==DON_GESTURE_NONE);

    don_gesture_forget(&s.bank,4);
    assert(!don_gesture_bound(&s.bank,4)&&don_gesture_bank_valid(&s.bank));
    s.bank.sample[0][1].value[3][5]=127;
    assert(!don_gesture_bank_valid(&s.bank));
    don_gesture_bank_init(&s.bank);
    s.bank.sample[1][0].duration=255;
    assert(!don_gesture_bank_valid(&s.bank));
    don_gesture_bank_init(&s.bank);
    s.bank.format=0;
    assert(!don_gesture_bank_valid(&s.bank));
    puts("Gesture templates: 4 motions, timing variation, duplicate/failed training, sensor gaps, cooldown and NVS validation OK");
}
