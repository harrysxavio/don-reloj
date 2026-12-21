"""Test the Windows producer and ESP's actual frame parser, no BLE hardware."""
import asyncio
import importlib.util
import struct
import subprocess
import tempfile
from pathlib import Path

root=Path(__file__).resolve().parents[1]
sp=importlib.util.spec_from_file_location("don_pc",root/"Mi-PC/Don-PC.py")
m=importlib.util.module_from_spec(sp);sp.loader.exec_module(m)
assert m.command(struct.pack("<BBHBB",0xd7,1,42,20,5))==(42,20)
for bad in (b"",bytes(6),struct.pack("<BBHBB",0xd7,1,42,17,5),struct.pack("<BBHBB",0xd7,1,42,20,1)):
    try:m.command(bad)
    except ValueError:pass
    else:raise AssertionError(bad)
assert m.safe_name("PBIDesktop.exe")=="Power BI"
assert m.safe_name("System Idle Process")==""
assert m.safe_name("Caf\u00e9")=="Caf?"
snapshot=(72,11468,16384,[("Python",42.5),("Excel",18)],[("Edge",3100)])
class Collector:
    def __init__(self):self.samples=0
    def snapshot(self):self.samples+=1;return snapshot
class Client:
    is_connected=True
    def __init__(self):self.sent=[]
    async def write_gatt_char(self,character,frame,response):
        assert character==m.REPLY and response and len(frame)==20
        self.sent.append((t,frame))
async def run():
    global t
    t=0
    cancel=asyncio.Event()
    async def sleep(seconds):
        global t
        t+=seconds
    c,h=Client(),Collector()
    await m.stream(c,h,42,20,cancel,sleep=sleep,now=lambda:t)
    assert h.samples==5
    assert [time for time,frame in c.sent if frame[5]==0]==[5,10,15,20]
    assert len(c.sent)==28
    assert t==20
    t=0
    async def quit(seconds):
        await sleep(seconds)
        cancel.set()
    h=Collector();empty=Client()
    await m.stream(empty,h,42,20,cancel,sleep=quit,now=lambda:t)
    assert not empty.sent and h.samples==1
    return b"".join(f for _,f in c.sent)
data=asyncio.run(run())
with tempfile.TemporaryDirectory() as tmp:
    tmp=Path(tmp)
    x=tmp/"check.c"
    x.write_text(r'''
#include "don_pc_proto.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    uint8_t x[20], valid[20];
    don_pc_assembler_t a={0};
    for(unsigned s=1;s<=4;s++){
        for(unsigned i=0;i<=6;i++){
            assert(fread(x,1,20,stdin)==20);
            memcpy(valid,x,20); x[2]^=1;
            assert(don_pc_assemble(&a,42,4,x,20)==-1);
            assert(don_pc_assemble(&a,42,4,valid,19)==-1);
            if(i==3){x[2]^=1;x[5]=4;assert(don_pc_assemble(&a,42,4,x,20)==-1);}
            int rc=don_pc_assemble(&a,42,4,valid,20);
            assert(rc==(i==6));
            if(i==6){
                assert(a.draft.sequence==s&&a.draft.cpu==72&&a.draft.used_mib==11468&&a.draft.total_mib==16384);
                assert(strcmp(a.draft.rows[0].name,"Python")==0&&a.draft.rows[0].value==425);
                assert(strcmp(a.draft.rows[3].name,"Edge")==0&&a.draft.rows[3].value==3100);
            }
        }
    }
    assert(don_pc_assemble(&a,42,4,valid,20)==-1);
    assert(!don_pc_seconds_ok(0)&&!don_pc_seconds_ok(61)&&don_pc_seconds_ok(60));
    puts("ESP parser: bad tokens, order, partial samples, and four completed samples PASS");
}
''')
    exe=tmp/"run"
    subprocess.run(["cc","-std=c11","-Wall","-Werror","-I",str(root/"firmware/main"),str(x),"-o",str(exe)],check=True)
    subprocess.run([exe],input=data,check=True)

