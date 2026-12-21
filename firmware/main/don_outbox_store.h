#pragma once
#include <errno.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#define DON_Q_MAGIC 0x444F5132u
typedef struct {uint32_t magic,gen,len,crc;} don_q_head;
static inline uint32_t don_q_byte(uint32_t c,unsigned char b){
    c^=b;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));return c;
}
static inline uint32_t don_q_crc(uint32_t gen,uint32_t n,const void *p){
    uint32_t h=UINT32_MAX;
    for(unsigned j=0;j<4;j++){h=don_q_byte(h,(unsigned char)(gen>>(8*j)));h=don_q_byte(h,(unsigned char)(n>>(8*j)));}
    const unsigned char *b=p;for(uint32_t i=0;i<n;i++)h=don_q_byte(h,b[i]);
    return ~h;
}
static inline FILE *don_q_open(const char *dir,unsigned i,unsigned copy,const char *mode){
    char p[96];int n=snprintf(p,sizeof(p),"%s/DONQ%02u%c.BIN",dir,i,copy?'B':'A');
    return n>0&&(size_t)n<sizeof(p)?fopen(p,mode):NULL;
}
static inline int don_q_read(const char *dir,unsigned i,unsigned copy,void *buf,size_t cap,don_q_head *h){
    FILE *f=don_q_open(dir,i,copy,"rb");if(!f)return errno==ENOENT?0:-1;
    bool ok=fread(h,sizeof(*h),1,f)==1&&h->magic==DON_Q_MAGIC&&h->gen&&h->len<=cap&&
       fread(buf,1,h->len,f)==h->len&&fgetc(f)==EOF&&!ferror(f)&&h->crc==don_q_crc(h->gen,h->len,buf);
    return fclose(f)==0&&ok?1:-1;
}
static inline bool don_q_write(const char *dir,unsigned i,uint32_t gen,const void *p,size_t n){
    FILE *f=don_q_open(dir,i,gen&1,"wb");if(!f)return false;
    don_q_head h={DON_Q_MAGIC,gen,(uint32_t)n,don_q_crc(gen,(uint32_t)n,p)};
    bool ok=fwrite(&h,sizeof(h),1,f)==1&&(!n||fwrite(p,1,n,f)==n)&&fflush(f)==0&&fsync(fileno(f))==0;
    return fclose(f)==0&&ok;
}
