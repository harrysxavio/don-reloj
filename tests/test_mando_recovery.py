"""Run the firmware's actual state publication, close and advertising loop with fake NimBLE."""
from pathlib import Path
import os, subprocess, tempfile
fw=Path(__file__).resolve().parents[1]/"firmware/main"
s=(fw/"don_ble_mando.c").read_text()
src=r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>
#include "don_ble_mando.h"
#include "don_mando_retry.h"
struct ble_npl_event;
#define BLE_HS_CONN_HANDLE_NONE UINT16_MAX
#define BLE_HS_EALREADY 2
#define BLE_HS_ENOTCONN 7
#define BLE_HS_EBUSY 15
#define BLE_HS_ENOENT 5
#define BLE_ERR_REM_USER_CONN_TERM 19
#define PAIR_MS 60000
#define HOST_POLL_MS 45
#define KEY_HOLD_MS 45
#define MOUSE_HOLD_MS 28
#define KEY_LEFT 0x50
#define KEY_RIGHT 0x4f
#define ESP_LOGW(...) ((void)0)
static atomic_int public_state;
static atomic_bool wanted, fatal, pair_command, forget_command, stop_command, retry_command, public_bond;
static atomic_uint pending_key,public_code,mouse_motion,mouse_click;
static atomic_bool public_mouse, pc_mode;
static void pc_tick(int64_t now){(void)now;}
static bool synced=true, subscribed,secured,have_bond,suspended,disconnecting,key_held,mouse_subscribed;
static unsigned mouse_held;
static uint16_t conn=BLE_HS_CONN_HANDLE_NONE;
static int64_t close_pair_at,close_connection_at,release_at,mouse_release_at,t=1000;
static don_mando_retry_t adv_retry;
static bool ad;
static int bond,work,adv_rc,terminate_rc,starts,terminates;
static int64_t now_ms(void){return t;}
static bool pairing(void){return close_pair_at>t;}
static bool send_report(unsigned k){(void)k;return true;}
static int ble_gap_terminate(int c,int why){assert(c==conn&&why==BLE_ERR_REM_USER_CONN_TERM);terminates++;return terminate_rc;}
static bool ble_gap_adv_active(void){return ad;}
static int ble_gap_adv_stop(void){ad=false;return 0;}
static int ble_gap_unpair(int *b){assert(b==&bond);return 0;}
static int begin_adv(void){starts++;if(!adv_rc)ad=true;return adv_rc;}
static unsigned ble_npl_time_ms_to_ticks32(unsigned n){return n;}
static void ble_npl_callout_reset(int *w,unsigned n){assert(w==&work&&n==45);}
static void kick(void){}
static unsigned sent, buttons, delta;
static bool send_mouse(unsigned b,unsigned m){
    assert(!b||!m);
    sent++;
    buttons=b;
    if(m)delta=m;
    return true;
}
"""
src+=s[s.index("static void publish(void)"):s.index("static bool send_report")]
src+=s[s.index("static void hang_up(void)"):s.index("static int begin_adv")]
src+=s[s.index("static void mouse_tick("):s.index("static int gap_cb(struct ble_gap_event *ev, void *unused)")]
src+=s[s.index("bool don_mando_mouse_ready(void)"):s.rindex("\n#else\n")]
src+=s[s.index("void don_mando_close(void)"):s.index("bool don_mando_arrow(bool next)")]
src+=r"""
int main(void){
    wanted=true;pair_command=true;adv_rc=BLE_HS_EBUSY;
    tick(0);assert(!fatal&&starts==1&&!ad&&adv_retry.count==1);
    t+=100;tick(0);assert(starts==1);
    t+=300;adv_rc=0;tick(0);assert(starts==2&&ad&&adv_retry.count==0&&public_state==DON_MANDO_ADVERTISING);
    don_mando_close();tick(0);assert(!ad&&!wanted&&public_state==DON_MANDO_OFF);

    wanted=true;have_bond=true;public_bond=true;
    conn=3;disconnecting=false;
    don_mando_close();terminate_rc=BLE_HS_EBUSY;tick(0);
    assert(!wanted&&have_bond&&public_bond&&!disconnecting&&terminates>=1&&public_state==DON_MANDO_OFF);
    terminate_rc=0;tick(0);assert(disconnecting&&have_bond&&public_bond);

    conn=BLE_HS_CONN_HANDLE_NONE;disconnecting=false;wanted=true;adv_rc=BLE_HS_EBUSY;
    for(unsigned i=0;i<5;i++){t+=4000;tick(0);}
    assert(public_state==DON_MANDO_RETRY&&!fatal&&!ad&&have_bond);
    adv_rc=0;t+=4000;tick(0);assert(!ad);
    retry_command=true;tick(0);assert(ad&&have_bond&&public_state==DON_MANDO_ADVERTISING);

    conn=3;
    mouse_subscribed=true;secured=false;publish();
    assert(!don_mando_mouse_ready()&&!don_mando_mouse_move(15,2)&&sent==0);
    secured=true;publish();
    assert(don_mando_mouse_ready());
    assert(don_mando_mouse_move(100,-100));
    assert(don_mando_mouse_move(100,-100));
    assert(don_mando_mouse_scroll(1));
    assert(don_mando_mouse_click(true)&&!don_mando_mouse_click(false));
    mouse_tick(t);
    assert(sent==2&&buttons==2&&delta==0x01817f&&mouse_held==2);
    mouse_tick(t+27);assert(sent==2&&mouse_held==2);
    don_mando_mouse_clear();
    mouse_tick(t+28);assert(sent==3&&buttons==0&&mouse_held==0);
    assert(don_mando_mouse_move(-7,13));don_mando_mouse_clear();
    mouse_tick(t+100);assert(sent==3);
    suspended=true;publish();
    assert(!don_mando_mouse_click(false)&&!don_mando_mouse_ready());
    return 0;
}
"""
with tempfile.TemporaryDirectory() as td:
    td=Path(td)
    (td/"check.c").write_text(src)
    subprocess.run([os.getenv("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror","-I",str(fw),str(td/"check.c"),"-o",str(td/"check")],check=True)
    subprocess.run([str(td/"check")],check=True)
print("Actual Mando loop: transient advertising recovery, disconnect without forgetting, retry after persistent errors, mouse authentication, rails, clicks/release and clear PASS")
