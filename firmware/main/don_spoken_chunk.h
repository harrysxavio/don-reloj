#pragma once
#include <stddef.h>
#include <string.h>

/* Return a byte count without slicing an UTF-8 code point. Prefer sentence or
   word boundaries for long speech; the caller consumes exactly these bytes. */
static inline size_t don_spoken_chunk(const char *s,size_t limit)
{
    size_t n=strlen(s);
    if(n<=limit)return n;
    n=limit;
    while(n&&((unsigned char)s[n]&0xc0)==0x80)n--;
    const size_t floor=(n-1)/2;
    for(size_t i=n;i>floor;--i)if(strchr(".!?\n",s[i-1]))return i;
    for(size_t i=n;i>floor;--i)if(strchr(" \t,;:",s[i-1]))return i;
    return n;
}