# Stub the radio, but exercise the actual watchdog and local stop/claim functions.
with tempfile.TemporaryDirectory() as tmp:
    tmp=Path(tmp)
    path=tmp/"lifecycle.c"
    src=(root/"firmware/main/don_ble_mando.c").read_text()
    impl=src[src.index("don_pc_state_t don_pc_snapshot("):src.index("/* Report ID #1")]
    path.write_text(r'''
#include "don_ble_mando.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#define portENTER_CRITICAL(a) ((void)(a))
#define portEXIT_CRITICAL(a) ((void)(a))
#define BLE_ATT_ERR_INSUFFICIENT_AUTHEN 5
#define BLE_ATT_ERR_UNLIKELY 14
#define BLE_ATT_ERR_INSUFFICIENT_RES 17
#define BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN 13
#define BLE_GATT_ACCESS_OP_READ_CHR 1
#define BLE_GATT_ACCESS_OP_WRITE_CHR 2
typedef struct { uint8_t data[32]; unsigned n; } mbuf_t;
struct ble_gatt_access_ctxt { mbuf_t *om; unsigned op; };
#define OS_MBUF_PKTLEN(o) ((o)->n)
static int os_mbuf_append(mbuf_t *o,const void *p,size_t n){memcpy(o->data,p,n);o->n=n;return 0;}
static int os_mbuf_copydata(mbuf_t *o,unsigned off,unsigned n,void *p){memcpy(p,o->data+off,n);return 0;}
static void ble_npl_callout_reset(int *work,unsigned t){(void)work;assert(t==260);}
static unsigned ble_npl_time_ms_to_ticks32(unsigned t){return t;}
static atomic_bool pc_mode,wanted,fatal;
static int pc_lock,work,closes;
static don_pc_state_t pc_state;
static don_pc_sample_t pc_latest;
static don_pc_assembler_t pc_incoming;
static uint16_t pc_nonce,conn=5;
static unsigned pc_seconds;
static don_excel_status_t pc_excel;
static int32_t pc_excel_exit;
static int64_t pc_deadline,t;
static bool have_bond=true,secured=true,synced=true,disconnecting;
static uint32_t esp_random(void){return 41;}
static int64_t now_ms(void){return t;}
bool don_mando_open(void){wanted=true;return true;}
void don_mando_close(void){wanted=pc_mode=false;closes++;}
''' + impl + r'''
int main(void){
    mbuf_t m={0};
    struct ble_gatt_access_ctxt c={.om=&m,.op=BLE_GATT_ACCESS_OP_READ_CHR};
    assert(!don_pc_begin(3)&&!wanted);
    assert(don_pc_begin(20)&&wanted&&pc_mode);
    assert(pc_access(6,0,&c,NULL)==BLE_ATT_ERR_INSUFFICIENT_AUTHEN);
    secured=false;assert(pc_access(5,0,&c,NULL)==BLE_ATT_ERR_INSUFFICIENT_AUTHEN);
    secured=true;t=1000;assert(!pc_access(5,0,&c,NULL)&&m.n==6&&m.data[4]==20&&m.data[5]==5);
    assert(pc_access(5,0,&c,NULL)==BLE_ATT_ERR_UNLIKELY);
    assert(don_pc_snapshot(NULL)==DON_PC_STREAM);
    t=24499;pc_tick(t);assert(wanted);
    t=24500;pc_tick(t);assert(!wanted&&!pc_mode&&don_pc_snapshot(NULL)==DON_PC_LOST);
    assert(don_pc_begin(5));t+=15000;pc_tick(t);
    assert(!pc_mode&&don_pc_snapshot(NULL)==DON_PC_NO_PC);
    have_bond=false;assert(don_pc_begin(5));pc_tick(t);
    assert(!wanted&&don_pc_snapshot(NULL)==DON_PC_PAIR);
    have_bond=true;assert(don_pc_begin(5));don_pc_stop();
    assert(!wanted&&!pc_mode&&don_pc_snapshot(NULL)==DON_PC_STOP);
    assert(don_pc_begin(5));assert(!pc_access(5,0,&c,NULL));
    c.op=BLE_GATT_ACCESS_OP_WRITE_CHR;m.n=20;
    for(unsigned i=0;i<7;i++){
        assert(fread(m.data,1,20,stdin)==20);
        assert(!pc_access(5,0,&c,(void *)1));
    }
    assert(don_pc_snapshot(NULL)==DON_PC_DONE&&pc_mode);
    pc_tick(t+260);assert(!pc_mode&&!wanted&&don_pc_snapshot(NULL)==DON_PC_DONE&&closes==5);
    assert(don_pc_excel_begin(false));c.op=BLE_GATT_ACCESS_OP_READ_CHR;assert(!pc_access(5,0,&c,NULL));
    assert(m.n==6&&m.data[4]==0&&m.data[5]==0);
    c.op=BLE_GATT_ACCESS_OP_WRITE_CHR;m.n=20;
    assert(fread(m.data,1,20,stdin)==20);
    m.data[2]^=1;assert(pc_access(5,0,&c,(void *)1)==BLE_ATT_ERR_UNLIKELY);m.data[2]^=1;
    assert(!pc_access(5,0,&c,(void *)1));
    assert(don_pc_excel_result(NULL)==DON_EXCEL_CONFIGURED);
    pc_tick(t+260);
    assert(don_pc_excel_begin(true));c.op=BLE_GATT_ACCESS_OP_READ_CHR;
    assert(!pc_access(5,0,&c,NULL)&&m.data[4]==1&&m.data[5]==0);
    assert(pc_access(5,0,&c,NULL)==BLE_ATT_ERR_UNLIKELY);
    assert(don_pc_snapshot(NULL)==DON_PC_STREAM);
    don_pc_stop();
    puts("Actual lifecycle: one claimed request, statistics, Excel status/run, pairing, timeout and stop PASS");
}
''')
    exe=tmp/"run"
    subprocess.run(["cc","-std=c11","-Wall","-Werror","-I",str(root/"firmware/main"),str(path),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],input=data[:20*7]+m.excel_frame(42,2),check=True)
