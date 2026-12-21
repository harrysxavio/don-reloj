"""Build a portable touch harness around the real Don 3.5 LVGL view and action code.

Usage: test_tools_lvgl.py LVGL_SOURCE LV_CONF_INCLUDE PATH_TO_LIBLVGL OUTPUT_DIRECTORY
Requires a host LVGL build with LV_USE_QRCODE and Montserrat 16/18/20/22/24/32/48.
"""
import pathlib, re, subprocess, sys
root=pathlib.Path(__file__).resolve().parent.parent
fw=root/"firmware/main"
main=(fw/"main.c").read_text()
lvgl,conf,lib,out=map(lambda x:pathlib.Path(x).resolve(),sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
def get_func(name):
    match=re.search(r"(?m)^static [^\n]+\b"+name+r"\([^;\n]*\)\n\{",main)
    if not match: raise ValueError(name)
    start=match.start()
    end=main.find("\n}",match.end())+2
    return main[start:end]
assert not re.search(r'ui_button\([^\n]*"  Apps"',main), "Home must not render a second toolbar access"
assert "if(avatar_taps>=2){page=DON_MENU" in main
enums="\n".join(re.findall(r"typedef enum \{[^}]+\} (?:Page|Action|JobKind|UiRole);",main))
(out/"esp_err.h").write_text("typedef int esp_err_t;\n")
pre=r'''
#include <assert.h>
#include <stdatomic.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "lvgl.h"
#include "don_theme.h"
#include "don_timers.h"
#include "don_wifi_scan.h"
#include "don_ble_mando.h"
#include "don_imu.h"
#include "don_io.h"
#include "don_books_sd.h"
#include "don_voice_usb.h"
#include "don_home_face.h"
'''
stub=r'''
typedef struct {JobKind kind;unsigned volume;const uint8_t *wav;size_t len; unsigned media_effect,media_scene,effect_volume,media_speed;bool story_effect;unsigned book_id,book_chapter,book_variant;} Job;
typedef struct {lv_obj_t *page_text;} don_bigkeys_t;
static don_bigkeys_t *edit_keys;
static unsigned sound_volume=40;
static unsigned mic_peak;
static uint8_t mock_clip[46],*mic_wav;
static size_t mic_len;
static JobKind active_job;
static atomic_bool voice_cancel;
static unsigned mic_jobs;
static lv_obj_t *voice_label,*voice_meter,*voice_detail;
static void waveform_draw(lv_event_t *e){(void)e;}
static void voice_update(void){
    lv_label_set_text(voice_label,atomic_load(&voice_cancel)?"Cancelando...":"Grabando 1.8 / 4 s");
    lv_label_set_text(voice_detail,"Onda del microfono en vivo");
}
static const uint32_t ink=DON_TEXT,soft=DON_MUTED,panel=DON_SURFACE;
static Page page,field_return,tools_return=DON_MENU,extra_return=DON_MENU,mic_return=SETTINGS,sound_return=SETTINGS,wifi_return=SETTINGS,mando_return=TOOLS;
static bool nvs_ready,busy,sound_enabled=true,display_alert_pending;
static bool focus_demo_armed,wifi_edit_secret,wifi_open,wifi_join_tracking;
static bool touch_down,slide_settling;
static struct {bool panel_off;} screen_idle;
static struct {bool sd;} outbox={.sd=true};
static struct {const char *name,*description;} editing_task={"Revisar controles","Una descripcion de muestra."};
static char wifi_ssid[33],wifi_pass[64],qr_label[65],qr_number[29],qr_link[161],status[112];
static char tts_message[5601];
static atomic_bool tts_running,tts_cancel;
static atomic_int tts_outcome,media_report;
static atomic_bool media_running,media_cancel;
static unsigned fx_requests, last_fx, last_scene, last_speed, last_volume;
static bool last_story_effect;
static don_usb_status_t simulated_usb;
static bool simulated_books;
static unsigned simulated_count;
bool don_usb_voice_start(void){simulated_books=false;simulated_usb=DON_USB_WAITING;return true;}
bool don_usb_books_start(void){simulated_books=true;simulated_count=0;simulated_usb=DON_USB_WAITING;return true;}
bool don_usb_books_selected(void){return simulated_books;}
unsigned don_usb_books_total(void){return 47;}
void don_usb_voice_cancel(void){simulated_usb=DON_USB_STOPPED;}
bool don_usb_voice_active(void){return simulated_usb==DON_USB_WAITING||simulated_usb==DON_USB_COPYING;}
don_usb_status_t don_usb_voice_status(void){return simulated_usb;}
unsigned don_usb_voice_count(void){return simulated_count;}

static const char *tts_demo="Hola. Hay un aviso.";
static bool timer_notice,timer_pending_tone,mando_confirm,qr_contact;
static don_imu_gesture_t whip_gesture;
static don_timer_t stopwatch,countdown;
static Action qr_field;
static unsigned wifi_page;
static uint64_t fake_time=1000000ULL,wifi_join_started;
static lv_obj_t *screen,*timer_label,*motion_label,*remote_label,*voice_status,*entry;
static bool dirty;
static don_wifi_scan_snapshot_t fake_networks;
static don_mando_state_t fake_mando;
static don_pc_state_t fake_pc;
static don_pc_sample_t fake_pc_sample;
static unsigned pc_starts,pc_stops,last_pc_seconds,excel_runs,excel_queries;
bool don_pc_excel_begin(bool run){if(run)excel_runs++;else excel_queries++;fake_pc=DON_PC_WAIT;return true;}
don_excel_status_t don_pc_excel_result(int32_t *result){if(result)*result=0;return excel_runs?DON_EXCEL_RUNNING:DON_EXCEL_CONFIGURED;}
bool don_pc_begin(unsigned seconds){assert(don_pc_seconds_ok(seconds));pc_starts++;last_pc_seconds=seconds;fake_pc=DON_PC_WAIT;memset(&fake_pc_sample,0,sizeof(fake_pc_sample));return true;}
void don_pc_stop(void){pc_stops++;fake_pc=DON_PC_STOP;}
don_pc_state_t don_pc_snapshot(don_pc_sample_t *out){if(out)*out=fake_pc_sample;return fake_pc;}
static unsigned key_count,notice_count,left_clicks,right_clicks,mouse_moves,mouse_clears;
static bool mouse_link;
typedef int nvs_handle_t;
#define NVS_READONLY 0
#define NVS_READWRITE 1
#define ESP_OK 0
#define pdPASS 1
static const int jobs=1;
static Job last_book_read,last_book_audio;
static int xQueueSend(int q,const Job *j,int timeout){(void)q;(void)timeout;if(j->kind==TONE_REVIEW)notice_count++;
    if(j->kind==BOOK_READ)last_book_read=*j;
    if(j->kind==BOOK_AUDIO)last_book_audio=*j;
    if(j->kind==MEDIA_PLAY){fx_requests++;last_fx=j->media_effect;last_scene=j->media_scene;last_speed=j->media_speed;last_volume=j->volume;last_story_effect=j->story_effect;}
    if(j->kind==MIC_LISTEN_JOB){assert(j->wav==mock_clip&&j->len==sizeof(mock_clip)&&j->volume);mic_jobs++;}
    return 1;}
static uint8_t nvs_gesture[2048];
static size_t nvs_gesture_size;
static int nvs_open(const char *ns,int rw,nvs_handle_t *o){(void)ns;(void)rw;*o=1;return 0;}
static int nvs_get_str(int h,const char*k,char*p,size_t*n){(void)h;(void)k;(void)p;(void)n;return 9;}
static int nvs_set_str(int h,const char*k,const char*p){(void)h;(void)k;(void)p;return 9;}
static int nvs_get_blob(int h,const char*k,void*p,size_t*n){
    (void)h;assert(!strcmp(k,"gestos_v1"));
    if(!nvs_gesture_size||*n<nvs_gesture_size)return 1;
    memcpy(p,nvs_gesture,nvs_gesture_size);*n=nvs_gesture_size;return 0;
}
static int nvs_set_blob(int h,const char*k,const void*p,size_t n){
    (void)h;assert(!strcmp(k,"gestos_v1")&&n<=sizeof(nvs_gesture));
    memcpy(nvs_gesture,p,n);nvs_gesture_size=n;return 0;
}
static uint8_t nvs_story_speed=255,nvs_pc_seconds=255;
static int nvs_get_u8(int h,const char *key,uint8_t *p){
    (void)h;if(!strcmp(key,"pc_seconds")){if(nvs_pc_seconds==255)return 1;*p=nvs_pc_seconds;return 0;}
    assert(!strcmp(key,"cuento_vel"));
    if(nvs_story_speed==255)return 1;
    *p=nvs_story_speed;
    return 0;
}
static int nvs_set_u8(int h,const char *key,uint8_t v){
    (void)h;if(!strcmp(key,"pc_seconds")){nvs_pc_seconds=v;return 0;}assert(!strcmp(key,"cuento_vel"));nvs_story_speed=v;return 0;
}
static int nvs_commit(int h){(void)h;return 0;}
static void nvs_close(int h){(void)h;}
static void apply_brightness(void){}
static void set_qr_brightness(void){}
static int64_t esp_timer_get_time(void){return (int64_t)fake_time;}
int don_battery_percent(void){return 82;}
static void draw(void);
static void start(JobKind kind){active_job=kind;busy=true;draw();}
static void draw(void){dirty=true;}
static void copy_text(char *dst,size_t cap,const char *src){snprintf(dst,cap,"%s",src);}
static void don_screen_text(char *dst,size_t cap,const char *src){copy_text(dst,cap,src);}
static void note(const char *m){copy_text(status,sizeof(status),m);}
static bool don_wifi_scan_active(void){return fake_networks.stage==DON_WIFI_SCAN_RUNNING;}
static bool don_wifi_scan_start(void){fake_networks.stage=DON_WIFI_SCAN_RUNNING;fake_networks.revision++;return true;}
static void don_wifi_scan_snapshot(don_wifi_scan_snapshot_t *o){*o=fake_networks;}
bool don_wifi_candidate_online(void){return false;}
bool don_wifi_finish_join(bool x){return x;}
static bool don_mando_open(void){fake_mando=DON_MANDO_OFF;return true;}
static bool don_mando_pair(void){fake_mando=DON_MANDO_WAIT_PAIR;return true;}
static void don_mando_close(void){fake_mando=DON_MANDO_OFF;}
static bool don_mando_has_peer(void){return fake_mando==DON_MANDO_READY;}
static bool don_mando_forget(void){fake_mando=DON_MANDO_OFF;return true;}
static bool don_mando_arrow(bool n){(void)n;if(fake_mando!=DON_MANDO_READY)return false;key_count++;return true;}
static don_mando_state_t don_mando_state(void){return fake_mando;}
static uint32_t don_mando_passkey(void){return 0;}
bool don_mando_mouse_ready(void){return mouse_link&&fake_mando==DON_MANDO_READY;}
bool don_mando_mouse_move(int dx,int dy){assert(don_mando_mouse_ready()&&(dx||dy));mouse_moves++;return true;}
bool don_mando_mouse_click(bool right){if(!don_mando_mouse_ready())return false;if(right)right_clicks++;else left_clicks++;return true;}
void don_mando_mouse_clear(void){mouse_clears++;}
static don_imu_result_t don_imu_read(don_imu_sample_t *o){*o=(don_imu_sample_t){.ax=85,.az=1000};return DON_IMU_OK;}
static void don_imu_sleep(void){}
static void event(lv_event_t *e);
'''
# Most external mocks are defined before their header; keep the prototypes' linkage.
stub=re.sub(r"static (bool|void|uint32_t|don_imu_result_t|don_mando_state_t) (don_(?:imu|mando|wifi_scan)\w+\()",r"\1 \2",stub)
tail=r'''
static void event(lv_event_t *e){
    note("");
    Action a=(Action)(uintptr_t)lv_event_get_user_data(e);
    if(page==MIC_TEST){
        if(busy&&a==CANCEL_RECORD){atomic_store(&voice_cancel,true);draw();}
        else if(!busy&&a==TEST_MIC){mic_wav=NULL;start(MIC_CHECK);}
        else if(!busy&&a==MIC_LISTEN){mic_listen();draw();}
        else if(!busy&&a==BACK){mic_wav=NULL;tool_open(mic_return);}
    }else if(page==DON_MENU&&a==HOME_SETTINGS)tool_open(SETTINGS);
    else if(page==HOME&&(a==HOME_MENU||a==HOME_SETTINGS||a==HOME_OUTBOX||a==GO_NEW))
        tool_open(a==HOME_MENU?DON_MENU:a==HOME_SETTINGS?SETTINGS:a==HOME_OUTBOX?OUTBOX:NAME);
    else if(a==BACK&&(page==SETTINGS||page==DON_MENU))tool_open(HOME);
    else (void)tools_event(a);
}
enum{W=410,H=502};
static uint16_t buf[W*H],pixels[W*H];
static lv_indev_data_t contact;
static lv_display_t *display;
static lv_indev_t *pointer;
static void flush(lv_display_t *d,const lv_area_t *a,uint8_t *map){
    uint16_t *src=(uint16_t *)map;
    for(int y=a->y1;y<=a->y2;y++)for(int x=a->x1;x<=a->x2;x++)pixels[y*W+x]=*src++;
    lv_display_flush_ready(d);
}
static void read_contact(lv_indev_t *dev,lv_indev_data_t *p){(void)dev;*p=contact;}
static bool home_alert;
static unsigned home_pending;
static void fake_avatar(lv_event_t *e){
    (void)e;
    static uint32_t last;static bool pending;
    if(pending&&lv_tick_elaps(last)<320){pending=false;tool_open(DON_MENU);}
    else{pending=true;last=lv_tick_get();}
}
static void render_page(void){
    timer_label=motion_label=remote_label=voice_status=entry=NULL;
    lv_obj_clean(screen);
    lv_obj_set_style_bg_color(screen,lv_color_hex(page==BOOK_LIBRARY||page==BOOK_PAGE?DON_BOOK_BG:DON_BG),0);
    text(screen,LV_SYMBOL_BATTERY_FULL " 82%",&lv_font_montserrat_16,ink,30,27,113);
    if(page!=HOME)text(screen,"18:42",&lv_font_montserrat_18,ink,168,26,74);
    if(page!=PC_VIEW&&page!=PC_EXCEL){
    lv_obj_t *mark=block(screen,342,24,33,29,DON_BG,0);
    lv_obj_set_user_data(mark,(void *)(uintptr_t)(DON_WIFI_OK+1));
    lv_obj_add_event_cb(mark,wifi_draw,LV_EVENT_DRAW_MAIN,NULL);
    }
    if(page!=HOME)block(screen,34,53,342,1,DON_EDGE,0);
    dirty=false;
    if(page==HOME){
        (void)don_home_face(screen,"18:42",fake_avatar);
        lv_obj_t *day=text(screen,"LUN  07 DIC",&lv_font_montserrat_16,DON_MUTED,35,96,240);
        lv_obj_set_style_text_align(day,LV_TEXT_ALIGN_LEFT,0);
        lv_obj_set_style_text_letter_space(day,2,0);
        shell_home(false,true,false,home_pending,NULL,home_alert?"Elige tus prioridades":NULL,FOCUS_ACK,countdown.running);
    } else if(page==SETTINGS){text(screen,"Ajustes",&lv_font_montserrat_32,ink,30,66,350);shell_settings(1,30,true);}
    else if(page==DON_MENU){text(screen,"Menu de Don",&lv_font_montserrat_32,ink,30,66,350);shell_don_menu();}
    else if(page==SOUND_SETTINGS){text(screen,"Sonido",&lv_font_montserrat_32,ink,30,66,350); /* EXACT_SOUND_VIEW */ }
    else if(page==MIC_TEST){text(screen,"Probar microfono",&lv_font_montserrat_32,ink,30,66,350); /* EXACT_MIC_VIEW */ }
    else assert(tools_render());
    lv_obj_update_layout(screen);
    lv_refr_now(display);
}
static void tap(int x,int y){
    contact=(lv_indev_data_t){.point={x,y},.state=LV_INDEV_STATE_PRESSED};
    lv_indev_read(pointer);lv_tick_inc(30);
    contact.state=LV_INDEV_STATE_RELEASED;lv_indev_read(pointer);
    if(dirty&&page!=NAME&&page!=OUTBOX&&page!=FIELD_EDIT&&page!=WIFI_SETUP)render_page();
}
static void bounds(lv_obj_t *parent){
    uint32_t n=lv_obj_get_child_count(parent);
    for(uint32_t i=0;i<n;i++){
        lv_obj_t *child=lv_obj_get_child(parent,i);
        lv_area_t b;lv_obj_get_coords(child,&b);
        assert(b.x1>=0&&b.y1>=0&&b.x2<W&&b.y2<H);
        if(lv_obj_check_type(child,&lv_button_class)){
            assert(b.x2-b.x1+1>=44&&b.y2-b.y1+1>=44);
            for(uint32_t j=i+1;j<n;j++){
                lv_obj_t *peer=lv_obj_get_child(parent,j);
                if(!lv_obj_check_type(peer,&lv_button_class))continue;
                lv_area_t c;lv_obj_get_coords(peer,&c);
                assert(b.x2<c.x1||c.x2<b.x1||b.y2<c.y1||c.y2<b.y1);
            }
        }
        bounds(child);
    }
}
static void capture(const char *folder,const char *file){
    char path[1024];snprintf(path,sizeof(path),"%s/%s.ppm",folder,file);
    bounds(screen);
    lv_refr_now(display);
    FILE *f=fopen(path,"wb");assert(f);
    fprintf(f,"P6\n%d %d\n255\n",W,H);
    for(unsigned i=0;i<W*H;i++){unsigned v=pixels[i];fputc((v>>11)*255/31,f);fputc(((v>>5)&63)*255/63,f);fputc((v&31)*255/31,f);}
    fclose(f);
}
int main(int argc,char **argv){
    assert(argc==2);
    lv_init();
    display=lv_display_create(W,H);
    lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display,buf,NULL,sizeof(buf),LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display,flush);
    screen=lv_screen_active();
    lv_obj_remove_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(screen,0,0);
    lv_obj_set_style_bg_color(screen,lv_color_hex(DON_BG),0);
    pointer=lv_indev_create();lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER);lv_indev_set_read_cb(pointer,read_contact);
    tools_restore();
    page=HOME;
    render_page();capture(argv[1],"00-inicio");tap(327,187);
    assert(page==HOME&&!tools_event(OPEN_TOOLS));
    tap(62,332);assert(page==DON_MENU);tap(121,444);assert(page==SETTINGS);capture(argv[1],"00-ajustes");tap(290,434);assert(page==HOME);
    tap(205,146);tap(205,146);assert(page==DON_MENU);capture(argv[1],"00-menu");
    tap(289,445);assert(page==HOME);
    home_pending=51;home_alert=true;render_page();capture(argv[1],"00-inicio-aviso");
    tap(120,396);assert(page==OUTBOX);
    home_pending=0;home_alert=false;page=HOME;render_page();tap(205,433);assert(page==NAME);
    page=SETTINGS;render_page();tap(289,157);
    assert(page==MANDO&&mando_return==SETTINGS);
    tap(205,460);assert(page==SETTINGS);
    page=DON_MENU;
    assert(tools_event(OPEN_TOOLS)&&page==TOOLS&&tools_return==DON_MENU);
    render_page();capture(argv[1],"01-herramientas");
    tap(205,210);assert(page==PC_VIEW&&!pc_starts&&!pc_view_active());capture(argv[1],"pc-en-espera");
    nvs_ready=true;
    tap(85,403);assert(pc_view_seconds==30&&nvs_pc_seconds==30);
    tap(245,404);assert(pc_view_active()&&pc_starts==1&&last_pc_seconds==30);
    tap(85,403);assert(last_pc_seconds==30&&pc_view_seconds==30);
    fake_pc=DON_PC_STREAM;
    fake_pc_sample=(don_pc_sample_t){.used_mib=11468,.total_mib=16384,.cpu=72,.sequence=1,
       .rows={{"Python",420},{"Excel",180},{"Edge",70},{"Edge",3072},{"Python",2134},{"Excel",1170}}};
    tools_tick();render_page();capture(argv[1],"pc-cpu-en-vivo");
    assert(pc_seq_painted==1&&pc_view_painted==DON_PC_STREAM&&pc_starts==1);
    tap(294,215);assert(pc_view_ram);capture(argv[1],"pc-ram-en-vivo");
    fake_pc_sample.sequence=6;fake_pc=DON_PC_DONE;tools_tick();render_page();
    assert(!pc_view_active()&&pc_starts==1&&pc_seq_painted==6);capture(argv[1],"pc-medicion-completa");
    tap(245,404);assert(pc_view_active()&&pc_starts==2);
    tools_screen_power(true);assert(!pc_view_active()&&pc_stops==1);render_page();
    tap(274,459);assert(page==PC_EXCEL);capture(argv[1],"excel-listo");
    tap(112,380);assert(excel_queries==1&&!excel_runs&&fake_pc==DON_PC_WAIT);
    fake_pc=DON_PC_DONE;tools_tick();render_page();capture(argv[1],"excel-configurado");
    tap(296,380);assert(pc_excel_confirm&&!excel_runs);capture(argv[1],"excel-confirmacion");
    tap(110,380);assert(!pc_excel_confirm&&!excel_runs);
    tap(296,380);tap(286,380);assert(excel_runs==1&&!pc_excel_confirm&&fake_pc==DON_PC_WAIT);
    fake_pc=DON_PC_DONE;tools_tick();render_page();capture(argv[1],"excel-en-marcha");
    tap(205,457);assert(page==PC_VIEW);
    tap(119,459);assert(page==TOOLS&&pc_stops==4);
    nvs_ready=false;
    tap(205,266);assert(page==MANDO);capture(argv[1],"02-mando-sin-pc");
    tap(205,191);assert(key_count==0);tap(205,263);assert(fake_mando==DON_MANDO_WAIT_PAIR);
    fake_mando=DON_MANDO_READY;render_page();capture(argv[1],"03-bluetooth-con-pc");
    tap(125,345);assert(fake_mando==DON_MANDO_OFF&&mando_paused);
    tap(205,263);assert(fake_mando==DON_MANDO_WAIT_PAIR&&!mando_paused);
    fake_mando=DON_MANDO_RETRY;render_page();tap(205,263);assert(fake_mando==DON_MANDO_WAIT_PAIR);
    fake_mando=DON_MANDO_READY;mouse_link=true;render_page();
    tap(205,263);assert(page==MANDO_TOOLS&&fake_mando==DON_MANDO_READY);capture(argv[1],"03-opciones-pc");
    tap(205,215);assert(page==MANDO_SLIDES);capture(argv[1],"03-presentacion");
    tap(205,216);assert(key_count==1);
    tap(205,460);assert(page==MANDO_TOOLS&&fake_mando==DON_MANDO_READY);
    tap(205,300);assert(page==MANDO_PAD);capture(argv[1],"03-mousepad");
    tap(205,260);assert(left_clicks==1&&right_clicks==0&&mouse_moves==0);
    tap(284,444);assert(left_clicks==1&&right_clicks==1);
    contact=(lv_indev_data_t){.point={190,240},.state=LV_INDEV_STATE_PRESSED};
    lv_indev_read(pointer);lv_tick_inc(30);
    contact.point.x+=29;contact.point.y+=20;lv_indev_read(pointer);lv_tick_inc(30);
    contact.point.y+=22;lv_indev_read(pointer);
    contact.state=LV_INDEV_STATE_RELEASED;lv_indev_read(pointer);
    assert(page==MANDO_PAD&&left_clicks==1&&mouse_moves>=1);
    tap(112,442);assert(page==MANDO_TOOLS&&mouse_clears>0&&fake_mando==DON_MANDO_READY);
    tap(205,455);assert(page==MANDO&&fake_mando==DON_MANDO_READY);
    tools_screen_power(true);assert(fake_mando==DON_MANDO_OFF);
    tap(205,460);assert(page==TOOLS&&fake_mando==DON_MANDO_OFF);
    page=HOME;assert(tools_event(OPEN_STOPWATCH));render_page();capture(argv[1],"04-cronometro");
    tap(110,345);assert(stopwatch.running);fake_time+=3000000ULL;tools_tick();
    assert(!strcmp(lv_label_get_text(timer_label),"00:00:03"));tap(110,345);assert(!stopwatch.running);
    tap(303,345);assert(don_timer_display(&stopwatch,fake_time)==0);
    tap(205,456);assert(page==HOME);assert(tools_event(OPEN_COUNTDOWN));render_page();
    tap(205,271);assert(countdown.preset_us==240000000ULL);
    tap(316,407);assert(countdown.preset_us==900000000ULL);
    capture(argv[1],"05-temporizador");(void)don_timer_set(&countdown,0,0,2);render_page();
    tap(110,350);assert(countdown.running);tap(205,456);assert(page==HOME);
    fake_time+=2000000ULL;tools_tick();tools_tick();
    assert(timer_notice&&display_alert_pending&&notice_count==1);
    page=SETTINGS;assert(tools_event(OPEN_HARDWARE));render_page();capture(argv[1],"06-pruebas");
    tap(115,280);assert(page==SCREEN_TEST);tap(80,160);tap(310,277);
    assert(touch_points==9);capture(argv[1],"07-pantalla-y-toque");
    tap(205,455);assert(page==HARDWARE_TEST);
    tap(205,152);assert(page==MOTION_TEST);motion_tick();capture(argv[1],"08-movimiento");
    tap(205,455);assert(page==HARDWARE_TEST);tap(289,280);assert(page==WIFI_SCAN);
    fake_networks=(don_wifi_scan_snapshot_t){.stage=DON_WIFI_SCAN_READY,.revision=2,.count=5,
        .ap={{"Casa_2.4",-44,DON_WIFI_SCAN_PERSONAL},{"Muy larga red de prueba 01234",-51,DON_WIFI_SCAN_PERSONAL},{"Invitados",-62,DON_WIFI_SCAN_OPEN},{"Red empresa",-73,DON_WIFI_SCAN_OTHER},{"Red #5",-80,DON_WIFI_SCAN_PERSONAL}}};
    render_page();capture(argv[1],"09-redes");
    tap(205,338);assert(page==WIFI_SCAN);tap(194,397);assert(wifi_page==1);tap(65,398);assert(wifi_page==0);
    tap(205,175);assert(page==FIELD_EDIT&&wifi_edit_secret&&!strcmp(wifi_ssid,"Casa_2.4"));
    page=TOOLS;render_page();tap(110,397);assert(page==QR_TOOLS);tap(205,218);assert(qr_contact);
    strcpy(qr_label,"Contacto de muestra");strcpy(qr_number,"+12025550100");render_page();
    tap(205,385);assert(page==QR_SHOW);capture(argv[1],"10-qr");
    fake_time+=31000000ULL;tools_tick();assert(page==QR_SETUP);
    page=TOOLS;render_page();tap(205,331);assert(page==WHIP);capture(argv[1],"11-sonidos");
    tap(119,382);assert(page==EFFECT_DETAIL&&media_slot==10);
    tap(205,249);assert(last_fx==10);
    atomic_store(&media_running,false);tap(290,447);assert(page==WHIP);
    tap(270,382);assert(page==EFFECT_DETAIL&&media_slot==11);
    tap(205,249);assert(last_fx==11);
    atomic_store(&media_running,false);tap(290,447);assert(page==WHIP);
    fx_requests=0;
    tap(115,154);assert(page==EFFECT_DETAIL);capture(argv[1],"18-latigo");
    sound_volume=80;
    tap(205,251);assert(fx_requests==1&&last_scene==0&&last_fx==0&&last_volume==80&&!last_story_effect);
    sound_volume=40;
    tap(205,251);assert(atomic_load(&media_cancel));
    atomic_store(&media_running,false);atomic_store(&media_report,DON_MEDIA_OK+1);
    tools_tick();render_page();tap(205,322);assert(media_training);capture(argv[1],"19-aprende-el-gesto");
    tap(205,322);assert(!media_training);
    tap(295,443);assert(page==WHIP);
    tap(145,435);assert(media_listening);
    tools_screen_power(true);assert(!media_listening);
    tap(300,435);assert(page==TOOLS);
    tap(205,147);assert(page==BOOK_LIBRARY);
    capture(argv[1],"24-cuentos");tool_open(STORY_MENU);render_page();assert(page==STORY_MENU);capture(argv[1],"20-modos-de-cuento");
    nvs_ready=true;
    tap(205,178);assert(story_speed==2&&nvs_story_speed==2);
    tap(205,178);assert(story_speed==0&&nvs_story_speed==0);
    story_speed=1;media_restore();assert(story_speed==0);
    tap(113,372);assert(last_scene==7&&last_fx==DON_SFX_COUNT&&last_speed==85);
    atomic_store(&media_running,false);render_page();
    tap(275,375);assert(simulated_usb==DON_USB_WAITING);
    tap(205,243);assert(page==STORY_MENU);
    tap(275,375);assert(simulated_usb==DON_USB_STOPPED);
    render_page();tap(205,243);assert(page==STORY_PLAY&&story_narrator);capture(argv[1],"21-don-cuenta");
    tools_tick();render_page();
    assert(last_scene==1&&last_fx==DON_SFX_COUNT&&last_speed==85);
    unsigned during_voice=fx_requests;
    tap(205,242);assert(story_voice_active&&!story_reaction_until&&fx_requests==during_voice);
    assert(!strcmp(lv_label_get_text(media_line),"Escucha a Don..."));
    atomic_store(&media_running,false);atomic_store(&media_report,DON_MEDIA_OK+1);tools_tick();render_page();
    assert(!story_voice_active&&fx_requests==during_voice);
    tap(205,242);assert(story_reaction_until&&last_scene==0&&last_fx==9&&last_story_effect&&fx_requests==during_voice+1);
    capture(argv[1],"22-enzo-toca");
    unsigned fx_before=fx_requests;
    tap(296,468);assert(story_scene==1&&story_voice_pending&&atomic_load(&media_cancel));
    tools_tick();assert(fx_requests==fx_before);
    atomic_store(&media_running,false);atomic_store(&media_report,DON_MEDIA_STOPPED+1);tools_tick();render_page();
    assert(last_scene==2&&fx_requests==fx_before+1&&last_speed==85&&!atomic_load(&media_cancel));
    capture(argv[1],"22-casa-de-paja");
    tap(95,467);assert(page==STORY_MENU&&atomic_load(&media_cancel));
    atomic_store(&media_running,false);render_page();
    tap(205,316);assert(page==STORY_PLAY&&!story_narrator);capture(argv[1],"23-yo-cuento");
    fx_before=fx_requests;tools_tick();assert(fx_requests==fx_before);
    tap(205,236);assert(last_scene==0&&last_fx==9&&last_story_effect);
    atomic_store(&media_running,false);render_page();
    for(unsigned i=1;i<DON_STORY_SCENES;i++){
        tap(296,468);assert(story_scene==i&&!story_voice_pending);
        char shot[24];snprintf(shot,sizeof(shot),"cuento-%u",i+1);capture(argv[1],shot);
    }
    tap(296,468);assert(page==STORY_MENU);
    tap(205,473);assert(page==BOOK_LIBRARY);
    tap(205,370);assert(simulated_books&&simulated_usb==DON_USB_WAITING);
    tools_tick();render_page();capture(argv[1],"29-copiar-cuentos-usb");
    tap(205,238);assert(page==BOOK_LIBRARY);
    simulated_usb=DON_USB_COPYING;simulated_count=12;tools_tick();render_page();
    assert(strstr(book_feedback,"12 de 47"));
    simulated_usb=DON_USB_DONE;simulated_count=47;tools_tick();render_page();
    assert(strstr(book_feedback,"Ya puedes"));
    tap(205,238);assert(page==BOOK_PAGE&&atomic_load(&book_loading)&&last_book_read.book_id==DON_BOOK_RICITOS);
    book_worker_read(last_book_read.book_id,last_book_read.book_chapter);tools_tick();render_page();
    if(!getenv("DON_TEST_SD")){
        assert(book_status==DON_BOOK_NO_FILES&&!book_shown);
        tap(205,319);assert(atomic_load(&book_loading));
        tap(56,91);assert(page==BOOK_LIBRARY);
        book_worker_read(last_book_read.book_id,last_book_read.book_chapter);tools_tick();render_page();
        assert(!book_shown&&!book_incoming&&!atomic_load(&book_loading));
    }else{
        const int selectors[]={0,238,300,172};
        for(unsigned id=DON_BOOK_RICITOS;id<=DON_BOOK_CERDITOS;id++){
            if(id!=DON_BOOK_RICITOS){
                tap(205,selectors[id]);assert(page==BOOK_PAGE&&last_book_read.book_id==id);
                book_worker_read(last_book_read.book_id,last_book_read.book_chapter);tools_tick();render_page();
            }
            for(unsigned c=1;c<=don_book_chapters(id);c++){
                const don_book_recipe_t *r=don_book_recipe(id,c);
                assert(book_id==id&&book_chapter==c&&book_shown&&book_shown->refs==2&&book_shown->poses==1+r->variants&&book_pose==0);
                for(unsigned i=0;i<r->variants;i++){
                    char shot[40];
                    snprintf(shot,sizeof(shot),"cuento-%u-%u-reaccion-%u",id,c,i+1);
                    tap(61+r->targets[i].x,128+r->targets[i].y);
                    assert(last_book_audio.book_id==id&&last_book_audio.book_chapter==c&&last_book_audio.book_variant==i);
                    assert(book_pose==i+1&&atomic_load(&media_running));
                    capture(argv[1],shot);
                    tap(205,376);assert(book_pose==i+1);
                    atomic_store(&media_running,false);atomic_store(&media_report,DON_MEDIA_OK+1);tools_tick();render_page();
                }
                if(id==DON_BOOK_LIEBRE&&c==2){tap(205,261);assert(book_pose==0&&book_steps==0);}
                tap(275,472);
                if(c<don_book_chapters(id)){
                    assert(book_chapter==c+1&&last_book_read.book_chapter==c+1);
                    book_worker_read(last_book_read.book_id,last_book_read.book_chapter);tools_tick();render_page();
                }
            }
            assert(page==BOOK_LIBRARY&&!book_shown);
        }
        tap(205,172);assert(page==BOOK_PAGE);
        tap(56,91);assert(page==BOOK_LIBRARY);
        book_worker_read(last_book_read.book_id,last_book_read.book_chapter);tools_tick();render_page();
        assert(!book_shown&&!book_incoming&&!atomic_load(&book_loading));
    }
    don_gesture_shape_t t={.duration=23};
    t.value[0][0]=100;t.value[1][0]=100;
    media_bank.sample[2][0]=media_bank.sample[2][1]=t;
    assert(media_save());
    don_gesture_bank_init(&media_bank);assert(!don_gesture_bound(&media_bank,2));
    media_restore();assert(don_gesture_bound(&media_bank,2));
    page=TASK_EDIT;assert(tools_event(OPEN_TASK_AUDIO));render_page();capture(argv[1],"12-leer-tarea");
    tap(205,320);assert(atomic_load(&tts_running));
    tap(205,331);assert(tts_should_stop());
    atomic_store(&tts_running,false);
    page=HARDWARE_TEST;render_page();tap(289,214);assert(page==SOUND_SETTINGS);
    capture(argv[1],"13-probar-voz");
    tap(290,368);assert(atomic_load(&tts_running)&&!strcmp(tts_message,tts_demo));
    tap(290,368);assert(tts_should_stop());
    atomic_store(&tts_running,false);tap(205,471);assert(page==HARDWARE_TEST);
    tap(116,214);assert(page==MIC_TEST&&!busy);capture(argv[1],"14-mic-listo");
    tap(205,369);assert(busy&&active_job==MIC_CHECK);capture(argv[1],"15-mic-grabando");
    tap(212,439);assert(atomic_load(&voice_cancel));busy=false;atomic_store(&voice_cancel,false);
    mic_wav=mock_clip;mic_len=sizeof(mock_clip);mic_peak=6500;render_page();capture(argv[1],"16-mic-capturado");
    sound_volume=0;tap(212,359);assert(!busy&&!mic_jobs&&strstr(status,"0%"));
    sound_volume=40;tap(212,359);assert(busy&&active_job==MIC_LISTEN_JOB&&mic_jobs==1);
    capture(argv[1],"17-mic-reproduciendo");tap(205,439);assert(atomic_load(&voice_cancel));
    busy=false;render_page();tap(294,441);assert(page==HARDWARE_TEST&&!mic_wav);
    puts("LVGL touch, navigation, no overlap, QR render, mute/stop, elapsed and one-shot tests PASS");
}
'''
sound_start=main.index("    } else if(page==SOUND_SETTINGS) {", main.index("static void render(void)\n{"))
sound_end=main.index("    } else if(page==OUTBOX)",sound_start)
sound_view=main[main.index("\n",sound_start):sound_end]
tail=tail.replace("/* EXACT_SOUND_VIEW */",sound_view)
mic_start=main.index("    } else if(page==MIC_TEST) {",main.index("static void render(void)\n{"))
mic_end=main.index("    } else if(page==ALARM_SETTINGS)",mic_start)
tail=tail.replace("/* EXACT_MIC_VIEW */",main[main.index("\n",mic_start):mic_end])
stub=stub.replace("static bool nvs_ready,busy,sound_enabled=true,", "static bool error_sound_enabled=true;\nstatic bool nvs_ready,busy,sound_enabled=true,")
source=out/"tools_harness.c"
source.write_text(pre+"\n"+enums+"\n"+stub+"\n"+"\n".join(get_func(i) for i in ("block","text","scroll_text","ui_button","banner","mic_listen","wifi_draw"))+'\n#include "don_shell_ui.inc"\n#include "don_tools_ui.inc"\n'+tail)
exe=out/"tools_harness"
cmd=["cc","-std=c11","-Wall","-g","-DLV_CONF_INCLUDE_SIMPLE",f"-I{out}",f"-I{conf}",f"-I{lvgl}",f"-I{fw}",str(source),str(fw/"don_avatar.c"),str(lib),"-lm","-lstdc++","-o",str(exe)]
subprocess.run(cmd,check=True)
subprocess.run([str(exe),str(out)],check=True)
