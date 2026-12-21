#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static inline bool don_qr_link_ok(const char *url)
{
    const char *p=!strncmp(url,"https://",8)?url+8:!strncmp(url,"http://",7)?url+7:NULL;
    if(!p||!*p||*p=='/'||*p=='?'||*p=='#'||strlen(url)>160)return false;
    for(const unsigned char *x=(const unsigned char *)p;*x;++x)if(*x<=32||*x==127)return false;
    return true;
}

static inline bool don_qr_vcard(char *out,size_t cap,const char *name,const char *phone)
{
    if(!name[0]||!phone[0])return false;
    char clean[80], number[29];size_t n=0,k=0,digits=0;
    for(const char *p=name;*p;p++){
        if((unsigned char)*p<32||n+2>=sizeof(clean))return false;
        if(*p=='\\'||*p==';'||*p==',')clean[n++]='\\';
        clean[n++]=*p;
    }
    clean[n]=0;
    for(const char *p=phone;*p;p++){
        if(*p>='0'&&*p<='9')digits++;
        else if(*p!='+'||k){if(strchr(" -().",*p))continue;return false;}
        if(k+1>=sizeof(number))return false;
        number[k++]=*p;
    }
    if(digits<5)return false;
    number[k]=0;
    const int z=snprintf(out,cap,"BEGIN:VCARD\r\nVERSION:3.0\r\nN:;%s;;;\r\nFN:%s\r\nTEL:%s\r\nEND:VCARD\r\n",clean,clean,number);
    return z>0&&(size_t)z<cap;
}
