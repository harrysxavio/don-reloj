#ifndef DON_MIC_LEVEL_H
#define DON_MIC_LEVEL_H

#include <stddef.h>
#include <stdint.h>

/* The ADC delivers 512 interleaved stereo frames per block. A zero state
 * is the normal balanced mix; retain selection over short quiet gaps. */
typedef struct {
    int8_t weight;           /* -32: left only, 0: both, +32: right only */
    uint8_t recovering;
    uint8_t initialized;
} don_mic_mix_t;

static inline void don_mic_mono(don_mic_mix_t *s,const int16_t *stereo,
                               int16_t *mono,size_t frames)
{
    if(!frames)return;
    uint64_t left=0,right=0,mixed=0;
    int64_t ls=0,rs=0,ms=0;
    for(size_t i=0;i<frames;i++){
        int32_t l=stereo[2*i],r=stereo[2*i+1],m=(l+r)/2;
        left+=(int64_t)l*l;right+=(int64_t)r*r;mixed+=(int64_t)m*m;
        ls+=l;rs+=r;ms+=m;
    }
    /* Classify by AC energy; a stalled microphone can hold a DC offset. */
    left=frames*left-(uint64_t)(ls*ls);
    right=frames*right-(uint64_t)(rs*rs);
    mixed=frames*mixed-(uint64_t)(ms*ms);
    uint64_t strong=left>right?left:right,weak=left>right?right:left;
    int old=s->weight,target=old;
    if(strong>=frames*(uint64_t)frames*110*110){
        int candidate=0;
        if(weak*16<strong)candidate=left>=right?-32:32;    /* ≥12 dB imbalance */
        else if(mixed*5<strong){
            /* Opposite phase: keep the existing channel if it still has
             * adequate signal, rather than swapping on tiny fluctuations. */
            candidate=old<0&&left*2>=strong?-32:old>0&&right*2>=strong?32:left>=right?-32:32;
        }
        if(candidate){
            target=candidate;s->recovering=0;
        }else if(old&&++s->recovering>=3){
            target=0;s->recovering=0;
        }
    }
    /* Initial block needs no ramp. Later changes cross-fade over the first
     * 32 samples, so channel selection cannot create an audible step. */
    if(!s->initialized){old=target;s->initialized=1;}
    for(size_t i=0;i<frames;i++){
        int32_t l=stereo[2*i],r=stereo[2*i+1];
        int w=i<32?old+(target-old)*(int)(i+1)/32:target;
        mono[i]=(int16_t)((l*(32-w)+r*(32+w))/64);
    }
    s->weight=(int8_t)target;
}

static inline int32_t don_mic_pcm_sample(const uint8_t *p)
{
    unsigned v=(unsigned)p[0]|((unsigned)p[1]<<8);
    return v<32768?(int32_t)v:(int32_t)v-65536;
}

/* Improve usable soft recordings by up to 2x without touching loud takes,
 * DC/silence, isolated clicks or the very low noise floor. Apply one constant
 * gain to the completed little-endian PCM, never a live noise gate. */
static inline unsigned don_mic_normalize(uint8_t *pcm,size_t frames)
{
    unsigned peak=0, active=0;
    for(size_t i=0;i<frames;){
        size_t n=frames-i;
        if(n>512)n=512;
        int64_t sum=0,energy=0;
        int32_t hi=INT16_MIN,lo=INT16_MAX;
        for(size_t j=0;j<n;j++,i++){
            int32_t v=don_mic_pcm_sample(pcm+2*i);
            unsigned abs=(unsigned)(v<0?-v:v);
            if(abs>peak)peak=abs;
            sum+=v;energy+=(int64_t)v*v;
            if(v>hi)hi=v;
            if(v<lo)lo=v;
        }
        /* AC RMS >= 120 and enough range for 3 real 32 ms blocks. */
        if(n==512&&hi-lo>=384&&energy*512-sum*sum>=INT64_C(512)*512*120*120)
            ++active;
    }
    if(active<3||peak<384||peak>=12000)return 256;
    unsigned gain=12000u*256u/peak;
    if(gain>512)gain=512;
    if(gain<=256)return 256;
    for(size_t i=0;i<frames;i++){
        uint8_t *p=pcm+2*i;
        uint16_t v=(uint16_t)(don_mic_pcm_sample(p)*(int32_t)gain/256);
        p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);
    }
    return gain;
}

#endif
