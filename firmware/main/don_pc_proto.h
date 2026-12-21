#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
enum { DON_PC_FRAME=20, DON_PC_PERIOD=5, DON_PC_MAGIC=0xd7, DON_PC_VERSION=1 };
typedef struct { char name[11]; uint32_t value; } don_pc_row_t;
typedef struct {
    uint32_t used_mib,total_mib;
    uint8_t cpu,sequence;
    don_pc_row_t rows[6];
} don_pc_sample_t;
typedef struct { don_pc_sample_t draft; uint8_t next,last; } don_pc_assembler_t;
/* Zero and one in the duration byte are reserved for named actions; the
 * preceding measurement packet format is unchanged. No paths over BLE. */
enum { DON_PC_EXCEL_READ=0, DON_PC_EXCEL_RUN=1, DON_PC_EXCEL_SLOT=0x40 };
typedef enum { DON_EXCEL_UNKNOWN, DON_EXCEL_NEEDS_SETUP, DON_EXCEL_CONFIGURED, DON_EXCEL_RUNNING,
               DON_EXCEL_DONE, DON_EXCEL_FAILED, DON_EXCEL_LAUNCH_ERROR } don_excel_status_t;
typedef enum { DON_PC_IDLE,DON_PC_WAIT,DON_PC_STREAM,DON_PC_DONE,DON_PC_NO_PC,
               DON_PC_LOST,DON_PC_PAIR,DON_PC_STOP } don_pc_state_t;
static inline bool don_pc_seconds_ok(unsigned s){return s>=5&&s<=60&&s%5==0;}
static inline uint16_t don_pc_u16(const uint8_t *p){return (uint16_t)(p[0]|p[1]<<8);}
static inline uint32_t don_pc_u32(const uint8_t *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
/* -1 reject, 0 buffered, 1 complete. Publish only fully received snapshots. */
static inline int don_pc_assemble(don_pc_assembler_t *a,uint16_t nonce,unsigned max,
                                  const uint8_t *frame,unsigned n)
{
    if(n!=DON_PC_FRAME||frame[0]!=DON_PC_MAGIC||frame[1]!=DON_PC_VERSION||
       don_pc_u16(frame+2)!=nonce||frame[4]<1||frame[4]>max||frame[5]>6)return -1;
    const unsigned seq=frame[4],slot=frame[5];
    if(!slot){
        if(seq!=a->last+1u||a->next||frame[6]>100)return -1;
        uint32_t used=don_pc_u32(frame+7),total=don_pc_u32(frame+11);
        if(!total||used>total)return -1;
        a->draft=(don_pc_sample_t){.used_mib=used,.total_mib=total,.cpu=frame[6],.sequence=seq};
        a->next=1;return 0;
    }
    if(slot!=a->next||seq!=a->draft.sequence)return -1;
    const uint32_t value=don_pc_u32(frame+6);
    if(slot<=3&&value>1000u)return -1;
    don_pc_row_t *r=&a->draft.rows[slot-1];
    for(unsigned i=0;i<10;i++){
        const uint8_t ch=frame[10+i];
        if(ch<32||ch>126)return -1;
        r->name[i]=(char)ch;
    }
    for(int i=9;i>=0&&r->name[i]==' ';i--)r->name[i]=0;
    r->value=value;
    if(slot<6){a->next++;return 0;}
    a->last=seq;a->next=0;return 1;
}
