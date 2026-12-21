#pragma once
#include <stdint.h>
void don_wav_header(uint8_t out[44],uint32_t sample_rate,uint32_t frames);
int16_t don_mix(int16_t a,int16_t b);
