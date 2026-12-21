#include "don_wav.h"
#include <string.h>
static void put(uint8_t *o,uint32_t x,int n) { for(int i=0;i<n;i++) o[i]=(uint8_t)(x>>(8*i)); }
void don_wav_header(uint8_t out[44],uint32_t sample_rate,uint32_t frames)
{
 memset(out,0,44); memcpy(out,"RIFF",4); memcpy(out+8,"WAVEfmt ",8); memcpy(out+36,"data",4);
 put(out+4,36+frames*2,4); put(out+16,16,4); put(out+20,1,2); put(out+22,1,2);
 put(out+24,sample_rate,4); put(out+28,sample_rate*2,4); put(out+32,2,2); put(out+34,16,2); put(out+40,frames*2,4);
}
int16_t don_mix(int16_t a,int16_t b) { return (int16_t)(((int32_t)a+b)/2); }
