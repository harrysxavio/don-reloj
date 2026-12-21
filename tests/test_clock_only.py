"""Exercise the actual mode change with mocked Wi-Fi/GUI; GPIO policy tested too."""
from pathlib import Path
import re,subprocess,tempfile
fw=Path(__file__).resolve().parents[1]/"firmware/main"
s=(fw/"main.c").read_text()
m=re.search(r"(?m)^static void clock_only_toggle\(void\)\n\{",s);assert m
mode=s[m.start():s.index("\n}",m.end())+2]
src=r"""
#include <assert.h>
#include <stdbool.h>
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
#include "don_boot_key.h"
typedef int Page;
enum {HOME,CLOCK_ONLY,WIFI_SETUP,FIELD_EDIT,TASK_TEXT,MIC_TEST,QR_SHOW,OUTBOX};
static unsigned service_rate=125,*service_timer=&service_rate,avatar_taps, radio_calls,hints, wakes, mic_freed;
static bool busy,pending_audio,wifi_join_tracking,avatar_pending,radio_mode,radio_fail,scan,voice;
static atomic_bool wire_active,media_running,tts_running;
static Page page=HOME,clock_return=HOME;
static const char *status;
static bool dict_in_flight(void){return voice;}
static bool don_usb_voice_active(void){return false;}
static bool don_wifi_scan_active(void){return scan;}
static bool don_wifi_clock_mode(bool mode){radio_calls++;if(mode&&radio_fail)return false;radio_mode=mode;return !radio_fail;}
static void lv_timer_set_period(unsigned *t,unsigned n){*t=n;}
static void tool_leave(Page p){assert(p==CLOCK_ONLY);}
static void tool_open(Page p){page=p;}
static void motion_tick(void){assert(page==CLOCK_ONLY);}
static void mic_discard(void){mic_freed++;}
static void don_sync_hint(void){hints++;}
static void don_outbox_wake(void){wakes++;}
static uint32_t lv_tick_get(void){return 50;}
static bool wake_display(uint32_t now){assert(now==50);return true;}
static void apply_brightness(void){}
static void draw(void){}
static void note(const char *text){status=text;}
"""
src+=mode+r"""
int main(void){
    don_boot_key_t boot={0};
    assert(!don_boot_key_take(&boot,false,0));
    assert(don_boot_key_take(&boot,true,4294967290u));
    assert(!don_boot_key_take(&boot,true,175));
    assert(don_boot_key_take(&boot,true,350));
    page=FIELD_EDIT;clock_only_toggle();assert(page==FIELD_EDIT&&!radio_calls);
    page=OUTBOX;pending_audio=true;clock_only_toggle();assert(page==OUTBOX&&!radio_calls);
    pending_audio=false;scan=true;clock_only_toggle();assert(page==OUTBOX&&!radio_calls);
    scan=false;radio_fail=true;clock_only_toggle();assert(page==OUTBOX&&!radio_mode);
    radio_fail=false;clock_only_toggle();
    assert(page==CLOCK_ONLY&&radio_mode&&service_rate==250&&clock_return==OUTBOX);
    clock_only_toggle();
    assert(page==OUTBOX&&!radio_mode&&service_rate==125&&hints==1&&wakes==1);
    page=MIC_TEST;clock_only_toggle();assert(page==CLOCK_ONLY&&mic_freed==1);
    radio_fail=true;clock_only_toggle();
    assert(page==HOME&&!radio_mode&&service_rate==125&&hints==2&&wakes==2);
    assert(strstr(status,"sin conexion"));
    return 0;
}
"""
with tempfile.TemporaryDirectory() as d:
    p=Path(d);(p/"test.c").write_text(src)
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror","-I",str(fw),str(p/"test.c"),"-o",str(p/"test")],check=True)
    subprocess.run([str(p/"test")],check=True)
print("BOOT debounce/rollover, protected operations, resume without Wi-Fi and queue wakes PASS")
