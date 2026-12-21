#define _POSIX_C_SOURCE 200809L
#include "don_outbox_store.h"
#include "don_outbox_policy.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

int main(void){
    char dir[]="/tmp/don-outbox.XXXXXX";assert(mkdtemp(dir));
    char data[100],read[100];don_q_head h;
    for(unsigned i=0;i<58;i++){
        memset(data,(int)i,sizeof(data));
        assert(don_q_write(dir,i,1,data,sizeof(data)));
    }
    /* Simulate restart: reopen records, without relying on a RAM queue. */
    for(unsigned i=0;i<58;i++){
        assert(don_q_read(dir,i,1,read,sizeof(read),&h)==1&&h.gen==1&&h.len==sizeof(read));
        for(unsigned j=0;j<sizeof(read);j++)assert((unsigned char)read[j]==i);
    }
    /* Interrupted update overwrote the alternate generation, never the accepted one. */
    FILE *f=don_q_open(dir,0,0,"wb");assert(f);assert(fwrite("Torn",4,1,f)==1);assert(!fclose(f));
    assert(don_q_read(dir,0,0,read,sizeof(read),&h)==-1);
    assert(don_q_read(dir,0,1,read,sizeof(read),&h)==1&&h.gen==1);
    assert(don_q_write(dir,0,2,NULL,0));
    assert(don_q_read(dir,0,0,read,sizeof(read),&h)==1&&h.gen==2&&!h.len);
    assert(don_q_read(dir,0,1,read,sizeof(read),&h)==1&&h.gen==1);
    don_outbox_plan_t plan[DON_OUTBOX_MAX]={{4,"A",false},{2,"B",true},{5,"A",true}};
    assert(don_outbox_next(plan)==1);
    plan[1].seq=0;assert(don_outbox_next(plan)==-1);
    plan[0].eligible=true;assert(don_outbox_next(plan)==0);
    plan[0].seq=0;assert(don_outbox_next(plan)==2);
    for(unsigned i=0;i<58;i++){char path[96];for(unsigned j=0;j<2;j++){
        snprintf(path,sizeof(path),"%s/DONQ%02u%c.BIN",dir,i,j?'B':'A');unlink(path);
    }}
    assert(!rmdir(dir));puts("58 slots, restart, torn write, tombstone and ordered retry verified.");
}
