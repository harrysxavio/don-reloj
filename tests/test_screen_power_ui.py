"""Exercise Don's actual panel-off/wake state changes with mocked LVGL & display."""
from pathlib import Path
import re, subprocess, tempfile
fw=Path(__file__).resolve().parents[1]/"firmware/main"
s=(fw/"main.c").read_text()
def fn(name):
    m=re.search(r"(?m)^static (?:bool|void) "+name+r"\([^\n]*\)\n\{",s)
    assert m,name
    return s[m.start():s.index("\n}",m.end())+2]
src=r"""
#include <assert.h>
#include <stdbool.h>
#include <stdatomic.h>
#include "don_screen_idle.h"
typedef unsigned lv_timer_t;
static unsigned vt=25,ready,imu_sleep,mic_freed;
static lv_timer_t *frame_timer=&vt;
static bool panel=true,display_error,display_alert_pending,touch_down,slide_settling,avatar_pending,toggle,busy,media_running,armed;
static bool touch_driver_read=true,pc_active;
static atomic_bool voice_cancel;
static don_screen_idle_t screen_idle;
static unsigned idle_seconds=15;
enum {HOME, MIC_TEST, MANDO, QR_SHOW, CAPTURE, MIC_CHECK, MIC_LISTEN_JOB, DON_MANDO_CONNECTING, DON_MANDO_ADVERTISING, CLOCK_ONLY};
static unsigned page=HOME,active_job;
static void lv_timer_set_period(lv_timer_t *t,unsigned n){*t=n;}
static void lv_timer_ready(lv_timer_t *t){assert(t==frame_timer);ready++;}
static void tools_screen_power(bool off){assert(off==screen_idle.panel_off);}
static void motion_tick(void){assert(screen_idle.panel_off);imu_sleep++;}
static bool don_display_set_awake(bool on){if(display_error)return false;panel=on;return true;}
static bool don_take_power_toggle(void){bool due=toggle;toggle=false;return due;}
static bool media_needs_imu(void){return armed;}
static bool don_usb_voice_active(void){return false;}
static unsigned don_mando_state(void){return 0;}
static bool pc_view_active(void){return pc_active;}
static void mic_discard(void){mic_freed++;}
static void note(const char *m){(void)m;}
static void draw(void){}
"""
src+="\n".join(fn(name) for name in ("wake_display","sleep_display","screen_idle_tick"))
src+=r"""
int main(void){
    screen_idle_tick(14999);assert(panel&&vt==25);
    screen_idle_tick(15000);assert(!panel&&screen_idle.panel_off&&vt==175&&imu_sleep==1);
    bool wake=false;
    assert(don_idle_filter_touch(&screen_idle,true,17000,&wake)&&wake);
    assert(wake_display(17000)&&panel&&vt==25&&ready==1);
    assert(don_idle_filter_touch(&screen_idle,false,17080,&wake)&&!wake);
    busy=true;active_job=CAPTURE;
    screen_idle_tick(35000);assert(panel&&vt==25);
    busy=false;toggle=true;screen_idle_tick(35050);assert(!panel&&vt==175);
    display_alert_pending=true;screen_idle_tick(35175);
    assert(panel&&vt==25&&!display_alert_pending);
    display_error=true;toggle=true;screen_idle_tick(35200);assert(panel&&vt==25);
    page=MIC_TEST;busy=true;active_job=MIC_CHECK;
    display_error=false;toggle=true;screen_idle_tick(35500);
    assert(!panel&&atomic_load(&voice_cancel)&&mic_freed==0&&vt==175);
    page=CLOCK_ONLY;busy=false;display_alert_pending=true;
    screen_idle_tick(36000);assert(!panel&&display_alert_pending&&vt==175);
    toggle=true;screen_idle_tick(36125);assert(panel&&vt==25);
    idle_seconds=60;
    screen_idle_tick(51000);assert(panel);
    screen_idle_tick(51125);assert(!panel&&vt==175);
    toggle=true;screen_idle_tick(51200);assert(panel);
    pc_active=true;screen_idle_tick(112000);assert(panel&&vt==25);
}
"""
with tempfile.TemporaryDirectory() as td:
    p=Path(td);(p/"test.c").write_text(src)
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror","-I",str(fw),str(p/"test.c"),"-o",str(p/"test")],check=True)
    subprocess.run([str(p/"test")],check=True)
print("Actual screen calls: 25/175 ms, touch wake, alert wake, recording hold, failure and PWR PASS")
