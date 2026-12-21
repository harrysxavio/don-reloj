#include "don_mic_level.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

enum { N=512 };
static void stereo_tone(int16_t *s,int l,int r)
{
    for(int i=0;i<N;i++){
        int p=(i%4<2)?1:-1;
        s[2*i]=(int16_t)(p*l);s[2*i+1]=(int16_t)(p*r);
    }
}
static void pcm_set(uint8_t *p,int16_t v)
{
    p[0]=(uint8_t)v;p[1]=(uint8_t)((uint16_t)v>>8);
}
static void pcm_tone(uint8_t *p,int a,int dc,size_t n)
{
    for(size_t i=0;i<n;i++)pcm_set(p+2*i,(int16_t)(dc+((i%4<2)?a:-a)));
}

int main(void)
{
    int16_t stereo[2*N],out[N];
    don_mic_mix_t s={0};
    stereo_tone(stereo,900,880);
    don_mic_mono(&s,stereo,out,N);
    assert(s.weight==0&&out[0]==890&&out[2]==-890);
    stereo_tone(stereo,900,20);
    don_mic_mono(&s,stereo,out,N);
    assert(s.weight==-32&&out[500]==900);
    stereo_tone(stereo,890,-900);
    don_mic_mono(&s,stereo,out,N);
    assert(s.weight==-32&&out[500]==890&&out[502]==-890);
    stereo_tone(stereo,0,0);
    don_mic_mono(&s,stereo,out,N);
    assert(s.weight==-32&&out[0]==0);
    stereo_tone(stereo,900,880);
    for(int i=0;i<3;i++)don_mic_mono(&s,stereo,out,N);
    assert(s.weight==0&&out[500]==890);
    s=(don_mic_mix_t){0};
    stereo_tone(stereo,0,16000);
    stereo[1]=INT16_MIN;
    don_mic_mono(&s,stereo,out,N);
    assert(s.weight==32&&out[0]==-32768);

    s=(don_mic_mix_t){0};
    stereo_tone(stereo,900,0);
    for(int i=0;i<N;i++)stereo[2*i+1]=1200;
    don_mic_mono(&s,stereo,out,N);
    assert(s.weight==-32&&out[0]==900&&out[2]==-900);

    uint8_t pcm[4*N*2],reference[sizeof pcm];
    const size_t frames=4*N;
    pcm_tone(pcm,0,800,frames);
    memcpy(reference,pcm,sizeof pcm);
    assert(don_mic_normalize(pcm,frames)==256&&!memcmp(pcm,reference,sizeof pcm));
    pcm_tone(pcm,70,0,frames);
    pcm_set(pcm+1000,5000); /* isolated click must not cause normalization */
    memcpy(reference,pcm,sizeof pcm);
    assert(don_mic_normalize(pcm,frames)==256&&!memcmp(pcm,reference,sizeof pcm));
    pcm_tone(pcm,460,0,frames);
    assert(don_mic_normalize(pcm,frames)==512&&don_mic_pcm_sample(pcm)==920);
    assert(don_mic_pcm_sample(pcm+4)==-920);
    pcm_tone(pcm,7987,0,frames);
    assert(don_mic_normalize(pcm,frames)>256);
    assert(don_mic_pcm_sample(pcm)<=12000&&don_mic_pcm_sample(pcm+4)>=-12000);
    pcm_tone(pcm,32767,0,frames);
    pcm_set(pcm+4,INT16_MIN);
    memcpy(reference,pcm,sizeof pcm);
    assert(don_mic_normalize(pcm,frames)==256&&!memcmp(pcm,reference,sizeof pcm));
    puts("Don mic: quiet, balanced, near-blank, phase cancellation, clipping and gain checked");
    return 0;
}
