#pragma once
#include <stddef.h>

/* The stock screen font lacks common Spanish glyphs. Convert the display copy only. */
static inline void don_screen_text(char *out,size_t cap,const char *source)
{
    if(!cap) return;
    size_t i=0;
    const unsigned char *p=(const unsigned char *)source;
    while(*p&&i+1<cap) {
        unsigned char a=*p++;
        if(a<0x80) { out[i++]=(char)a; continue; }
        char c='?';
        if(a==0xc3) switch(*p) {
            case 0xa1:c='a';break; case 0xa9:c='e';break; case 0xad:c='i';break;
            case 0xb3:c='o';break; case 0xba:case 0xbc:c='u';break; case 0xb1:c='n';break;
            case 0x81:c='A';break; case 0x89:c='E';break; case 0x8d:c='I';break;
            case 0x93:c='O';break; case 0x9a:case 0x9c:c='U';break; case 0x91:c='N';break;
        }
        if(a==0xc2&&*p==0xa1) c='!';
        if(a==0xcc&&(*p==0x81||*p==0x83||*p==0x88)) c=0;
        while((*p&0xc0)==0x80) p++;
        if(c) out[i++]=c;
    }
    out[i]=0;
}
