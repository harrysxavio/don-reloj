#include <stdbool.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "cJSON.h"
#include "don_io.h"
#include "don_books_sd.h"
#include "don_display.h"
#include "don_screen_idle.h"
#include "don_boot_key.h"
#include "driver/gpio.h"
#include "don_home_face.h"
#include "don_clock_zone.h"
#include "don_clock_rtc.h"
#include "don_voice_usb.h"
#include "don_bigkeys.h"
#include "don_reminder.h"
#include "don_pull.h"
#include "don_swipe_drag.h"
#include "don_voice_draft.h"
#include "don_agenda_demo.h"
#include "don_focus_policy.h"
#include "don_outbox.h"
#include "don_tasks_view.h"
#include "don_sync.h"
#include "don_sync_badge.h"
#include "don_memory.h"
#include "don_text_display.h"
#include "don_theme.h"
#include "don_timers.h"
#include "don_wifi_scan.h"
#include "don_ble_mando.h"
#include "don_imu.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

typedef enum { HOME, NAME, DESCRIPTION, PRIORITY, OWNER, REVIEW, DONE, SETTINGS, SOUND_SETTINGS, MIC_TEST, ALARM_SETTINGS, ALARM_HOURS, ALARM_DAYS, OUTBOX, SHEETS_TEST, DIAGNOSTIC, DON_MENU, WORK_AGENDA, WIFI_SETUP, TASKS_VIEW, TASK_EDIT, REMINDER_VIEW, FIELD_EDIT, DISCARD_DRAFT, FOCUS_VIEW, FOCUS_NOTICE, TASK_TEXT, EXTRA_MENU, TOOLS, STOPWATCH, COUNTDOWN, WIFI_SCAN, QR_TOOLS, QR_SETUP, QR_SHOW, MANDO, WHIP, MOTION_TEST, HARDWARE_TEST, TASK_AUDIO, SCREEN_TEST, EFFECT_DETAIL, STORY_MENU, STORY_PLAY, MANDO_TOOLS, MANDO_SLIDES, MANDO_PAD, CLOCK_ONLY, BOOK_LIBRARY, BOOK_PAGE, PC_VIEW, PC_EXCEL } Page;
typedef enum { GO_NEW=1, RECORD, NEXT, CHOOSE1, CHOOSE2, CHOOSE3, SAVE, BACK, BRIGHT, OPEN_WIFI, JOIN_WIFI, CANCEL_RECORD, STOP_RECORD, SEND_AUDIO, DROP_RECORD, ADD_AUDIO, TOGGLE_MIC, OPEN_SOUND, TOGGLE_SOUND, TOGGLE_ERRORS, VOL_DOWN, VOL_UP, TEST_ERROR, TOGGLE_REMIND, EDIT_FIELD, APPLY_FIELD, OPEN_DRAFT, HOLD_SAVE, FORGET_DRAFT, CONFIRM_FORGET, TEST_REMINDER, EDIT_SSID, EDIT_WIFI_KEY, TEST_MIC, OPEN_MIC, ALARM_LESS, ALARM_MORE,
    ALARM_WORK, ALARM_HOUR_PAGE, ALARM_DAY_PAGE, ALARM_START_LESS, ALARM_START_MORE,
    ALARM_END_LESS, ALARM_END_MORE, ALARM_DAY_SUN, ALARM_DAY_MON, ALARM_DAY_TUE,
    ALARM_DAY_WED, ALARM_DAY_THU, ALARM_DAY_FRI, ALARM_DAY_SAT, RETRY_OUTBOX, OPEN_SHEETS_TEST, RUN_SHEETS_TEST, OPEN_DIAGNOSTIC, MENU_PRIORITIES, MENU_TASKS, MENU_WORK, AGENDA_TRY, AGENDA_CANCEL, AGENDA_ACK, FOCUS_OPEN=200, FOCUS_PREV, FOCUS_NEXT, FOCUS_ACK, FOCUS_DEMO, FOCUS_DEMO_CANCEL, FOCUS_AGENDA, SCREEN_TIMEOUT=214, TASK_NAME_FIELD, TASK_DESC_FIELD, FOCUS_ON_ROW=300,
 OPEN_EXTRA=400, OPEN_TOOLS, OPEN_STOPWATCH, OPEN_COUNTDOWN, TIMER_TOGGLE, TIMER_RESET, TIMER_DISMISS,
 TIMER_H_PLUS, TIMER_M_PLUS, TIMER_S_PLUS, TIMER_H_MINUS, TIMER_M_MINUS, TIMER_S_MINUS, TIMER_1M, TIMER_5M, TIMER_15M,
 WIFI_SEARCH, WIFI_MANUAL, WIFI_PREV, WIFI_NEXT, QR_OPEN, QR_CONTACT, QR_LINK, QR_EDIT_NAME, QR_EDIT_TEL, QR_EDIT_LINK, QR_DISPLAY,
 MANDO_OPEN, MANDO_PAIR, MANDO_PREV, MANDO_NEXT, MANDO_FORGET, MANDO_CONFIRM_FORGET,
 WHIP_OPEN, WHIP_TOGGLE, OPEN_HARDWARE, OPEN_MOTION, TEST_VOICE, STOP_TTS, READ_TASK, READ_TASK_BODY, OPEN_TASK_AUDIO, OPEN_SCREEN_TEST, SCREEN_COLOR, TOUCH_1, TOUCH_2, TOUCH_3, TOUCH_4,
 MIC_LISTEN=480, WIFI_CHOICE=490, EFFECT_PICK=520,
 EFFECT_ARM=540, EFFECT_TRY, EFFECT_LEARN, EFFECT_FORGET, MEDIA_STOP,
 STORY_OPEN, STORY_DON, STORY_PARENT, STORY_PREVIEW, STORY_PRIMARY, STORY_CUE, STORY_PREV, STORY_NEXT, STORY_WIND, STORY_USB, STORY_SPEED, MANDO_DISCONNECT, MANDO_MODES, MANDO_SLIDE_VIEW, MANDO_PAD_VIEW, MANDO_RIGHT_CLICK, MANDO_CONFIG, CLOCK_ONLY_TOGGLE, HOME_SETTINGS, HOME_OUTBOX, HOME_MENU, BOOK_PIGS, BOOK_RICITOS, BOOK_LIEBRE, BOOK_PLAY_A, BOOK_PLAY_B, BOOK_PLAY_C, BOOK_LISTEN, BOOK_NEXT, BOOK_RELOAD, BOOK_USB, PC_OPEN, PC_DURATION, PC_MEASURE, PC_CPU, PC_RAM, PC_EXCEL_OPEN, PC_EXCEL_STATUS, PC_EXCEL_RUN, PC_EXCEL_CONFIRM, PC_EXCEL_CANCEL } Action;
typedef enum { MIC_CHECK, CAPTURE, TONE_NOTICE, TONE_ERROR, TONE_CHECK_NOTICE, TONE_CHECK_ERROR, TONE_REVIEW, TONE_REVIEW_TEST, TTS_PLAY, MIC_LISTEN_JOB, MEDIA_PLAY, BOOK_READ, BOOK_AUDIO } JobKind;
typedef struct { char id[21],name[801],description[5601],priority[9],owner[9]; } Draft;
typedef struct { JobKind kind; unsigned volume; const uint8_t *wav; size_t len; unsigned media_effect,media_scene,effect_volume,media_speed; bool story_effect; unsigned book_id,book_chapter,book_variant; } Job;
typedef struct { JobKind kind; bool ok; unsigned peak,duration_ms; uint8_t *wav; size_t len; const char *error; } Result;

static Page list_return=HOME,reminder_return=TASKS_VIEW;
static bool task_text_changed,task_edit_name;
static Page page, last_page, field_return, focus_return=DON_MENU, agenda_return=DON_MENU;
static char focus_today[11], last_focus_choice[11];
static int64_t focus_last_hour;
static unsigned focus_page, focus_row_n, avatar_taps, focus_prev_count;
static uint32_t focus_demo_at, focus_demo_displayed, focus_tick_at;
static bool focus_wakeup, focus_demo_armed, focus_demo_open, focus_demo_notice;
static bool focus_tone_pending;
static int focus_demo_audio; /* 0 pending, 1 sent, 2 disabled, -1 failed */
static char focus_rows[5][36];
static char focus_note[96];
static void focus_notice_tick(void);
static const don_task_item_t *next_alarm(void);
static void focus_render(void);
static void focus_choice_remember(void);
static void focus_preferences(bool write);
static void *don_json_malloc(size_t n);
static unsigned focus_selection_bits;
static atomic_int focus_test_tone;
static bool redraw_pending;
static don_agenda_demo_t agenda;
static don_agenda_stage_t agenda_drawn;
static lv_obj_t *agenda_countdown,*agenda_headline;
static esp_reset_reason_t reset_cause;
typedef struct {uint32_t magic,action,last_view;} BootMarker;
RTC_NOINIT_ATTR static volatile BootMarker previous;
static BootMarker reset_origin;
enum { BOOT_MARK=0x444F4E33 };
static const char *reset_label(void)
{
    switch(reset_cause){
        case ESP_RST_POWERON:return "Encendido";
        case ESP_RST_SW:return "Reinicio por software";
        case ESP_RST_PANIC:return "Fallo del sistema";
        case ESP_RST_TASK_WDT:case ESP_RST_INT_WDT:case ESP_RST_WDT:return "Tiempo de espera agotado";
        case ESP_RST_BROWNOUT:return "Caida de alimentacion";
        default:return "Otro motivo";
    }
}
static lv_obj_t *screen,*root_screen,*clock_line,*home_clock_hint,*home_date,*battery_line,*wifi_mark,*entry;
static lv_obj_t *swipe_preview;
static lv_indev_read_cb_t touch_driver_read;
static lv_indev_t *wake_touch_device;
static don_swipe_drag_t drag;
static bool touch_down,swipe_claim,slide_released,slide_settling,avatar_pending;
static uint32_t avatar_tapped;
static int16_t sample_x,sample_y;
static Page drag_page,preview_page,slide_destination;
static int preview_sign,preview_axis;
static bool preview_mine,slide_mine;
static don_swipe_direction_t released_direction;
static don_bigkeys_t *edit_keys;
static bool wifi_edit_secret,wifi_open;
static Page tools_return=DON_MENU,extra_return=DON_MENU,wifi_return=SETTINGS,mic_return=SETTINGS,sound_return=SETTINGS,mando_return=TOOLS;
static atomic_bool tts_running,tts_cancel,media_running,media_cancel;
static atomic_int media_report;
static atomic_int tts_outcome;
DON_PSRAM_BSS static char tts_message[5601];
static lv_obj_t *timer_label,*motion_label,*remote_label,*voice_status;
static don_timer_t stopwatch,countdown;
static bool timer_notice,timer_pending_tone,mando_confirm;
static don_imu_gesture_t whip_gesture;
static char qr_label[65],qr_number[29],qr_link[161];
static bool qr_contact;
static Action qr_field;
static unsigned wifi_page;
static bool wifi_join_tracking;
static uint64_t wifi_join_started;
static const char *tts_demo="La revision es a las ocho y quince. Hay dos tareas pendientes en Páuer Ótomeit.";
static void tools_tick(void);
static void clock_only_toggle(void);
static void tools_screen_power(bool off);
static void motion_tick(void);
static bool media_needs_imu(void);
static void tool_leave(Page to);
static void tool_open(Page to);
static void set_qr_brightness(void);
static bool tools_event(Action a);
static void tools_restore(void);
static bool tools_render(void);
static bool pc_view_active(void);
static void tts_request(const char *message);
static char wifi_ssid[33],wifi_pass[64];
DON_PSRAM_BSS static Draft draft;
static QueueHandle_t jobs,results;
static bool busy,submitted,nvs_ready;
static bool mic_enabled=true,sound_enabled=true,error_sound_enabled=true;
static unsigned sound_volume=40;
DON_PSRAM_BSS static don_outbox_snapshot_t outbox;
static unsigned outbox_page;
enum { OUTBOX_PREV=250, OUTBOX_NEXT };
static bool pull_tracking,pull_cancel_click,pull_wait;
static lv_point_t pull_origin;
static uint32_t pull_started,pull_original;
static unsigned brightness_step=2;
static unsigned idle_seconds=DON_IDLE_DEFAULT;
static don_screen_idle_t screen_idle;
static lv_timer_t *frame_timer,*service_timer;
static atomic_bool boot_fell;
static don_boot_key_t boot_key;
static bool boot_key_available,clock_toggle_pending;
static Page clock_return=HOME;
static bool display_alert_pending;
static char status[112];
static JobKind active_job;
static atomic_bool voice_cancel,voice_stop;
static bool pending_audio,append_audio;
DON_PSRAM_BSS static char pending_title[3010];
static unsigned pending_ms;
static uint8_t *pending_wav;
static uint8_t *mic_wav; /* Temporary copy, owned by UI; audio worker only borrows it. */
static size_t mic_len;
static unsigned mic_peak;
static void mic_discard(void)
{
    free(mic_wav);
    mic_wav=NULL;mic_len=0;mic_peak=0;
}
static size_t pending_len;

typedef struct { uint8_t *wav; size_t len; bool append; const char *error; } VoiceTake;
static VoiceTake takes[2];
static don_voice_draft_t dictation;
static int wire_field;
static atomic_bool wire_done;
static atomic_bool wire_active;
static don_voice_result_t wire_result;
DON_PSRAM_BSS static char wire_text[14000];

static int dict_field(Page p){return p==DESCRIPTION?1:0;}
static void free_take(int i)
{
    free(takes[i].wav);
    takes[i]=(VoiceTake){0};
}
static void free_capture(void)
{
    free(pending_wav);
    pending_wav=NULL;pending_len=0;pending_audio=false;append_audio=false;
}
static bool dict_in_flight(void){return don_voice_pending(&dictation,0)||don_voice_pending(&dictation,1);}
static bool dict_needs_name(void)
{
    return dictation.field[0]==DON_DICT_FAILED||pending_title[0];
}
static void voice_kick(void);
DON_PSRAM_BSS static don_task_item_t editing_task,alert_task;
static don_cache_t *local_tasks;
DON_PSRAM_BSS static don_task_item_t daily_list[5],daily_preview[5];
static unsigned daily_list_n;
static don_sync_state_t sync_state,badge_state;
static bool mine_only,list_needs_draw,list_online;
static lv_obj_t *task_scroll,*sync_badge_background,*sync_badge_text;
static int list_position;
static void show_tasks(bool mine);
static don_reminder_state_t reminder_clock;
static time_t remind_after;
static bool reminders_enabled=true,test_reminder,alert_active;
static don_reminder_config_t reminder_config=DON_REMINDER_DEFAULT;
static void start(JobKind kind);
static void task_action(unsigned a);

static _Atomic don_voice_phase_t voice_phase;
static atomic_uint voice_blocks;
enum { WAVE_COLS=48, WAVE_SPACING=6 };
static atomic_uint wave_cursor,wave_slots[WAVE_COLS];
static unsigned wave_drawn;
static void publish_wave(int16_t low,int16_t high)
{
    unsigned pos=atomic_load_explicit(&wave_cursor,memory_order_relaxed);
    uint32_t packed=(uint16_t)low|((uint32_t)(uint16_t)high<<16);
    atomic_store_explicit(&wave_slots[pos%WAVE_COLS],packed,memory_order_relaxed);
    atomic_store_explicit(&wave_cursor,pos+1,memory_order_release);
}
static void waveform_draw(lv_event_t *e)
{
    lv_obj_t *o=lv_event_get_target(e);
    lv_area_t a;lv_obj_get_coords(o,&a);
    lv_layer_t *layer=lv_event_get_layer(e);
    lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);
    const int mid=(a.y1+a.y2)/2;
    d.width=1;d.color=lv_color_hex(DON_EDGE);
    d.p1=(lv_point_precise_t){a.x1+7,mid};d.p2=(lv_point_precise_t){a.x2-7,mid};
    lv_draw_line(layer,&d);
    const unsigned cursor=atomic_load_explicit(&wave_cursor,memory_order_acquire);
    unsigned count=cursor<WAVE_COLS?cursor:WAVE_COLS;
    d.width=2;d.color=lv_color_hex(DON_ACCENT);d.round_start=true;d.round_end=true;
    for(unsigned i=0;i<count;i++){
        unsigned index=cursor-count+i;
        uint32_t packed=atomic_load_explicit(&wave_slots[index%WAVE_COLS],memory_order_relaxed);
        int low=(int)(int16_t)(uint16_t)packed/240;
        int high=(int)(int16_t)(uint16_t)(packed>>16)/240;
        if(low<-21)low=-21;
        if(low>21)low=21;
        if(high<-21)high=-21;
        if(high>21)high=21;
        if(low==high)high=low+1;
        int x=a.x1+8+(int)(WAVE_COLS-count+i)*WAVE_SPACING;
        d.p1=(lv_point_precise_t){x,mid-high};d.p2=(lv_point_precise_t){x,mid-low};
        lv_draw_line(layer,&d);
    }
}

static lv_obj_t *voice_label,*voice_meter,*voice_detail;
static uint32_t voice_ui_started;
static const uint32_t sky=DON_BG,panel=DON_SURFACE,ink=DON_TEXT,soft=DON_MUTED;
static void draw(void);
static void render(void);
static bool voice_stopped(void) { return atomic_load(&voice_stop); }
static bool voice_progress(don_voice_phase_t phase,unsigned blocks,unsigned peak)
{
    atomic_store(&voice_blocks,blocks);
    (void)peak;
    atomic_store(&voice_phase,phase);
    return !atomic_load(&voice_cancel);
}
static void voice_update(void)
{
    if(!voice_label||!voice_meter||!voice_detail) return;
    don_voice_phase_t phase=atomic_load(&voice_phase);
    bool cancelled=atomic_load(&voice_cancel);
    char line[108];
    const char *msg="";
    if(cancelled) msg="Cancelando...";
    else if(active_job==CAPTURE&&voice_stopped()) msg="Deteniendo...";
    else switch(phase) {
        case DON_PHASE_PREPARE: msg="Abriendo microfono..."; break;
        case DON_PHASE_LINK: msg="Comprobando enlace..."; break;
        case DON_PHASE_RECORD: {
            unsigned tenths=(atomic_load(&voice_blocks)*32U)/100U;
            snprintf(line,sizeof(line),"%s %u.%u / %u s\nHabla ahora",
                     "Grabando",tenths/10,tenths%10,active_job==MIC_CHECK?4:20);
            msg=line; break;
        }
        case DON_PHASE_SEND: msg="Enviando audio..."; break;
        case DON_PHASE_CHECK: msg="Confirmando recepcion..."; break;
        case DON_PHASE_RECEIVED: msg="Audio recibido por el Samsung"; break;
        case DON_PHASE_WAIT: {
            unsigned seconds=(unsigned)(lv_tick_elaps(voice_ui_started)/1000);
            snprintf(line,sizeof(line),"Audio recibido\nTranscribiendo... (%u s)",seconds);
            msg=line; break;
        }
    }
    if(strcmp(lv_label_get_text(voice_label),msg)) lv_label_set_text(voice_label,msg);
    const char *detail=cancelled?"":phase==DON_PHASE_RECORD?"Onda del microfono en vivo":
        phase==DON_PHASE_SEND?"La toma sigue en el reloj":phase==DON_PHASE_WAIT?"No hace falta volver a grabar":"";
    if(strcmp(lv_label_get_text(voice_detail),detail))lv_label_set_text(voice_detail,detail);
    if(!cancelled&&phase==DON_PHASE_RECORD) {
        lv_obj_remove_flag(voice_meter,LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(voice_meter,LV_OBJ_FLAG_HIDDEN);
        if(phase!=DON_PHASE_WAIT) voice_ui_started=lv_tick_get();
    }
}
static const char *voice_error(don_voice_result_t why)
{
    switch(why) {
        case DON_VOICE_NETWORK: return "El reloj perdio la conexion. El audio sigue aqui.";
        case DON_VOICE_NO_GATEWAY: return "El reloj no tiene una ruta al telefono.";
        case DON_VOICE_NO_LISTENER: return "El reloj no alcanzo Don Voz. No envio audio.";
        case DON_VOICE_WRITE_FAILED: return "Envio incompleto. La toma sigue en el reloj.";
        case DON_VOICE_ACK_LOST: return "El reloj no confirmo la entrega. Puedes reenviar.";
        case DON_VOICE_REPLY_LOST: return "Audio recibido. El reloj perdio la respuesta.";
        case DON_VOICE_BAD_PAIRING: return "Don Voz rechazo el emparejamiento del reloj.";
        case DON_VOICE_NO_VOICE: return "Audio recibido, pero no se reconocio voz. Reintenta.";
        case DON_VOICE_TIMEOUT: return "El Samsung tardo demasiado. Puedes reintentar.";
        case DON_VOICE_BUSY: return "El Samsung sigue ocupado. Reintenta en unos segundos.";
        case DON_VOICE_PHONE_VERSION: return "La conexion respondio, pero no reconoce el envio.";
        case DON_VOICE_BAD_AUDIO: return "Audio no valido. Vuelve a grabar.";
        case DON_VOICE_TEXT_TOO_LONG: return "Texto demasiado largo. Divide la toma.";
        case DON_VOICE_CANCELLED: return "Grabacion cancelada. Puedes volver a grabar.";
        default: return "Whisper no termino. Revisa el aviso en Termux.";
    }
}


static void copy_text(char *target,size_t cap,const char *source)
{
    size_t n=strlen(source);
    if(n>=cap) {
        n=cap-1;
        while(n&&((unsigned char)source[n]&0xC0)==0x80) n--;
    }
    memcpy(target,source,n); target[n]=0;
}
static unsigned letter_count(const char *text)
{
    unsigned n=0;
    for(const unsigned char *p=(const unsigned char *)text;*p;p++)
        if((*p&0xc0)!=0x80)n++;
    return n;
}
static void note(const char *text) { copy_text(status,sizeof(status),text); }
static void sample(bool error)
{
    if(!sound_volume||!jobs||atomic_load(&media_running)||(busy&&(active_job==MIC_CHECK||active_job==MIC_LISTEN_JOB)))return;
    Job job={.kind=error?TONE_ERROR:TONE_NOTICE,.volume=sound_volume};
    xQueueSend(jobs,&job,0);
}
static void cue(bool error)
{
    if(error?error_sound_enabled:sound_enabled)sample(error);
}

static void tone_probe(bool error)
{
    if(!sound_volume){note("Volumen en 0%. Subelo para oir la prueba.");return;}
    if(!error&&!sound_enabled){note("Aviso visual. Sonido de avisos desactivado.");return;}
    Job j={.kind=error?TONE_CHECK_ERROR:TONE_CHECK_NOTICE,.volume=sound_volume};
    if(!jobs||xQueueSend(jobs,&j,0)!=pdPASS){note("Audio ocupado. Prueba de nuevo.");return;}
    busy=true;active_job=j.kind;
    note("Probando altavoz...");
}
static void persist(bool clear)
{
    nvs_handle_t h;
    if(!nvs_ready||nvs_open("don_demo",NVS_READWRITE,&h)!=ESP_OK) return;
    if(clear) { nvs_erase_key(h,"pending_v1"); nvs_erase_key(h,"pending_v2"); }
    else nvs_set_blob(h,"pending_v2",&draft,sizeof(draft));
    nvs_commit(h); nvs_close(h);
}
static void restore(void)
{
    nvs_handle_t h;
    if(!nvs_ready||nvs_open("don_demo",NVS_READONLY,&h)!=ESP_OK) return;
    DON_PSRAM_BSS static Draft saved;
    size_t len=sizeof(saved);
    bool ok=nvs_get_blob(h,"pending_v2",&saved,&len)==ESP_OK&&len==sizeof(saved)&&
        saved.id[20]==0&&!strncmp(saved.id,"DON-",4)&&saved.name[800]==0&&saved.description[5600]==0&&
        saved.priority[8]==0&&saved.owner[8]==0;
    if(!ok) {
        struct { char id[21],name[161],description[321],priority[9],owner[9]; } old={0};
        len=sizeof(old);
        if(nvs_get_blob(h,"pending_v1",&old,&len)==ESP_OK&&len==sizeof(old)&&
           old.id[20]==0&&!strncmp(old.id,"DON-",4)&&old.name[160]==0&&old.description[320]==0&&
           old.priority[8]==0&&old.owner[8]==0) {
           memset(&saved,0,sizeof(saved));
           copy_text(saved.id,sizeof(saved.id),old.id); copy_text(saved.name,sizeof(saved.name),old.name);
           copy_text(saved.description,sizeof(saved.description),old.description);
           copy_text(saved.priority,sizeof(saved.priority),old.priority); copy_text(saved.owner,sizeof(saved.owner),old.owner);
           ok=true;
        }
    }
    nvs_close(h);
    if(ok) {
        draft=saved; submitted=true; page=HOME;
        note("Hay una tarea pendiente de confirmar.");
    }
}

static void preferences(bool save)
{
    nvs_handle_t h;
    if(!nvs_ready||nvs_open("don_prefs",save?NVS_READWRITE:NVS_READONLY,&h)!=ESP_OK) return;
    if(save) {
        nvs_set_u8(h,"brightness",brightness_step);
        nvs_set_u8(h,"screen_idle",idle_seconds);
        nvs_set_u8(h,"microphone",mic_enabled);
        nvs_set_u8(h,"sound",sound_enabled);
        nvs_set_u8(h,"error_sound",error_sound_enabled);
        nvs_set_u8(h,"volume",sound_volume);
        nvs_set_u8(h,"reminders",reminders_enabled);
        nvs_set_blob(h,"alarm_cfg",&reminder_config,sizeof(reminder_config));
        nvs_commit(h);
    } else {
        uint8_t v=0;
        if(nvs_get_u8(h,"brightness",&v)==ESP_OK&&v<3) brightness_step=v;
        if(nvs_get_u8(h,"screen_idle",&v)==ESP_OK&&don_idle_timeout_valid(v))idle_seconds=v;
        if(nvs_get_u8(h,"microphone",&v)==ESP_OK) mic_enabled=v!=0;
        if(nvs_get_u8(h,"sound",&v)==ESP_OK) sound_enabled=v!=0;
        if(nvs_get_u8(h,"error_sound",&v)==ESP_OK)error_sound_enabled=v!=0;
        if(nvs_get_u8(h,"volume",&v)==ESP_OK&&v<=100)sound_volume=v;
        if(nvs_get_u8(h,"reminders",&v)==ESP_OK) reminders_enabled=v!=0;
        don_reminder_config_t c={0};size_t n=sizeof(c);
        if(nvs_get_blob(h,"alarm_cfg",&c,&n)==ESP_OK&&n==sizeof(c)&&don_reminder_config_valid(&c))
            reminder_config=c;
        int64_t last=0;
        if(nvs_get_i64(h,"alarm_last",&last)==ESP_OK&&last>0)reminder_clock.last_civil_slot=last;
    }
    nvs_close(h);
}
static void remember_alert(void)
{
    nvs_handle_t h;
    if(nvs_ready&&nvs_open("don_prefs",NVS_READWRITE,&h)==ESP_OK) {
        if(nvs_set_i64(h,"alarm_last",reminder_clock.last_civil_slot)==ESP_OK)nvs_commit(h);
        nvs_close(h);
    }
}
static void alarm_reset_if_hidden(void)
{
    if(!local_tasks||!alert_active)return;
    DON_PSRAM_BSS static don_task_item_t check;
    const don_task_item_t *sets[]={local_tasks->focus,local_tasks->all};
    const unsigned counts[]={local_tasks->focus_n,local_tasks->all_n};
    for(unsigned group=0;group<2;group++)for(unsigned i=0;i<counts[group];i++){
        if(strcmp(sets[group][i].id,alert_task.id))continue;
        check=sets[group][i];don_outbox_pending_values(&check);
        if(don_focus_eligible(check.owner,check.state)&&don_focus_marked(check.focus_date,focus_today))return;
    }
    alert_active=false;
}
static void apply_brightness(void)
{
    const int levels[]={24,47,72};
    bsp_display_brightness_set(page==CLOCK_ONLY?18:levels[brightness_step]);
}
static lv_obj_t *block(lv_obj_t *parent,int x,int y,int w,int h,uint32_t c,int radius)
{
    lv_obj_t *o=lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o,w,h); lv_obj_set_pos(o,x,y);
    lv_obj_set_style_bg_color(o,lv_color_hex(c),0);
    lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_radius(o,radius,0);
    lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(o,LV_OBJ_FLAG_GESTURE_BUBBLE);
    return o;
}
static lv_obj_t *text(lv_obj_t *parent,const char *s,const lv_font_t *font,uint32_t color,int x,int y,int w)
{
    lv_obj_t *o=lv_label_create(parent);
    lv_obj_set_pos(o,x,y); lv_obj_set_width(o,w);
    lv_label_set_long_mode(o,LV_LABEL_LONG_WRAP);
    lv_label_set_text(o,s);
    lv_obj_set_style_text_font(o,font,0);
    lv_obj_set_style_text_color(o,lv_color_hex(color),0);
    lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);
    return o;
}
static void event(lv_event_t *e);
static void scroll_text(const char *source,int x,int y,int w,int h,const lv_font_t *font)
{
    lv_obj_t *pane=block(screen,x,y,w,h,panel,12);
    lv_obj_add_flag(pane,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(pane,LV_DIR_VER);
    lv_obj_set_scrollbar_mode(pane,LV_SCROLLBAR_MODE_AUTO);
    size_t cap=strlen(source)+1;
    char *visible=malloc(cap);
    if(!visible) return;
    don_screen_text(visible,cap,source);
    lv_obj_t *box=text(pane,visible,font,ink,9,10,w-18);
    lv_obj_set_style_text_align(box,LV_TEXT_ALIGN_LEFT,0);
    lv_label_set_long_mode(box,LV_LABEL_LONG_WRAP);
    free(visible);
}
typedef enum { UI_MAIN, UI_SECONDARY, UI_ALERT } UiRole;
static lv_obj_t *ui_button(const char *s,Action a,int x,int y,int w,int h,UiRole role)
{
    lv_obj_t *b=lv_button_create(screen);
    lv_obj_set_pos(b,x,y);
    lv_obj_set_size(b,w,h);
    lv_obj_set_style_pad_all(b,0,0);
    lv_obj_set_style_radius(b,15,0);
    uint32_t background=role==UI_MAIN?DON_ACCENT:role==UI_ALERT?DON_BAD_BG:DON_SURFACE;
    uint32_t foreground=role==UI_MAIN?DON_INK:role==UI_ALERT?DON_BAD:DON_TEXT;
    lv_obj_set_style_bg_color(b,lv_color_hex(background),0);
    lv_obj_set_style_bg_color(b,lv_color_hex(role==UI_MAIN?DON_ACCENT_DOWN:DON_SURFACE_2),LV_STATE_PRESSED);
    lv_obj_set_style_border_width(b,1,0);
    lv_obj_set_style_border_color(b,lv_color_hex(role==UI_MAIN?DON_ACCENT:DON_EDGE),0);
    lv_obj_set_style_shadow_width(b,0,0);
    lv_obj_remove_flag(b,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(b,event,LV_EVENT_CLICKED,(void *)(uintptr_t)a);
    lv_obj_add_flag(b,LV_OBJ_FLAG_GESTURE_BUBBLE);
    if(!s)return b;
    lv_obj_t *l=lv_label_create(b);
    lv_label_set_text(l,s);
    lv_obj_set_style_text_color(l,lv_color_hex(foreground),0);
    lv_obj_set_style_text_font(l,w<174?&lv_font_montserrat_18:&lv_font_montserrat_22,0);
    lv_obj_center(l);
    return b;
}
static void button(const char *s,Action a,int x,int y,int w)
{
    const bool primary=a==RECORD||a==STOP_RECORD||a==SEND_AUDIO||a==NEXT||a==SAVE||a==APPLY_FIELD||a==GO_NEW||a==OPEN_DRAFT;
    ui_button(s,a,x,y,w,55,primary?UI_MAIN:UI_SECONDARY);
}
static void banner(const char *message,int y,int h)
{
    if(!message||!*message)return;
    lv_obj_t *o=block(screen,34,y,342,h,DON_WARN_BG,10);
    lv_obj_add_flag(o,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(o,LV_DIR_VER);
    lv_obj_set_scrollbar_mode(o,LV_SCROLLBAR_MODE_AUTO);
    lv_obj_t *l=text(o,message,&lv_font_montserrat_16,DON_WARN,12,5,318);
    lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_LEFT,0);
    lv_label_set_long_mode(l,LV_LABEL_LONG_WRAP);
}
static void dict_strip(void)
{
    static const char *const label[2]={"Nombre","Descripcion"};
    for(int i=0;i<2;i++){
        don_dict_state_t st=dictation.field[i];
        const char *value=st==DON_DICT_QUEUED?"En cola":st==DON_DICT_RUNNING?"Procesando":
            st==DON_DICT_OK?"Texto listo":st==DON_DICT_FAILED?"Revisar":"Sin dictado";
        unsigned color=st==DON_DICT_FAILED?DON_BAD:st==DON_DICT_OK?DON_ACCENT:
                        st==DON_DICT_EMPTY?DON_MUTED:DON_WARN;
        char line[38];snprintf(line,sizeof(line),"%s: %s",label[i],value);
        block(screen,30+i*176,308,174,25,DON_SURFACE,7);
        text(screen,line,&lv_font_montserrat_14,color,31+i*176,313,172);
    }
}
static void badge(const char *message,int x,int y,int w)
{
    lv_obj_t *o=block(screen,x,y,w,30,DON_SURFACE_2,12);
    text(o,message,&lv_font_montserrat_16,DON_ACCENT,0,6,w);
}
static void avatar_touch(lv_event_t *e)
{
    (void)e;
    if(swipe_claim||slide_settling)return;
    if(!avatar_pending||lv_tick_elaps(avatar_tapped)>320)avatar_taps=0;
    avatar_tapped=lv_tick_get();avatar_pending=true;
    if(++avatar_taps>=3){
        avatar_pending=false;avatar_taps=0;focus_return=HOME;focus_page=0;focus_note[0]=0;
        page=FOCUS_VIEW;note("");draw();
    }
}
static void update_sync_badge(void)
{
    if(!sync_badge_text||!sync_badge_background)return;
    const bool online=don_online();
    const uint32_t elapsed=lv_tick_elaps(pull_started);
    const don_sync_badge_t kind=don_sync_badge_pick(online,badge_state.working,badge_state.failed,
        badge_state.updated!=0,pull_wait,badge_state.completed,pull_original,elapsed);
    if(pull_wait&&(!online||(badge_state.completed!=pull_original&&elapsed>=1000)))pull_wait=false;
    const char *message;
    uint32_t fg=DON_MUTED,bg=DON_SURFACE;
    char stamp[54];
    switch(kind){
        case DON_BADGE_WAIT:
            message=LV_SYMBOL_REFRESH "  Actualizacion solicitada";fg=0xA8E7D0;bg=0x173937;break;
        case DON_BADGE_RUNNING:
            message=LV_SYMBOL_REFRESH "  Sincronizando...";fg=0xA8E7D0;bg=0x173937;break;
        case DON_BADGE_CURRENT: {
            struct tm local={0};
            if(localtime_r(&badge_state.updated,&local)){
                snprintf(stamp,sizeof(stamp),LV_SYMBOL_OK "  Al dia  /  %02d:%02d",local.tm_hour,local.tm_min);
                message=stamp;
            } else message=LV_SYMBOL_OK "  Al dia";
            fg=0xA8E7D0;bg=0x1C3B2F;break;
        }
        case DON_BADGE_FAILED:
            message=badge_state.available?LV_SYMBOL_WARNING "  No se actualizo  /  Copia local":
                                         LV_SYMBOL_WARNING "  No se actualizo";
            fg=DON_WARN;bg=DON_WARN_BG;break;
        case DON_BADGE_OFFLINE:
            message=badge_state.available?"Sin Wi-Fi  /  Copia local":"Sin Wi-Fi";break;
        default:
            message=badge_state.available?"Copia local  /  Sin confirmar":"Esperando la primera lectura";break;
    }
    if(strcmp(lv_label_get_text(sync_badge_text),message))lv_label_set_text(sync_badge_text,message);
    if((uintptr_t)lv_obj_get_user_data(sync_badge_background)!=(uintptr_t)kind+1u){
        lv_obj_set_user_data(sync_badge_background,(void *)((uintptr_t)kind+1u));
        lv_obj_set_style_bg_color(sync_badge_background,lv_color_hex(bg),0);
        lv_obj_set_style_text_color(sync_badge_text,lv_color_hex(fg),0);
    }
}
static void wifi_draw(lv_event_t *e)
{
    lv_obj_t *o=lv_event_get_target(e);lv_area_t a;lv_obj_get_coords(o,&a);
    lv_layer_t *layer=lv_event_get_layer(e);
    don_wifi_state_t state=(don_wifi_state_t)((uintptr_t)lv_obj_get_user_data(o)-1u);
    const uint32_t color=state==DON_WIFI_OK?0x7FCBFF:state==DON_WIFI_JOINING?0xFFCA65:0xFF827F;
    const int xy[3][7][2]={
        {{1,9},{6,5},{11,2},{16,1},{21,2},{26,5},{31,9}},
        {{6,15},{9,12},{12,10},{16,9},{20,10},{23,12},{26,15}},
        {{11,21},{12,19},{14,17},{16,16},{18,17},{20,19},{21,21}}
    };
    lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);
    d.width=2;d.color=lv_color_hex(color);d.round_start=true;d.round_end=true;
    for(unsigned r=0;r<3;r++)for(unsigned j=0;j<6;j++){
        d.p1=(lv_point_precise_t){a.x1+xy[r][j][0],a.y1+xy[r][j][1]};
        d.p2=(lv_point_precise_t){a.x1+xy[r][j+1][0],a.y1+xy[r][j+1][1]};
        lv_draw_line(layer,&d);
    }
    d.width=4;d.p1=(lv_point_precise_t){a.x1+16,a.y1+25};d.p2=d.p1;d.p2.x++;
    lv_draw_line(layer,&d);
    if(state==DON_WIFI_OFF){
        d.width=3;d.p1=(lv_point_precise_t){a.x1+5,a.y1+3};
        d.p2=(lv_point_precise_t){a.x1+27,a.y1+25};lv_draw_line(layer,&d);
    }
}
static void clock_update(void)
{
    if(!battery_line)return;
    char t[32];
    const bool valid=don_clock_hhmm(time(NULL),t);
    if(clock_line&&strcmp(lv_label_get_text(clock_line),t))lv_label_set_text(clock_line,t);
    if(home_date){
        struct tm here={0};time_t utc=time(NULL);
        static const char *days[]={"DOM","LUN","MAR","MIE","JUE","VIE","SAB"};
        static const char *months[]={"ENE","FEB","MAR","ABR","MAY","JUN","JUL","AGO","SEP","OCT","NOV","DIC"};
        if(valid&&localtime_r(&utc,&here)&&here.tm_wday>=0&&here.tm_wday<=6&&here.tm_mon>=0&&here.tm_mon<=11)
            snprintf(t,sizeof(t),"%s  %02d %s",days[here.tm_wday],here.tm_mday,months[here.tm_mon]);
        else t[0]=0;
        if(strcmp(lv_label_get_text(home_date),t))lv_label_set_text(home_date,t);
    }
    if(home_clock_hint){
        if(valid)lv_obj_add_flag(home_clock_hint,LV_OBJ_FLAG_HIDDEN);
        else lv_obj_remove_flag(home_clock_hint,LV_OBJ_FLAG_HIDDEN);
    }
    int charge=don_battery_percent();
    if(charge>=0&&charge<=100)snprintf(t,sizeof(t),LV_SYMBOL_BATTERY_FULL "  %d%%",charge);
    else snprintf(t,sizeof(t),LV_SYMBOL_BATTERY_EMPTY "  --%%");
    if(strcmp(lv_label_get_text(battery_line),t))lv_label_set_text(battery_line,t);
    if(!wifi_mark)return;
    uintptr_t wifi=(uintptr_t)don_wifi_state()+1u;
    if((uintptr_t)lv_obj_get_user_data(wifi_mark)!=wifi){
        lv_obj_set_user_data(wifi_mark,(void *)wifi);lv_obj_invalidate(wifi_mark);
    }
}
static bool swipe_target(Page from,don_swipe_direction_t dir,Page *to,bool *mine)
{
    *mine=mine_only;
    if(from==HOME){
        if(dir==DON_SWIPE_LEFT||dir==DON_SWIPE_RIGHT){*mine=dir==DON_SWIPE_LEFT;*to=TASKS_VIEW;return true;}
        if(dir==DON_SWIPE_UP){*to=SETTINGS;return true;}
        if(dir==DON_SWIPE_DOWN){*to=OUTBOX;return true;}
    }
    if((from==TASKS_VIEW||from==TASK_EDIT)&&dir==(mine_only?DON_SWIPE_RIGHT:DON_SWIPE_LEFT)){
        *to=from==TASK_EDIT?TASKS_VIEW:list_return;return true;
    }
    if(from==SETTINGS&&dir==DON_SWIPE_DOWN){*to=last_page;return true;}
    if((from==ALARM_SETTINGS||(from==REMINDER_VIEW&&!test_reminder))&&dir==DON_SWIPE_RIGHT){
        *to=TASKS_VIEW;*mine=true;return true;
    }
    if(dir!=DON_SWIPE_UP)return false;
    switch(from){
        case SETTINGS:*to=last_page;break;
        case OUTBOX:case DON_MENU:case DONE:*to=HOME;break;
        case EXTRA_MENU:*to=DON_MENU;break;
        case TOOLS:*to=tools_return;break;
        case STOPWATCH:case COUNTDOWN:*to=extra_return;break;
        case QR_TOOLS:case WHIP:case BOOK_LIBRARY:case PC_VIEW:*to=TOOLS;break;
        case PC_EXCEL:*to=PC_VIEW;break;
        case STORY_MENU:case BOOK_PAGE:*to=BOOK_LIBRARY;break;
        case EFFECT_DETAIL:*to=WHIP;break;
        case STORY_PLAY:*to=STORY_MENU;break;
        case MANDO:*to=mando_return;break;
        case MANDO_TOOLS:*to=MANDO;break;
        case MANDO_SLIDES:case MANDO_PAD:*to=MANDO_TOOLS;break;
        case QR_SETUP:*to=QR_TOOLS;break;
        case QR_SHOW:*to=QR_SETUP;break;
        case WIFI_SCAN:*to=wifi_return;break;
        case HARDWARE_TEST:*to=SETTINGS;break;
        case TASK_AUDIO:*to=TASK_EDIT;break;
        case MOTION_TEST:case SCREEN_TEST:*to=HARDWARE_TEST;break;
        case SOUND_SETTINGS:*to=sound_return;break;
        case SHEETS_TEST:case DIAGNOSTIC:*to=SETTINGS;break;
        case MIC_TEST:*to=mic_return;break;
        case WIFI_SETUP:*to=WIFI_SCAN;break;
        case WORK_AGENDA:*to=agenda_return;break;
        case FOCUS_VIEW:case FOCUS_NOTICE:*to=focus_return;break;
        case ALARM_SETTINGS:case TASK_EDIT:*to=TASKS_VIEW;break;
        case TASK_TEXT:*to=TASK_EDIT;break;
        case ALARM_HOURS:*to=ALARM_SETTINGS;break;
        case ALARM_DAYS:*to=ALARM_HOURS;break;
        case REMINDER_VIEW:*to=test_reminder?ALARM_SETTINGS:reminder_return;break;
        case FIELD_EDIT:*to=field_return;break;
        case DISCARD_DRAFT:*to=REVIEW;break;
        case NAME:if(dict_in_flight())return false;*to=HOME;break;
        case DESCRIPTION:*to=NAME;break;
        case PRIORITY:*to=DESCRIPTION;break;
        case OWNER:*to=PRIORITY;break;
        case REVIEW:*to=submitted?HOME:OWNER;break;
        default:return false;
    }
    return *to!=from;
}
static bool swipe_current(don_swipe_direction_t dir,Page *to,bool *mine)
{
    if(drag_page==MANDO_PAD&&drag.start_y>=140&&drag.start_y<=368&&drag.start_x>=31&&drag.start_x<=378)return false;
    if(dir==DON_SWIPE_UP&&drag_page==TASK_EDIT&&drag.start_x>=32&&drag.start_x<=378&&
       drag.start_y>=109&&drag.start_y<=285)return false;
    if(dir==DON_SWIPE_UP&&drag_page==FIELD_EDIT&&drag.start_y>=106&&drag.start_y<448)return false;
    if(dir==DON_SWIPE_UP&&drag_page==TASKS_VIEW&&drag.start_y>104)return false;
    if(dir==DON_SWIPE_UP&&drag_page==TASKS_VIEW){*to=list_return;*mine=mine_only;return true;}
    return swipe_target(drag_page,dir,to,mine);
}
static void swipe_commit(Page to,bool mine)
{
    if(to==page)return;
    if(page==HOME&&to==SETTINGS)last_page=HOME;
    if(page==MIC_TEST)mic_discard();
    tool_leave(to);
    if(page==WIFI_SETUP&&to!=FIELD_EDIT)memset(wifi_pass,0,sizeof(wifi_pass));
    if(page==REMINDER_VIEW&&test_reminder)test_reminder=false;
    if(to==TASKS_VIEW){if(page==HOME){list_position=0;list_return=HOME;}mine_only=mine;don_sync_hint();}
    const bool saved_retry=page==REVIEW&&submitted&&to==HOME;
    page=to;
    note(saved_retry?"Reintento cancelado. Se conserva la tarea.":"");
}
static void gesture(lv_event_t *e)
{
    (void)e;
    if(busy||(page==MANDO_PAD&&drag.start_y>=140&&drag.start_y<=368&&drag.start_x>=31&&drag.start_x<=378))return;
    lv_indev_t *in=lv_indev_active();if(!in)return;
    lv_dir_t dir=lv_indev_get_gesture_dir(in);
    don_swipe_direction_t way=dir==LV_DIR_LEFT?DON_SWIPE_LEFT:dir==LV_DIR_RIGHT?DON_SWIPE_RIGHT:
                               dir==LV_DIR_TOP?DON_SWIPE_UP:dir==LV_DIR_BOTTOM?DON_SWIPE_DOWN:DON_SWIPE_NONE;
    Page to;bool mine;
    if(swipe_target(page,way,&to,&mine)){lv_indev_wait_release(in);swipe_commit(to,mine);draw();}
}
static bool wake_display(uint32_t now)
{
    screen_idle.last_activity=now;
    if(!screen_idle.panel_off)return true;
    if(!don_display_set_awake(true))return false;
    screen_idle.panel_off=false;
    if(frame_timer){lv_timer_set_period(frame_timer,25);lv_timer_ready(frame_timer);}
    tools_screen_power(false);
    return true;
}
static void read_touch(lv_indev_t *indev,lv_indev_data_t *data)
{
    touch_driver_read(indev,data);
    bool wake=false;
    const uint32_t now=lv_tick_get();
    if(don_idle_filter_touch(&screen_idle,data->state==LV_INDEV_STATE_PRESSED,now,&wake)){
        if(wake)(void)wake_display(now);
        data->state=LV_INDEV_STATE_RELEASED;
        data->continue_reading=false;
        return;
    }
    if(data->state==LV_INDEV_STATE_PRESSED){
        if(!touch_down){
            touch_down=true;swipe_claim=slide_settling;drag_page=page;
            don_swipe_drag_cancel(&drag);
            if(!busy&&!slide_settling)don_swipe_drag_begin(&drag,data->point.x,data->point.y);
        }
        sample_x=data->point.x;sample_y=data->point.y;
        don_swipe_drag_update(&drag,sample_x,sample_y);
        Page to;bool mine;
        don_swipe_direction_t way=drag.axis==DON_SWIPE_AXIS_HORIZONTAL?
            (drag.dx<0?DON_SWIPE_LEFT:DON_SWIPE_RIGHT):
            drag.axis==DON_SWIPE_AXIS_VERTICAL?(drag.dy<0?DON_SWIPE_UP:DON_SWIPE_DOWN):DON_SWIPE_NONE;
        if(way!=DON_SWIPE_NONE&&swipe_current(way,&to,&mine)){
            swipe_claim=true;avatar_pending=false;
        }
    } else if(touch_down) {
        touch_down=false;
        released_direction=don_swipe_drag_end(&drag,sample_x,sample_y);
        slide_released=swipe_claim&&!slide_settling;
    }
}
static void set_slide(void *unused,int32_t position)
{
    (void)unused;
    int x=preview_axis==1?position:0,y=preview_axis==2?position:0;
    lv_obj_set_pos(screen,x,y);
    if(swipe_preview)lv_obj_set_pos(swipe_preview,x-preview_sign*(preview_axis==1?410:0),
                                                y-preview_sign*(preview_axis==2?502:0));
}
static void drop_preview(void)
{
    if(swipe_preview){lv_obj_delete(swipe_preview);swipe_preview=NULL;}
}
static void preview_noop(lv_event_t *e){(void)e;}
#include "don_shell_ui.inc"
static void put_preview(Page to,bool mine,int axis,int sign)
{
    if(swipe_preview&&preview_page==to&&preview_axis==axis&&preview_sign==sign&&preview_mine==mine)return;
    drop_preview();
    preview_page=to;preview_axis=axis;preview_sign=sign;preview_mine=mine;
    swipe_preview=block(root_screen,0,0,410,502,DON_BG,0);
    lv_obj_remove_flag(swipe_preview,LV_OBJ_FLAG_GESTURE_BUBBLE);
    block(swipe_preview,42,53,326,1,DON_EDGE,0);
    if(to!=HOME&&clock_line)text(swipe_preview,lv_label_get_text(clock_line),&lv_font_montserrat_18,ink,168,26,74);
    if(battery_line){
        lv_obj_t *level=text(swipe_preview,lv_label_get_text(battery_line),&lv_font_montserrat_16,ink,40,27,130);
        lv_obj_set_style_text_align(level,LV_TEXT_ALIGN_LEFT,0);
    }
    lv_obj_t *status_pill=NULL,*status_text=NULL;
    if(to==TASKS_VIEW){
        don_tasks_view_t p={.sync_background=&status_pill,.sync_text=&status_text,.mode=0,.mine=mine,.available=sync_state.available,.focus_today=focus_today,
            .items=mine?daily_preview:local_tasks?local_tasks->all:NULL,
            .count=mine?don_cache_today(local_tasks,focus_today,daily_preview):local_tasks?local_tasks->all_n:0};
        (void)don_tasks_render(swipe_preview,&p,preview_noop);
        if(status_pill&&status_text){
            lv_obj_set_style_bg_color(status_pill,lv_color_hex(DON_SURFACE),0);
            if(sync_badge_text)lv_label_set_text(status_text,lv_label_get_text(sync_badge_text));
            else if(p.available)lv_label_set_text(status_text,"Copia local");
        }
    } else if(to==HOME){
        (void)don_home_face(swipe_preview,clock_line?lv_label_get_text(clock_line):"--:--",NULL);
        lv_obj_t *button_shell=block(swipe_preview,42,357,326,57,DON_ACCENT,18);
        text(button_shell,LV_SYMBOL_PLUS "  Nueva tarea",&lv_font_montserrat_22,DON_INK,0,15,326);
    } else {
        const char *name=to==SETTINGS?"Ajustes":to==OUTBOX?"Cola de Sheets":to==DON_MENU?"Don":
                         to==WORK_AGENDA?"Proximos eventos":to==FOCUS_VIEW?"Prioridades de hoy":
                         to==FOCUS_NOTICE?"Aviso de revision":to==ALARM_SETTINGS?"Alertas":to==ALARM_HOURS?"Horario laboral":
                         to==WIFI_SETUP?"Wi-Fi":to==WIFI_SCAN?"Redes Wi-Fi":to==TOOLS?"Herramientas":
                         to==QR_TOOLS?"Mi QR":to==QR_SETUP?"Configurar QR":to==HARDWARE_TEST?"Pruebas del reloj":
                         to==TASK_EDIT?"Detalle de tarea":to==REVIEW?"Revisar tarea":to==OWNER?"Responsable":
                         to==PRIORITY?"Prioridad":to==DESCRIPTION?"Descripcion":to==NAME?"Nombre":"Volver";
        text(swipe_preview,name,&lv_font_montserrat_32,ink,30,66,350);
        if(to==SETTINGS){
            /* Same layout as the live screen; make every preview child inert. */
            lv_obj_t *current_screen=screen;
            screen=swipe_preview;
            shell_settings(brightness_step,idle_seconds,mic_enabled);
            screen=current_screen;
            for(uint32_t i=0;i<lv_obj_get_child_count(swipe_preview);i++)
                lv_obj_remove_flag(lv_obj_get_child(swipe_preview,i),LV_OBJ_FLAG_CLICKABLE);
        }
    }
}
static void slide_finished(lv_anim_t *unused)
{
    (void)unused;
    slide_settling=false;drop_preview();lv_obj_set_pos(screen,0,0);
    swipe_commit(slide_destination,slide_mine);
    render();
}
static bool drag_tick(void)
{
    if(!touch_driver_read||!screen)return false;
    if(slide_settling)return true;
    if(!swipe_claim)return false;
    if(drag.active&&drag_page==page){
        bool horizontal=drag.axis==DON_SWIPE_AXIS_HORIZONTAL;
        int pos=horizontal?drag.dx:drag.dy;
        const int limit=horizontal?410:502;
        if(pos>limit)pos=limit;
        if(pos<-limit)pos=-limit;
        don_swipe_direction_t way=horizontal?(pos<0?DON_SWIPE_LEFT:DON_SWIPE_RIGHT):
                                              (pos<0?DON_SWIPE_UP:DON_SWIPE_DOWN);
        Page to;bool mine;
        if(pos&&swipe_current(way,&to,&mine)){
            put_preview(to,mine,horizontal?1:2,pos<0?-1:1);
            set_slide(NULL,pos);
        } else {drop_preview();lv_obj_set_pos(screen,0,0);}
        return true;
    }
    if(!slide_released)return false;
    slide_released=false;
    const bool horizontal=drag.axis==DON_SWIPE_AXIS_HORIZONTAL;
    int pos=horizontal?drag.dx:drag.dy;
    const int length=horizontal?410:502;
    if(pos>length)pos=length;
    if(pos<-length)pos=-length;
    Page to=page;bool mine=mine_only;
    bool commit=drag_page==page&&swipe_current(released_direction,&to,&mine);
    if(commit)put_preview(to,mine,horizontal?1:2,pos<0?-1:1);
    if(!swipe_preview){if(commit){slide_destination=to;slide_mine=mine;slide_finished(NULL);}return false;}
    slide_destination=commit?to:page;slide_mine=mine;
    slide_settling=true;
    lv_anim_t a;lv_anim_init(&a);lv_anim_set_var(&a,screen);
    lv_anim_set_exec_cb(&a,set_slide);lv_anim_set_values(&a,pos,commit?(pos<0?-length:length):0);
    lv_anim_set_duration(&a,commit?145:115);lv_anim_set_path_cb(&a,lv_anim_path_ease_out);
    lv_anim_set_completed_cb(&a,slide_finished);lv_anim_start(&a);
    return true;
}
static void pointer_list(lv_event_t *e)
{
    lv_indev_t *pointer=lv_indev_active();
    if(!pointer)return;
    if(lv_event_get_code(e)==LV_EVENT_PRESSED) {
        pull_cancel_click=false;
        pull_tracking=page==TASKS_VIEW&&task_scroll&&lv_obj_get_scroll_y(task_scroll)<=2;
        if(pull_tracking)lv_indev_get_point(pointer,&pull_origin);
        return;
    }
    if(!pull_tracking||page!=TASKS_VIEW||swipe_claim)return;
    pull_tracking=false;
    lv_point_t end;
    lv_indev_get_point(pointer,&end);
    if(!don_pull_refresh(pull_origin.x,pull_origin.y,end.x,end.y,true))return;
    pull_cancel_click=true;
    don_sync_read_state(&badge_state);
    pull_original=badge_state.completed;
    pull_wait=don_online();
    pull_started=lv_tick_get();
    if(!badge_state.working)don_sync_force();
    update_sync_badge();
}
static void set_qr_brightness(void){bsp_display_brightness_set(78);}

static void entry_skin(lv_obj_t *field)
{
    lv_obj_set_style_bg_color(field,lv_color_hex(DON_SURFACE),0);
    lv_obj_set_style_text_color(field,lv_color_hex(DON_TEXT),0);
    lv_obj_set_style_border_color(field,lv_color_hex(DON_EDGE),0);
    lv_obj_set_style_text_color(field,lv_color_hex(DON_MUTED),LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_border_color(field,lv_color_hex(DON_ACCENT),LV_PART_CURSOR);
}

static void draw(void) { redraw_pending=true; }
static void render_tick(lv_timer_t *unused)
{
    (void)unused;
    // An interrupt-driven controller may not emit a separate release interrupt.
    // Poll only during the suppressed wake contact, never during ordinary idle.
    if(screen_idle.ignore_contact&&wake_touch_device)lv_indev_read(wake_touch_device);
    unsigned cursor=atomic_load_explicit(&wave_cursor,memory_order_acquire);
    if(voice_meter&&cursor!=wave_drawn){wave_drawn=cursor;lv_obj_invalidate(voice_meter);}
    if(drag_tick())return;
    motion_tick();
    if(avatar_pending&&page==HOME&&lv_tick_elaps(avatar_tapped)>320&&!touch_down){
        avatar_pending=false;
        if(avatar_taps>=2){page=DON_MENU;note("");draw();}
        avatar_taps=0;
    }
    if(page!=HOME){avatar_pending=false;avatar_taps=0;}
    if(redraw_pending&&!screen_idle.panel_off)render();
}

static bool sleep_display(void)
{
    if(!don_display_set_awake(false))return false;
    screen_idle.panel_off=true;
    tools_screen_power(true);
    motion_tick(); // sleep the IMU immediately if it was in use
    if(frame_timer)lv_timer_set_period(frame_timer,175);
    return true;
}
static void screen_idle_tick(uint32_t now)
{
    // If the touch-driver hook is unavailable, never leave the panel off.
    if(!touch_driver_read)return;
    if(display_alert_pending&&page!=CLOCK_ONLY){
        if(wake_display(now))display_alert_pending=false;
        return;
    }
    // Don't let a held touch finish a gesture after the panel goes dark.
    if(!touch_down&&!slide_settling&&don_take_power_toggle()){
        if(screen_idle.panel_off)(void)wake_display(now);
        else {
            screen_idle.last_activity=now;
            if(sleep_display()){
                if(busy&&(active_job==MIC_CHECK||active_job==MIC_LISTEN_JOB))atomic_store(&voice_cancel,true);
                else if(page==MIC_TEST){mic_discard();note("");draw();}
            }
        }
        return;
    }
    const bool hold=touch_down||slide_settling||avatar_pending||screen_idle.ignore_contact||
                    (busy&&(active_job==CAPTURE||active_job==MIC_CHECK||active_job==MIC_LISTEN_JOB))||atomic_load(&media_running)||media_needs_imu()||don_usb_voice_active()||page==QR_SHOW||pc_view_active()||
                    (page==MANDO&&(don_mando_state()==DON_MANDO_ADVERTISING||don_mando_state()==DON_MANDO_CONNECTING));
    if(don_idle_due(&screen_idle,now,page==CLOCK_ONLY?15u:idle_seconds,hold)){
        if(!sleep_display())screen_idle.last_activity=now;
    }
}
static void *don_json_malloc(size_t n)
{
    void *m=heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!m&&n<512&&don_internal_free()>24576)m=malloc(n);
    return m;
}
static void focus_preferences(bool write)
{
    if(!nvs_ready)return;
    nvs_handle_t h;
    if(nvs_open("don_prefs",write?NVS_READWRITE:NVS_READONLY,&h)!=ESP_OK)return;
    if(write){
        nvs_set_i64(h,"focus_hour",focus_last_hour);
        nvs_set_str(h,"focus_choice",last_focus_choice);nvs_commit(h);
    }else{
        nvs_get_i64(h,"focus_hour",&focus_last_hour);
        size_t n=sizeof(last_focus_choice);
        if(nvs_get_str(h,"focus_choice",last_focus_choice,&n)!=ESP_OK)last_focus_choice[0]=0;
    }
    nvs_close(h);
}
static void focus_choice_remember(void)
{
    if(!focus_today[0]||!strcmp(focus_today,last_focus_choice))return;
    memcpy(last_focus_choice,focus_today,sizeof(last_focus_choice));focus_preferences(true);
}
static bool focus_eligible(const don_task_item_t *source,don_task_item_t *target)
{
    *target=*source;don_outbox_pending_values(target);
    return don_focus_eligible(target->owner,target->state);
}
static void focus_render(void)
{
    const uint32_t violet=0xBDABFF,amethyst=0x282044,gold=0xFFDE57;
    if(page==FOCUS_NOTICE){
        bool test=focus_demo_armed||focus_demo_notice;
        unsigned elapsed=lv_tick_elaps(focus_demo_at);
        char wait[54];
        if(focus_demo_armed)snprintf(wait,sizeof(wait),"Sale en %u s",(5000u-(elapsed<5000u?elapsed:5000u)+999u)/1000u);
        lv_obj_t *c=block(screen,30,90,350,223,amethyst,20);
        text(c,test?"PRUEBA LOCAL":"RECORDATORIO DE REVISION",&lv_font_montserrat_16,violet,9,21,332);
        text(c,focus_demo_armed?"En breve veras el aviso":test?"Asi se ve tu aviso":"Elige tus prioridades",&lv_font_montserrat_24,ink,9,64,332);
        text(c,focus_demo_armed?wait:"Empieza por una. Puedes elegir hasta cinco.",
             &lv_font_montserrat_18,soft,16,132,318);
        if(focus_demo_notice)
            text(c,focus_demo_audio==1?"Tono enviado al altavoz":focus_demo_audio==2?"Sonido apagado en Ajustes":
                   focus_demo_audio<0?"No se pudo reproducir el tono":"Probando el tono de revision...",
                 &lv_font_montserrat_16,violet,8,177,334);
        if(focus_demo_armed)ui_button("Cancelar prueba",FOCUS_DEMO_CANCEL,42,385,326,54,UI_SECONDARY);
        else if(test)ui_button("Entendido",FOCUS_ACK,42,385,326,54,UI_MAIN);
        else{
            ui_button("Elegir ahora",FOCUS_OPEN,42,351,326,55,UI_MAIN);
            ui_button("Mas tarde",FOCUS_ACK,42,417,326,48,UI_SECONDARY);
        }
        return;
    }
    lv_obj_t *focus_title=text(screen,"Prioridades de hoy",&lv_font_montserrat_24,ink,34,66,342);
    lv_obj_set_style_text_align(focus_title,LV_TEXT_ALIGN_LEFT,0);
    focus_row_n=0;focus_selection_bits=0;unsigned seen=0,count=0;
    DON_PSRAM_BSS static don_task_item_t v;
    const unsigned total=local_tasks?local_tasks->all_n:0;
    const unsigned focused=local_tasks?local_tasks->focus_n:0;
    for(unsigned pass=0;pass<2;pass++)for(unsigned i=0;i<focused+total;i++){
        bool cached_focus=i<focused;
        const don_task_item_t *candidate=cached_focus?&local_tasks->focus[i]:&local_tasks->all[i-focused];
        if(!cached_focus){
            bool duplicate=false;
            for(unsigned f=0;f<focused;f++)if(!strcmp(local_tasks->focus[f].id,candidate->id)){duplicate=true;break;}
            if(duplicate)continue;
        }
        if(!focus_eligible(candidate,&v))continue;
        bool selected=don_focus_marked(v.focus_date,focus_today);
        if((pass==0)!=selected)continue;
        if(selected)++count;
        if(seen++/5!=focus_page)continue;
        unsigned row=focus_row_n++;
        memcpy(focus_rows[row],v.id,sizeof(v.id));
        if(selected)focus_selection_bits|=1u<<row;
        lv_obj_t *b=ui_button(NULL,(Action)(FOCUS_ON_ROW+row),32,145+(int)row*49,346,43,UI_SECONDARY);
        if(selected){
            lv_obj_set_style_border_width(b,2,0);
            lv_obj_set_style_border_color(b,lv_color_hex(gold),0);
        }
        text(b,selected?LV_SYMBOL_OK:LV_SYMBOL_PLUS,&lv_font_montserrat_16,selected?gold:soft,5,10,24);
        char display[140];don_screen_text(display,sizeof(display),v.name);
        lv_obj_t *name=text(b,display,&lv_font_montserrat_16,ink,34,10,302);
        lv_obj_set_style_text_align(name,LV_TEXT_ALIGN_LEFT,0);
        lv_obj_set_height(name,22);lv_label_set_long_mode(name,LV_LABEL_LONG_DOT);
    }
    focus_prev_count=count;
    if(!focus_row_n&&focus_page){--focus_page;draw();return;}
    char selected_text[96];
    snprintf(selected_text,sizeof(selected_text),"%u de 5 seleccionadas%s",count,don_online()?"":"  |  Sin Wi-Fi");
    text(screen,selected_text,&lv_font_montserrat_16,gold,30,110,350);
    if(!focus_today[0])text(screen,"Conecta Wi-Fi una vez para ajustar la hora.",&lv_font_montserrat_16,DON_WARN,30,396,350);
    else if(focus_note[0])text(screen,focus_note,&lv_font_montserrat_16,soft,30,396,350);
    else if(!focus_row_n)text(screen,"No hay tareas activas asignadas a ti.",&lv_font_montserrat_18,soft,30,215,350);
    if(focus_page)ui_button(LV_SYMBOL_LEFT,FOCUS_PREV,31,439,76,45,UI_SECONDARY);
    ui_button("Volver",BACK,116,439,180,45,UI_SECONDARY);
    if(seen>(focus_page+1)*5)ui_button(LV_SYMBOL_RIGHT,FOCUS_NEXT,304,439,76,45,UI_SECONDARY);
}
static void focus_notice_tick(void)
{
    const uint32_t ticks=lv_tick_get();
    static bool deferred=false;
    bool repaint=deferred;
    if(focus_demo_armed&&lv_tick_elaps(focus_demo_at)>=5000u){
        focus_demo_armed=false;focus_demo_notice=true;focus_demo_open=true;display_alert_pending=true;repaint=true;
    }else if(focus_demo_armed&&page==FOCUS_NOTICE){
        const uint32_t elapsed=lv_tick_elaps(focus_demo_at)/1000u;
        if(elapsed!=focus_demo_displayed){focus_demo_displayed=elapsed;repaint=true;}
    }
    if(focus_demo_open&&focus_demo_audio==0){
        if(!sound_enabled||!sound_volume){focus_demo_audio=2;repaint=true;}
        else if(!busy&&!atomic_load(&media_running)&&atomic_load(&focus_test_tone)==0){
            const Job demo={.kind=TONE_REVIEW_TEST,.volume=sound_volume};
            atomic_store(&focus_test_tone,3);
            if(xQueueSend(jobs,&demo,0)!=pdPASS)atomic_store(&focus_test_tone,0);
        }else if(atomic_load(&focus_test_tone)==1||atomic_load(&focus_test_tone)==-1){
            focus_demo_audio=atomic_load(&focus_test_tone);focus_demo_open=false;repaint=true;
            atomic_store(&focus_test_tone,0);
        }
    }
    if(focus_tone_pending&&!busy&&!atomic_load(&media_running)){
        if(!sound_enabled||!sound_volume)focus_tone_pending=false;
        else{
            const Job notice={.kind=TONE_REVIEW,.volume=sound_volume};
            if(xQueueSend(jobs,&notice,0)==pdPASS)focus_tone_pending=false;
        }
    }
    if(lv_tick_elaps(focus_tick_at)>=1000u||!focus_today[0]){
        focus_tick_at=ticks;
        time_t utc=time(NULL);
        struct tm local={0};
        if(utc>=1700000000&&localtime_r(&utc,&local)){
            char day[11]="";
            if(strftime(day,sizeof(day),"%Y-%m-%d",&local)&&strcmp(day,focus_today)){
                memcpy(focus_today,day,sizeof(focus_today));focus_wakeup=false;
                alert_active=false;remind_after=0;list_needs_draw=true;repaint=true;
            }
            const bool already=don_focus_marked(last_focus_choice,focus_today)||next_alarm()!=NULL;
            const int64_t hour=don_focus_hour(&reminder_config,&local);
            if(already&&focus_wakeup){focus_wakeup=false;repaint=true;}
            if(reminders_enabled&&!already&&hour&&hour>focus_last_hour&&!busy&&
               page!=FOCUS_VIEW&&page!=FOCUS_NOTICE&&!focus_demo_notice){
                focus_last_hour=hour;focus_preferences(true);focus_wakeup=true;focus_tone_pending=true;display_alert_pending=true;
                if(page==HOME&&!touch_down&&!slide_settling){focus_return=HOME;page=FOCUS_NOTICE;}
                repaint=true;
            }
        }
    }
    deferred=repaint&&touch_down&&(page==HOME||page==FOCUS_NOTICE||page==FOCUS_VIEW);
    if(repaint&&(page==HOME||page==FOCUS_NOTICE||page==FOCUS_VIEW)&&!touch_down&&!slide_settling)draw();
}
static void agenda_labels(uint32_t now)
{
    const unsigned sec=(don_agenda_remaining_ms(&agenda,now)+999u)/1000u;
    char line[48];
    if(agenda_countdown){
        if(agenda.stage==DON_AGENDA_ARMED){
            const unsigned warning=sec>1800u?sec-1800u:0;
            snprintf(line,sizeof(line),"Aviso de prueba en %02u:%02u",warning/60u,warning%60u);
        }else snprintf(line,sizeof(line),"Empieza en %02u:%02u",sec/60u,sec%60u);
        if(strcmp(line,lv_label_get_text(agenda_countdown)))lv_label_set_text(agenda_countdown,line);
    }
    if(agenda_headline){
        const unsigned min=(sec+59u)/60u;
        if(sec<=60)snprintf(line,sizeof(line),"Reunion en menos de 1 min");
        else snprintf(line,sizeof(line),"Reunion en %u min",min);
        if(strcmp(line,lv_label_get_text(agenda_headline)))lv_label_set_text(agenda_headline,line);
    }
}
#include "don_tools_ui.inc"

static void clock_hold_exit(lv_event_t *e)
{
    (void)e;
    if(page==CLOCK_ONLY)clock_toggle_pending=true;
}
static void render(void)
{
    redraw_pending=false;
    agenda_drawn=agenda.stage;
    agenda_countdown=NULL;agenda_headline=NULL;
    timer_label=NULL;motion_label=NULL;remote_label=NULL;voice_status=NULL;home_clock_hint=NULL;home_date=NULL;
    previous.last_view=(uint32_t)page;
    edit_keys=NULL;entry=NULL;
    voice_label=NULL; voice_meter=NULL; voice_detail=NULL;
    task_scroll=NULL;sync_badge_background=NULL;sync_badge_text=NULL;
    lv_obj_clean(screen);
    const bool sello=page==BOOK_LIBRARY||page==BOOK_PAGE;
    lv_obj_set_style_bg_color(screen,lv_color_hex(page==CLOCK_ONLY?0x05090B:sello?DON_BOOK_BG:DON_BG),0);
    battery_line=text(screen,"",&lv_font_montserrat_16,ink,40,27,130);
    if(page==CLOCK_ONLY){
        lv_obj_set_style_text_align(battery_line,LV_TEXT_ALIGN_LEFT,0);
        clock_line=text(screen,"",&lv_font_montserrat_48,ink,35,197,340);
        lv_obj_add_flag(clock_line,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(clock_line,clock_hold_exit,LV_EVENT_LONG_PRESSED,NULL);
        if(boot_key_available)text(screen,"BOOT para volver",&lv_font_montserrat_16,soft,35,267,340);
        else ui_button("Volver a Don",CLOCK_ONLY_TOGGLE,78,320,254,56,UI_SECONDARY);
        wifi_mark=NULL;
        clock_update();
        return;
    }
    lv_obj_set_style_text_align(battery_line,LV_TEXT_ALIGN_LEFT,0);
    clock_line=page==HOME?NULL:text(screen,"",&lv_font_montserrat_18,ink,168,26,74);
    wifi_mark=(page==PC_VIEW||page==PC_EXCEL)?NULL:lv_obj_create(screen);
    if(wifi_mark){
    lv_obj_remove_style_all(wifi_mark);lv_obj_set_pos(wifi_mark,342,24);lv_obj_set_size(wifi_mark,33,29);
    lv_obj_remove_flag(wifi_mark,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(wifi_mark,wifi_draw,LV_EVENT_DRAW_MAIN,NULL);
    }
    
    if(page!=HOME)block(screen,34,53,342,1,sello?DON_BOOK_EDGE:DON_EDGE,0);
    if(page!=HOME)clock_update();
    if(tools_render())return;
    if(page==TASKS_VIEW||page==TASK_EDIT||page==REMINDER_VIEW) {
        if(page==TASKS_VIEW&&mine_only)daily_list_n=don_cache_today(local_tasks,focus_today,daily_list);
        don_tasks_view_t view={.mode=page==TASKS_VIEW?0:page==TASK_EDIT?1:test_reminder?3:2,
            .items=mine_only?daily_list:local_tasks?local_tasks->all:NULL,
            .count=mine_only?daily_list_n:local_tasks?local_tasks->all_n:0,
            .mine=mine_only,.available=sync_state.available,.more=!mine_only&&local_tasks&&local_tasks->more,.alert_active=alert_active,
            .sync_background=&sync_badge_background,.sync_text=&sync_badge_text,.focus_today=focus_today,
            .busy=busy,.status=status,.selected=&editing_task};
        task_scroll=don_tasks_render(screen,&view,event);
        if(page==TASK_EDIT&&!busy)ui_button(LV_SYMBOL_VOLUME_MAX " Leer",OPEN_TASK_AUDIO,96,419,111,51,UI_SECONDARY);
        if(page==TASKS_VIEW){don_sync_read_state(&badge_state);update_sync_badge();}
        if(task_scroll&&list_position) {
            lv_obj_update_layout(task_scroll);
            lv_obj_scroll_to_y(task_scroll,list_position,LV_ANIM_OFF);
        }
        return;
    }
    if(page==HOME) {
        char hhmm[6];
        (void)don_clock_hhmm(time(NULL),hhmm);
        clock_line=don_home_face(screen,hhmm,avatar_touch);
        home_date=text(screen,"",&lv_font_montserrat_16,DON_MUTED,35,96,240);
        lv_obj_set_style_text_align(home_date,LV_TEXT_ALIGN_LEFT,0);
        lv_obj_set_style_text_letter_space(home_date,2,0);
        home_clock_hint=text(screen,"Sin hora. Conecta Wi-Fi.",
                             &lv_font_montserrat_16,DON_WARN,35,232,226);
        lv_obj_set_style_text_align(home_clock_hint,LV_TEXT_ALIGN_LEFT,0);
        clock_update();
        const char *alert=NULL;
        Action alert_action=FOCUS_ACK;
        if(focus_wakeup||focus_demo_notice||alert_active)
            alert=focus_demo_notice?"Prueba de aviso":focus_wakeup?"Elige tus prioridades":"Revisa tu prioridad";
        else if(agenda.stage==DON_AGENDA_NOTICE){alert="Aviso de calendario";alert_action=MENU_WORK;}
        else if(timer_notice){alert="Tiempo cumplido";alert_action=OPEN_COUNTDOWN;}
        shell_home(busy,don_has_config()||don_sheets_configured(),submitted,outbox.count,status,alert,alert_action,countdown.running);
        return;
    }
    if(page==FOCUS_VIEW||page==FOCUS_NOTICE){focus_render();return;}
    const char *title="";
    switch(page) {
        case NAME:title="Nombre";break;
        case DESCRIPTION:title="Descripcion";break;
        case PRIORITY:title="Prioridad";break;
        case OWNER:title="Responsable";break;
        case REVIEW:title="Revisar tarea";break;
        case DONE:title=don_sheets_configured()?"Tarea guardada":"Prueba terminada";break;
        case SETTINGS:title="Ajustes";break;
        case SOUND_SETTINGS:title="Sonido";break;
        case MIC_TEST:title="Probar microfono";break;
        case ALARM_SETTINGS:title="Alertas";break;
        case ALARM_HOURS:title="Horario laboral";break;
        case ALARM_DAYS:title="Dias de trabajo";break;
        case OUTBOX:title="Cola de Sheets";break;
        case SHEETS_TEST:title="Probar Sheets";break;
        case DIAGNOSTIC:title="Diagnostico";break;
        case DON_MENU:title="Menu de Don";break;
        case WORK_AGENDA:title="Proximos eventos";break;
        case WIFI_SETUP:title="Cambiar Wi-Fi";break;
        case TASK_TEXT:title="Editar tarea";break;
        case FIELD_EDIT:title=(field_return==NAME||(field_return==TASK_TEXT&&task_edit_name))?"Editar nombre":
                                  (field_return==DESCRIPTION||field_return==TASK_TEXT)?"Editar descripcion":
                                  field_return==QR_SETUP?(qr_field==QR_EDIT_NAME?"Nombre":qr_field==QR_EDIT_TEL?"Telefono":"Enlace"):
                                  wifi_edit_secret?"Clave de Wi-Fi":"Nombre de red";break;
        case DISCARD_DRAFT:title="Descartar copia";break;
        default:break;
    }
    text(screen,title,&lv_font_montserrat_32,ink,30,66,350);
    if(page>=NAME&&page<=REVIEW) {
        char stage[20];
        snprintf(stage,sizeof(stage),"PASO %d DE 5",(int)page-(int)NAME+1);
        text(screen,stage,&lv_font_montserrat_16,soft,33,107,344);
        for(int i=0;i<5;i++)
            block(screen,120+i*35,131,30,4,i<=(int)page-(int)NAME?DON_GOLD:DON_EDGE,2);
    }
    if((page==NAME||page==DESCRIPTION)&&busy&&active_job==CAPTURE) {
        voice_label=text(screen,"",&lv_font_montserrat_24,ink,36,167,338);
        lv_obj_set_style_text_align(voice_label,LV_TEXT_ALIGN_LEFT,0);
        voice_meter=block(screen,36,224,338,86,DON_BG,8);
        lv_obj_add_event_cb(voice_meter,waveform_draw,LV_EVENT_DRAW_MAIN,NULL);
        voice_detail=text(screen,"",&lv_font_montserrat_16,soft,36,344,338);
        lv_obj_set_style_text_align(voice_detail,LV_TEXT_ALIGN_LEFT,0);
        ui_button("Cancelar",CANCEL_RECORD,34,407,130,66,UI_SECONDARY);
        ui_button("Detener",STOP_RECORD,178,407,198,66,UI_MAIN);
        voice_update();
    } else if((page==NAME||page==DESCRIPTION)&&pending_audio&&!busy) {
        block(screen,35,144,340,110,panel,16);
        text(screen,"Audio listo",&lv_font_montserrat_24,ink,47,159,316);
        char elapsed[28];
        snprintf(elapsed,sizeof(elapsed),"%u.%u s",pending_ms/1000,(pending_ms%1000)/100);
        badge(elapsed,164,193,82);
        banner(status,255,48);
        dict_strip();
        button("Continuar",SEND_AUDIO,42,340,326);
        ui_button("Escribir",EDIT_FIELD,39,397,165,45,UI_SECONDARY);
        ui_button("Grabar de nuevo",RECORD,215,397,156,45,UI_SECONDARY);
        ui_button("Descartar audio",DROP_RECORD,64,448,282,44,UI_ALERT);
    } else if(page==NAME||page==DESCRIPTION) {
        const int i=dict_field(page);
        const char *field=page==NAME?(pending_title[0]?pending_title:draft.name):draft.description;
        const bool working=don_voice_pending(&dictation,i);
        const bool failed=dictation.field[i]==DON_DICT_FAILED;
        const bool fix_name=page==DESCRIPTION&&dict_needs_name();
        const bool voice_enabled=don_has_config();
        scroll_text(field[0]?field:working?"Puedes seguir sin volver a grabar.":
                    voice_enabled?"Graba tu tarea o pulsa Escribir.":"Pulsa Escribir para continuar.",34,142,342,110,&lv_font_montserrat_20);
        banner(status[0]?status:failed?takes[i].error:fix_name?"El nombre necesita revision.":NULL,254,48);
        dict_strip();
        if(!busy){
            if(!working){
                if(failed&&takes[i].wav)button("Reintentar audio",SEND_AUDIO,42,340,326);
                else if(fix_name&&field[0])button("Corregir nombre",BACK,42,340,326);
                else button(field[0]?"Continuar":voice_enabled?"Grabar":"Escribir",field[0]?NEXT:voice_enabled?RECORD:EDIT_FIELD,42,340,326);
                if(field[0]||voice_enabled)ui_button(field[0]?"Editar texto":"Escribir",EDIT_FIELD,39,403,157,47,UI_SECONDARY);
                if(voice_enabled&&(field[0]||failed))
                    ui_button(page==DESCRIPTION&&!failed?"Anadir voz":"Grabar de nuevo",
                              page==DESCRIPTION&&!failed?ADD_AUDIO:RECORD,208,403,162,47,UI_SECONDARY);
                else if(fix_name)ui_button("Corregir nombre",BACK,208,403,162,47,UI_SECONDARY);
            } else {
                text(screen,i==1?"Esperando el dictado de la descripcion.":"El nombre sigue en proceso.",
                     &lv_font_montserrat_16,soft,40,352,330);
                if(fix_name)ui_button("Corregir nombre",BACK,42,402,326,47,UI_SECONDARY);
                else if(i==0)ui_button("Ir a descripcion",NEXT,42,402,326,47,UI_SECONDARY);
            }
            if(page==DESCRIPTION||!dict_in_flight())
                ui_button("Volver",BACK,54,452,302,44,UI_SECONDARY);
        }
    } else if(page==TASK_TEXT) {
        ui_button("Nombre",TASK_NAME_FIELD,42,155,326,60,UI_SECONDARY);
        ui_button("Descripcion",TASK_DESC_FIELD,42,229,326,60,UI_SECONDARY);
        ui_button("Volver",BACK,42,419,326,52,UI_SECONDARY);
    } else if(page==FIELD_EDIT) {
        entry=lv_textarea_create(screen);
        entry_skin(entry);
        lv_obj_set_style_text_font(entry,&lv_font_montserrat_20,0);
        lv_textarea_set_cursor_click_pos(entry,true);
        const bool network=field_return==WIFI_SETUP;
        const bool short_field=field_return==NAME||(field_return==TASK_TEXT&&task_edit_name);
        const char *field=field_return==TASK_TEXT?(task_edit_name?editing_task.name:editing_task.description):
                          field_return==NAME?(pending_title[0]?pending_title:draft.name):
                          field_return==DESCRIPTION?draft.description:
                          field_return==QR_SETUP?(qr_field==QR_EDIT_NAME?qr_label:qr_field==QR_EDIT_TEL?qr_number:qr_link):
                          wifi_edit_secret?wifi_pass:wifi_ssid;
        lv_textarea_set_one_line(entry,network||field_return==QR_SETUP);
        lv_obj_set_size(entry,342,61);lv_obj_set_pos(entry,34,106);
        if(network&&wifi_edit_secret){
            lv_textarea_set_password_show_time(entry,0);
            lv_textarea_set_password_mode(entry,true);
            lv_textarea_set_password_bullet(entry,"*");
        }
        lv_textarea_set_placeholder_text(entry,network?"Toca las teclas para escribir":"Escribe o toca el texto para editar");
        // Load the complete dictation before enabling limits for newly typed text.
        lv_textarea_set_text(entry,field);
        lv_textarea_set_cursor_pos(entry,LV_TEXTAREA_CURSOR_LAST);
        lv_textarea_set_max_length(entry,network?(wifi_edit_secret?63:32):field_return==QR_SETUP?(qr_field==QR_EDIT_NAME?64:qr_field==QR_EDIT_TEL?28:160):short_field?200:1400);
        edit_keys=don_bigkeys_mount(screen,entry);
        ui_button("Cancelar",BACK,126,448,112,46,UI_SECONDARY);
        ui_button("Listo",APPLY_FIELD,246,448,124,46,UI_MAIN);
    } else if(!busy&&page==PRIORITY) {
        ui_button("Alta",CHOOSE1,42,153,326,58,UI_SECONDARY);
        ui_button("Media",CHOOSE2,42,225,326,58,UI_SECONDARY);
        ui_button("Baja",CHOOSE3,42,297,326,58,UI_SECONDARY);
        ui_button("Volver",BACK,42,415,326,52,UI_SECONDARY);
    } else if(!busy&&page==OWNER) {
        ui_button("Yo",CHOOSE1,42,170,326,58,UI_SECONDARY);
        ui_button("Analista",CHOOSE2,42,246,326,58,UI_SECONDARY);
        ui_button("Volver",BACK,42,415,326,52,UI_SECONDARY);
    } else if(page==REVIEW) {
        char summary[34];
        snprintf(summary,sizeof(summary),"%.8s  |  %.8s",draft.priority,draft.owner);
        size_t bytes=strlen(draft.name)+strlen(draft.description)+4;
        char *info=malloc(bytes);
        if(info) {
            snprintf(info,bytes,"%s\n\n%s",draft.name,draft.description);
            scroll_text(info,34,143,342,108,&lv_font_montserrat_18);
            free(info);
        }
        badge(summary,89,253,232);
        banner(status,290,56);
        if(!busy) {
            button(submitted?"Reintentar":don_sheets_configured()?"Guardar tarea":"Finalizar prueba",SAVE,42,357,326);
            if(!submitted) ui_button("Volver",BACK,42,426,326,48,UI_SECONDARY);
            else {
                ui_button("Cancelar",HOLD_SAVE,40,426,156,48,UI_SECONDARY);
                ui_button("Descartar copia",FORGET_DRAFT,212,426,158,48,UI_ALERT);
            }
        }
    } else if(page==DISCARD_DRAFT) {
        scroll_text("Borra solo la copia del reloj. No borra ninguna fila de Sheets.",34,150,342,116,&lv_font_montserrat_20);
        button("Conservar copia",BACK,42,312,326);
        ui_button("Descartar copia",CONFIRM_FORGET,42,402,326,52,UI_ALERT);
    } else if(page==DONE) {
        badge("LISTO",157,165,96);
        banner(status,223,58);
        button("Volver al inicio",BACK,42,363,326);
    } else if(page==SETTINGS) {
        shell_settings(brightness_step,idle_seconds,mic_enabled);
    } else if(page==MIC_TEST) {
        if(busy&&active_job==MIC_CHECK) {
            block(screen,35,146,340,185,panel,18);
            voice_label=text(screen,"",&lv_font_montserrat_22,ink,46,176,318);
            voice_meter=block(screen,51,225,308,48,DON_SURFACE,8);
            lv_obj_add_event_cb(voice_meter,waveform_draw,LV_EVENT_DRAW_MAIN,NULL);
            voice_detail=text(screen,"",&lv_font_montserrat_16,soft,42,279,326);
            ui_button("Cancelar prueba",CANCEL_RECORD,42,415,326,55,UI_SECONDARY);
            voice_update();
        } else if(busy&&active_job==MIC_LISTEN_JOB) {
            text(screen,LV_SYMBOL_VOLUME_MAX,&lv_font_montserrat_48,DON_ACCENT,42,147,326);
            text(screen,atomic_load(&voice_cancel)?"Deteniendo...":"Reproduciendo...",
                 &lv_font_montserrat_24,ink,42,219,326);
            text(screen,"Escucha tu voz en el altavoz.", &lv_font_montserrat_18,soft,42,276,326);
            ui_button("Detener",CANCEL_RECORD,42,415,326,55,UI_SECONDARY);
        } else if(mic_wav){
            const char *signal=mic_peak>=32000?"Pico muy alto":mic_peak<500?"Pico bajo":"Pico de audio";
            char line[58];
            snprintf(line,sizeof(line),"%s  |  %u%%",signal,(mic_peak*100u+16384u)/32768u);
            text(screen,line,&lv_font_montserrat_22,ink,42,142,326);
            text(screen,"Escucha si tu voz se oye clara.",&lv_font_montserrat_18,soft,42,197,326);
            banner(status,238,83);
            ui_button(LV_SYMBOL_PLAY "  Escuchar",MIC_LISTEN,42,327,326,61,UI_MAIN);
            ui_button("Grabar otra",TEST_MIC,42,415,174,55,UI_SECONDARY);
            ui_button("Volver",BACK,229,415,139,55,UI_SECONDARY);
        } else {
            text(screen,"Habla durante 4 segundos.\nLuego escucha tu voz.",&lv_font_montserrat_22,ink,42,137,326);
            text(screen,"No se envia ni se guarda.",&lv_font_montserrat_18,soft,42,213,326);
            banner(status,257,75);
            ui_button("Grabar",TEST_MIC,42,346,326,58,UI_MAIN);
            ui_button("Volver",BACK,42,418,326,52,UI_SECONDARY);
        }
    } else if(page==ALARM_SETTINGS) {
        char interval[44];
        const unsigned hours=reminder_config.interval/60,mins=reminder_config.interval%60;
        if(!hours)snprintf(interval,sizeof(interval),"Cada %u min",mins);
        else if(mins)snprintf(interval,sizeof(interval),"Cada %u h %u min",hours,mins);
        else snprintf(interval,sizeof(interval),"Cada %u h",hours);
        ui_button(reminders_enabled?"Alertas activas":"Alertas apagadas",TOGGLE_REMIND,42,111,326,49,
                  reminders_enabled?UI_MAIN:UI_SECONDARY);
        text(screen,interval,&lv_font_montserrat_22,ink,37,177,336);
        ui_button(LV_SYMBOL_MINUS,ALARM_LESS,43,217,152,49,UI_SECONDARY);
        ui_button(LV_SYMBOL_PLUS,ALARM_MORE,215,217,152,49,UI_SECONDARY);
        ui_button(reminder_config.work?"Solo horario laboral":"En cualquier horario",
                  ALARM_WORK,42,282,326,48,UI_SECONDARY);
        if(reminder_config.work)ui_button("Configurar horario",ALARM_HOUR_PAGE,42,341,326,48,UI_SECONDARY);
        ui_button("Volver",BACK,38,421,157,52,UI_SECONDARY);
        ui_button("Probar aviso",TEST_REMINDER,207,421,165,52,UI_SECONDARY);
    } else if(page==ALARM_HOURS) {
        char line[30];
        snprintf(line,sizeof(line),"Inicio  %02u:%02u",reminder_config.start/60,reminder_config.start%60);
        text(screen,line,&lv_font_montserrat_22,ink,35,125,340);
        ui_button(LV_SYMBOL_MINUS,ALARM_START_LESS,43,161,152,47,UI_SECONDARY);
        ui_button(LV_SYMBOL_PLUS,ALARM_START_MORE,215,161,152,47,UI_SECONDARY);
        snprintf(line,sizeof(line),"Fin  %02u:%02u",reminder_config.end/60,reminder_config.end%60);
        text(screen,line,&lv_font_montserrat_22,ink,35,224,340);
        ui_button(LV_SYMBOL_MINUS,ALARM_END_LESS,43,259,152,47,UI_SECONDARY);
        ui_button(LV_SYMBOL_PLUS,ALARM_END_MORE,215,259,152,47,UI_SECONDARY);
        if(reminder_config.start>reminder_config.end)
            text(screen,"El turno termina al dia siguiente",&lv_font_montserrat_16,soft,35,315,340);
        ui_button("Dias de trabajo",ALARM_DAY_PAGE,42,352,326,49,UI_SECONDARY);
        ui_button("Volver",BACK,42,423,326,50,UI_SECONDARY);
    } else if(page==ALARM_DAYS) {
        const char *days[]={"Lun","Mar","Mie","Jue","Vie","Sab","Dom"};
        text(screen,"Marca tus dias de trabajo.",&lv_font_montserrat_18,soft,35,124,340);
        for(unsigned j=0;j<7;j++) {
            unsigned d=(j+1)%7;
            ui_button(days[j],(Action)(ALARM_DAY_SUN+d),34+86*(int)(j%4),178+69*(int)(j/4),82,58,
                      reminder_config.days&(1u<<d)?UI_MAIN:UI_SECONDARY);
        }
        banner(status,326,53);
        ui_button("Volver",BACK,42,423,326,50,UI_SECONDARY);
    } else if(page==SOUND_SETTINGS) {
        char volume[25];snprintf(volume,sizeof(volume),"Volumen %u%%",sound_volume);
        text(screen,volume,&lv_font_montserrat_20,ink,36,125,338);
        ui_button(LV_SYMBOL_MINUS,VOL_DOWN,43,161,152,53,UI_SECONDARY);
        ui_button(LV_SYMBOL_PLUS,VOL_UP,215,161,152,53,UI_SECONDARY);
        ui_button(sound_enabled?"Avisos: con sonido":"Avisos: sin sonido",TOGGLE_SOUND,42,233,326,50,UI_SECONDARY);
        ui_button(error_sound_enabled?"Errores: con sonido":"Errores: sin sonido",TOGGLE_ERRORS,42,292,326,50,UI_SECONDARY);
        ui_button("Probar tono",TEST_ERROR,42,343,158,46,UI_SECONDARY);
        ui_button(atomic_load(&tts_running)?"Detener voz":"Probar voz",atomic_load(&tts_running)?STOP_TTS:TEST_VOICE,210,343,158,46,UI_MAIN);
        voice_status=text(screen,"",&lv_font_montserrat_16,soft,36,397,338);
        if(status[0])text(screen,status,&lv_font_montserrat_16,soft,36,419,338);
        ui_button("Volver",BACK,42,447,326,44,UI_SECONDARY);
    } else if(page==OUTBOX) {
        if(!outbox.count)text(screen,"No hay cambios por confirmar.",&lv_font_montserrat_20,ink,30,165,350);
        const unsigned pages=(outbox.count+4)/5;
        if(outbox_page>=pages)outbox_page=pages?pages-1:0;
        const unsigned first=outbox_page*5;
        char capacity[85];
        snprintf(capacity,sizeof(capacity),"%u / %u cambios  |  %s",outbox.count,outbox.capacity,
                 !outbox.capacity?"Preparando":outbox.sd?"microSD":"Memoria interna");
        text(screen,capacity,&lv_font_montserrat_16,outbox.sd?soft:DON_WARN,31,106,348);
        for(unsigned i=first;i<outbox.count&&i<first+5;i++) {
            const don_outbox_row_t *r=&outbox.rows[i];
            static const char *states[]={"En cola","Enviando","Sin confirmar","Revisar"};
            const int y=134+(int)(i-first)*44;
            lv_obj_t *card=block(screen,30,y,350,40,DON_SURFACE,11);
            char name[100];don_screen_text(name,sizeof(name),r->name);
            lv_obj_t *title=text(card,name,&lv_font_montserrat_16,ink,10,2,329);
            lv_obj_set_height(title,21);lv_label_set_long_mode(title,LV_LABEL_LONG_DOT);
            char stage[65];snprintf(stage,sizeof(stage),"%s  /  %s",r->is_focus?"Foco de hoy":r->is_new?"Nueva":"Cambio",
                                     states[r->state]);
            text(card,stage,&lv_font_montserrat_14,r->state==DON_OUTBOX_BLOCKED?DON_BAD:soft,10,22,329);
        }
        if(pages>1){
            char page_text[31];snprintf(page_text,sizeof(page_text),"%u / %u",outbox_page+1,pages);
            text(screen,page_text,&lv_font_montserrat_16,soft,158,376,94);
            if(outbox_page)ui_button("Anterior",(Action)OUTBOX_PREV,38,361,116,44,UI_SECONDARY);
            if(outbox_page+1<pages)ui_button("Siguiente",(Action)OUTBOX_NEXT,256,361,116,44,UI_SECONDARY);
        }
        const char *details=outbox.error[0]?outbox.error:sync_state.error;
        if(details[0]){
            lv_obj_t *hint=text(screen,details,&lv_font_montserrat_16,DON_WARN,40,415,330);
            lv_obj_set_height(hint,21);lv_label_set_long_mode(hint,LV_LABEL_LONG_DOT);
        }
        ui_button("Volver",BACK,38,446,157,46,UI_SECONDARY);
        if(outbox.count)ui_button("Reintentar",RETRY_OUTBOX,208,446,162,46,UI_MAIN);
    } else if(page==SHEETS_TEST) {
        const char *heading=sync_state.check==DON_CHECK_OK?"Lectura correcta":
                            sync_state.check==DON_CHECK_FAIL?"Sin confirmacion":
                            sync_state.check==DON_CHECK_RUNNING?"Comprobando...":"Prueba de lectura";
        if(sync_state.check==DON_CHECK_WAIT)heading="En espera";
        if(sync_state.check==DON_CHECK_NONE)heading="Prueba de lectura";
        text(screen,heading,&lv_font_montserrat_24,sync_state.check==DON_CHECK_OK?DON_ACCENT:
             sync_state.check==DON_CHECK_FAIL?DON_BAD:ink,32,140,346);
        if(sync_state.check_info[0])scroll_text(sync_state.check_info,34,180,342,89,&lv_font_montserrat_18);
        else if(status[0])scroll_text(status,34,180,342,89,&lv_font_montserrat_18);
        text(screen,"Esta prueba no cambia filas.",&lv_font_montserrat_16,soft,32,292,346);
        if(sync_state.check!=DON_CHECK_WAIT&&sync_state.check!=DON_CHECK_RUNNING)
            ui_button("Probar de nuevo",RUN_SHEETS_TEST,42,344,326,53,UI_MAIN);
        ui_button("Volver",BACK,42,420,326,51,UI_SECONDARY);
    } else if(page==DIAGNOSTIC) {
        char line[170];
        snprintf(line,sizeof(line),"Don V3.7.10\nUltimo arranque: %s (%d)\nAccion previa: %lu / pantalla %lu",
                 reset_label(),(int)reset_cause,(unsigned long)reset_origin.action,(unsigned long)reset_origin.last_view);
        scroll_text(line,34,125,342,96,&lv_font_montserrat_18);
        snprintf(line,sizeof(line),"RAM interna libre: %lu KB\nMayor bloque: %lu KB",
                 (unsigned long)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)/1024),
                 (unsigned long)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)/1024));
        scroll_text(line,34,231,342,86,&lv_font_montserrat_18);
        if(sync_state.error[0])scroll_text(sync_state.error,34,328,342,78,&lv_font_montserrat_16);
        ui_button("Volver",BACK,42,435,326,50,UI_SECONDARY);
    } else if(page==DON_MENU) {
        shell_don_menu();
    } else if(page==WORK_AGENDA) {
        badge("CALENDARIO DE PRUEBA",61,116,288);
        if(agenda.stage==DON_AGENDA_IDLE){
            text(screen,"No hay un calendario conectado.",&lv_font_montserrat_20,ink,34,170,342);
            text(screen,"Crea una reunion ficticia.\nEl aviso aparecera en 1 minuto.",
                 &lv_font_montserrat_18,soft,40,227,330);
            ui_button("Crear reunion de prueba",AGENDA_TRY,42,328,326,56,UI_MAIN);
        }else{
            lv_obj_t *card=block(screen,34,161,342,149,DON_SURFACE,16);
            text(card,"Reunion ficticia",&lv_font_montserrat_24,ink,12,17,318);
            agenda_countdown=text(card,"",&lv_font_montserrat_20,soft,12,55,318);
            if(agenda.stage==DON_AGENDA_NOTICE){
                agenda_headline=text(card,"",&lv_font_montserrat_22,0x7BD9FF,12,101,318);
                ui_button("Entendido",AGENDA_ACK,42,328,326,53,UI_MAIN);
            }else{
                text(card,agenda.stage==DON_AGENDA_ACK?"Aviso visto":"El aviso saldra al quedar 30 min.",
                     &lv_font_montserrat_16,soft,12,103,318);
                ui_button("Cancelar prueba",AGENDA_CANCEL,42,328,326,53,UI_SECONDARY);
            }
            agenda_labels(lv_tick_get());
        }
        ui_button("Volver",BACK,42,418,326,52,UI_SECONDARY);
    } else if(page==WIFI_SETUP) {
        text(screen,"Nombre de red",&lv_font_montserrat_18,soft,34,130,342);
        ui_button(wifi_ssid[0]?"Cambiar nombre":"Escribir nombre",EDIT_SSID,42,159,326,50,UI_SECONDARY);
        if(wifi_ssid[0]){
            char label[33];don_screen_text(label,sizeof(label),wifi_ssid);
            lv_obj_t *summary=text(screen,label,&lv_font_montserrat_16,ink,42,217,326);
            lv_label_set_long_mode(summary,LV_LABEL_LONG_DOT);lv_obj_set_height(summary,24);
        }
        text(screen,wifi_open?"Red abierta. No pide clave.":wifi_pass[0]?"Clave ingresada":"Clave de la red",&lv_font_montserrat_18,soft,34,259,342);
        if(!wifi_open)ui_button(wifi_pass[0]?"Cambiar clave":"Escribir clave",EDIT_WIFI_KEY,42,290,326,50,UI_SECONDARY);
        banner(status,350,47);
        ui_button("Cancelar",BACK,38,420,150,53,UI_SECONDARY);
        ui_button("Conectar",JOIN_WIFI,201,420,171,53,UI_MAIN);
    }
}

static void start(JobKind kind)
{
    if(kind==MIC_CHECK&&atomic_load(&tts_running)){note("Espera a que termine la lectura.");return;}
    Job job={.kind=kind};
    if(kind==CAPTURE||kind==MIC_CHECK) {
        atomic_store(&voice_cancel,false);atomic_store(&voice_stop,false);
        atomic_store(&voice_phase,DON_PHASE_PREPARE);
        atomic_store(&voice_blocks,0);atomic_store(&wave_cursor,0);wave_drawn=0;
        voice_ui_started=lv_tick_get();
    }
    if(xQueueSend(jobs,&job,0)!=pdPASS) { note("Ocupado. Reintenta."); return; }
    if(kind==MIC_CHECK)mic_discard();
    active_job=kind;
    don_sync_foreground(true);
    busy=true;
    note(kind==MIC_CHECK?"Abriendo microfono...":"");
}
static void mic_listen(void)
{
    if(!mic_wav)return;
    if(!sound_volume){note("Volumen en 0%. Subelo en Sonido y volumen.");return;}
    if(atomic_load(&tts_running)){note("Espera a que termine la lectura.");return;}
    Job job={.kind=MIC_LISTEN_JOB,.volume=sound_volume,.wav=mic_wav,.len=mic_len};
    atomic_store(&voice_cancel,false);
    if(xQueueSend(jobs,&job,0)!=pdPASS){note("Altavoz ocupado. Intenta otra vez.");return;}
    active_job=job.kind;
    busy=true;
}
static bool enqueue_order(const don_task_item_t *item,const char *description,bool content)
{
    don_queue_result_t result=content?don_outbox_edit_text(item):don_outbox_add(item,description);
    if(result==DON_QUEUE_OK){
        don_outbox_snapshot(&outbox);
        note("Guardada en el reloj. Se enviara a Sheets.");
        return true;
    }
    note(result==DON_QUEUE_FULL?"Cola llena. Tu cambio sigue abierto.":
         result==DON_QUEUE_INVALID?"Revisa los datos de la tarea.":
         "Sin espacio para guardar. Tu cambio sigue abierto.");
    cue(true);
    return false;
}

static bool enqueue(const don_task_item_t *item,const char *description)
{
    return enqueue_order(item,description,false);
}
static bool enqueue_draft(void)
{
    DON_PSRAM_BSS static don_task_item_t item;
    memset(&item,0,sizeof(item));
    copy_text(item.id,sizeof(item.id),draft.id);copy_text(item.name,sizeof(item.name),draft.name);
    copy_text(item.owner,sizeof(item.owner),draft.owner);copy_text(item.priority,sizeof(item.priority),draft.priority);
    copy_text(item.state,sizeof(item.state),"Pendiente");
    if(!enqueue(&item,draft.description))return false;
    if(submitted)persist(true);
    submitted=false;return true;
}
static void show_tasks(bool mine)
{
    mine_only=mine;
    list_position=0;
    page=TASKS_VIEW;
    note("");
    don_sync_hint();
    draw();
}
static void task_action(unsigned a)
{
    if(busy) return;
    note("");
    if(page==TASKS_VIEW) {
        if(mine_only&&a==TASK_UI_PICK_TODAY){
            focus_return=TASKS_VIEW;focus_page=0;focus_note[0]=0;page=FOCUS_VIEW;
        } else if(mine_only&&a==TASK_UI_ALARM_SETTINGS) {
            if(task_scroll)list_position=lv_obj_get_scroll_y(task_scroll);
            page=ALARM_SETTINGS;
        } else if(mine_only&&a==TASK_UI_OPEN_ALERT&&alert_active) {
            if(task_scroll)list_position=lv_obj_get_scroll_y(task_scroll);
            editing_task=alert_task;test_reminder=false;reminder_return=TASKS_VIEW;page=REMINDER_VIEW;
        } else if(a>=TASK_UI_ROW&&local_tasks&&a-TASK_UI_ROW<(mine_only?daily_list_n:local_tasks->all_n)) {
            if(task_scroll)list_position=lv_obj_get_scroll_y(task_scroll);
            editing_task=(mine_only?daily_list:local_tasks->all)[a-TASK_UI_ROW];
            don_outbox_pending_values(&editing_task);
            task_text_changed=false;
            page=TASK_EDIT;
        }
    } else if(page==TASK_EDIT) {
        if(a==TASK_UI_BACK) page=TASKS_VIEW;
        else if(a==TASK_UI_TEXT)page=TASK_TEXT;
        else if(a==TASK_UI_STATE) {
            const char *next=!strcmp(editing_task.state,"Pendiente")?"En curso":
                             !strcmp(editing_task.state,"En curso")?"Hecha":"Pendiente";
            copy_text(editing_task.state,sizeof(editing_task.state),next);
        } else if(a==TASK_UI_OWNER) {
            copy_text(editing_task.owner,sizeof(editing_task.owner),!strcmp(editing_task.owner,"Yo")?"Analista":"Yo");
        } else if(a==TASK_UI_PRIORITY) {
            const char *next=!strcmp(editing_task.priority,"Alta")?"Media":
                             !strcmp(editing_task.priority,"Media")?"Baja":"Alta";
            copy_text(editing_task.priority,sizeof(editing_task.priority),next);
        } else if(a==TASK_UI_SAVE) {
            if(enqueue_order(&editing_task,NULL,task_text_changed)){
                if(!strcmp(editing_task.state,"Hecha")&&don_focus_marked(editing_task.focus_date,focus_today))focus_choice_remember();
                page=TASKS_VIEW;
            }
        }
    } else if(page==REMINDER_VIEW) {
        if(test_reminder){test_reminder=false;page=ALARM_SETTINGS;draw();return;}
        if(a==TASK_UI_DONE) {
            copy_text(editing_task.state,sizeof(editing_task.state),"Hecha");
            if(enqueue(&editing_task,NULL)){focus_choice_remember();alert_active=false;page=reminder_return;}
        } else if(a==TASK_UI_SNOOZE) { remind_after=time(NULL)+30*60;alert_active=false;page=reminder_return; }
        else if(a==TASK_UI_BACK) page=reminder_return;
    }
    draw();
}
static void event(lv_event_t *e)
{
    if(redraw_pending||swipe_claim||slide_settling)return;
    unsigned requested=(unsigned)(uintptr_t)lv_event_get_user_data(e);
    if(requested==TASK_UI_ROW&&pull_cancel_click)return;
    previous.action=requested;
    ESP_LOGD("don_ui","accion=%u pantalla=%d",requested,(int)page);
    if(requested==TASK_UI_ROW)requested+=(unsigned)(uintptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    if(requested>=TASK_UI_BACK&&requested<TASK_UI_END) { task_action(requested); return; }
    Action a=(Action)(uintptr_t)lv_event_get_user_data(e);
    if(a==CLOCK_ONLY_TOGGLE){clock_toggle_pending=true;return;}
    if(page==CLOCK_ONLY)return;
    if(busy) {
        if(a==CANCEL_RECORD&&(active_job==CAPTURE||active_job==MIC_CHECK||active_job==MIC_LISTEN_JOB)) {
            atomic_store(&voice_cancel,true);
            if(active_job==MIC_LISTEN_JOB)draw();else voice_update();
        } else if(a==STOP_RECORD&&active_job==CAPTURE&&atomic_load(&voice_phase)==DON_PHASE_RECORD) {
            atomic_store(&voice_stop,true);
            voice_update();
        }
        return;
    }
    note("");
    if((page==HOME&&(a==HOME_OUTBOX||a==HOME_MENU))||
       ((page==HOME||page==DON_MENU)&&a==HOME_SETTINGS)){
        if(a==HOME_SETTINGS){last_page=page;page=SETTINGS;}
        else if(a==HOME_MENU){page=DON_MENU;}
        else{outbox_page=0;page=OUTBOX;}
        draw();return;
    }
    if(tools_event(a))return;
    if((page==DON_MENU||page==EXTRA_MENU)&&(a==MENU_TASKS||a==MENU_PRIORITIES)){list_return=page;show_tasks(a==MENU_PRIORITIES);return;}
    if(a>=FOCUS_ON_ROW&&a<FOCUS_ON_ROW+5&&page==FOCUS_VIEW){
        unsigned i=(unsigned)a-FOCUS_ON_ROW;
        if(i<focus_row_n&&focus_today[0]){
            const bool selected=(focus_selection_bits&(1u<<i))!=0;
            if(!selected&&focus_prev_count>=DON_FOCUS_MAX)
                copy_text(focus_note,sizeof(focus_note),"Maximo 5. Quita una primero.");
            else if(!don_outbox_focus(focus_rows[i],!selected,focus_today))
                copy_text(focus_note,sizeof(focus_note),"No se pudo guardar. Revisa la cola o la microSD.");
            else {
                if(!selected)focus_wakeup=false;
                copy_text(focus_note,sizeof(focus_note),"Guardado en la cola del reloj.");
            }
        }
        draw();return;
    }
    if(a==FOCUS_OPEN&&(page==DON_MENU||page==FOCUS_NOTICE)){
        focus_return=page==DON_MENU?DON_MENU:HOME;focus_page=0;focus_note[0]=0;
        focus_wakeup=false;page=FOCUS_VIEW;draw();return;
    }
    if(a==FOCUS_PREV||a==FOCUS_NEXT){
        if(a==FOCUS_NEXT)focus_page++;else if(focus_page)focus_page--;
        draw();return;
    }
    if(a==FOCUS_DEMO&&(page==DON_MENU||page==EXTRA_MENU)){
        focus_demo_armed=true;focus_demo_at=lv_tick_get();focus_demo_displayed=0;focus_demo_open=false;focus_demo_notice=false;
        focus_demo_audio=0;atomic_store(&focus_test_tone,0);focus_return=page;page=FOCUS_NOTICE;draw();return;
    }
    if(a==FOCUS_DEMO_CANCEL){
        focus_demo_armed=false;focus_demo_notice=false;focus_demo_open=false;
        page=focus_return;draw();return;
    }
    if(a==FOCUS_ACK){
        if(page==HOME&&alert_active&&!focus_wakeup&&!focus_demo_notice){
            mine_only=true;editing_task=alert_task;test_reminder=false;reminder_return=HOME;page=REMINDER_VIEW;
        }else if(page==HOME){focus_return=HOME;page=FOCUS_NOTICE;}
        else if(page==FOCUS_NOTICE){
            focus_demo_notice=false;focus_demo_open=false;focus_wakeup=false;page=focus_return;
        }
        draw();return;
    }
    if(a==BACK&&page==FOCUS_VIEW){page=focus_return;draw();return;}
    if(a==BACK&&page==FOCUS_NOTICE){page=focus_return;draw();return;}
    if((page==DON_MENU||page==EXTRA_MENU||page==HOME)&&a==MENU_WORK){agenda_return=page;page=WORK_AGENDA;draw();return;}
    if(page==WORK_AGENDA){
        if(a==AGENDA_TRY&&agenda.stage==DON_AGENDA_IDLE)don_agenda_begin(&agenda,lv_tick_get());
        else if(a==AGENDA_CANCEL)don_agenda_cancel(&agenda);
        else if(a==AGENDA_ACK)don_agenda_ack(&agenda);
        else if(a==BACK)page=agenda_return;
        draw();return;
    }
    if((requested==OUTBOX_PREV||requested==OUTBOX_NEXT)&&page==OUTBOX){
        if(requested==OUTBOX_NEXT&&(outbox_page+1)*5<outbox.count)outbox_page++;
        else if(requested==OUTBOX_PREV&&outbox_page)outbox_page--;
        draw();return;
    }
    if(a==RETRY_OUTBOX&&page==OUTBOX){don_sync_force();don_outbox_retry();}
    else if(a==HOLD_SAVE&&page==REVIEW&&submitted) {
        page=HOME;note("Reintento cancelado. Se conserva la tarea.");
    } else if(a==OPEN_DRAFT&&page==HOME&&submitted) {
        page=REVIEW;note("Envio pendiente. Reintentar conserva el ID.");
    } else if(a==FORGET_DRAFT&&page==REVIEW&&submitted) {
        page=DISCARD_DRAFT;
    } else if(a==CONFIRM_FORGET&&page==DISCARD_DRAFT&&submitted) {
        persist(true);submitted=false;memset(&draft,0,sizeof(draft));page=HOME;note("Copia local descartada.");
    } else if(a==GO_NEW&&!submitted) {
        if(dict_in_flight())return;
        free_capture();free_take(0);free_take(1);dictation=(don_voice_draft_t){0};
        memset(&draft,0,sizeof(draft));pending_title[0]=0; submitted=false; page=NAME;
        uint32_t r1=esp_random(),r2=esp_random();
        snprintf(draft.id,sizeof(draft.id),"DON-%08lx%08lx",(unsigned long)r1,(unsigned long)r2);
    } else if(a==RECORD||a==ADD_AUDIO) {
        if(!mic_enabled) note("El microfono esta apagado en Ajustes.");
        else if(page==HOME){mic_return=HOME;tool_open(MIC_TEST);}
        else if(page==NAME||page==DESCRIPTION) {
            int i=dict_field(page);
            if(don_voice_pending(&dictation,i))return;
            bool adding=a==ADD_AUDIO||(pending_audio&&a==RECORD&&append_audio);
            free_capture();
            append_audio=adding;
            start(CAPTURE);
        }
    } else if(a==SEND_AUDIO&&(page==NAME||page==DESCRIPTION)) {
        const int i=dict_field(page);
        if(!pending_audio&&!(dictation.field[i]==DON_DICT_FAILED&&takes[i].wav))return;
        if(!don_online()){note("Sin Wi-Fi. La toma sigue en el reloj.");cue(true);}
        else if(don_voice_offer(&dictation,i)){
            if(pending_audio){
                free_take(i);
                takes[i]=(VoiceTake){pending_wav,pending_len,append_audio,NULL};
                pending_wav=NULL;free_capture();
            }
            if(page==NAME)page=DESCRIPTION;
            voice_kick();
        }
    } else if(a==DROP_RECORD&&pending_audio) {
        free_capture();note("Audio descartado.");
    } else if(a==EDIT_FIELD&&(page==NAME||page==DESCRIPTION)) {
        if(don_voice_pending(&dictation,dict_field(page)))return;
        field_return=page; page=FIELD_EDIT;
    } else if((a==EDIT_SSID||a==EDIT_WIFI_KEY)&&page==WIFI_SETUP) {
        field_return=WIFI_SETUP;wifi_edit_secret=a==EDIT_WIFI_KEY;if(!wifi_edit_secret){wifi_open=false;memset(wifi_pass,0,sizeof(wifi_pass));}page=FIELD_EDIT;
    } else if((a==TASK_NAME_FIELD||a==TASK_DESC_FIELD)&&page==TASK_TEXT){
        field_return=TASK_TEXT;task_edit_name=a==TASK_NAME_FIELD;page=FIELD_EDIT;
    } else if(a==APPLY_FIELD&&page==FIELD_EDIT&&entry) {
        const char *value=lv_textarea_get_text(entry);
        const bool network=field_return==WIFI_SETUP;
        const bool short_field=field_return==NAME||(field_return==TASK_TEXT&&task_edit_name);
        unsigned limit=network?(wifi_edit_secret?63:32):short_field?200:1400;
        if((network?strlen(value):letter_count(value))>limit) {
            const char *msg=network?"Acorta el texto de la red.":short_field?
                            "Acorta el nombre a 200 caracteres.":"Acorta el texto a 1400 caracteres.";
            if(edit_keys)lv_label_set_text(edit_keys->page_text,msg);
            return;
        }
        if(field_return==TASK_TEXT){
            if(task_edit_name&&!value[strspn(value," \t\n\r")]){
                if(edit_keys)lv_label_set_text(edit_keys->page_text,"Escribe un nombre.");
                return;
            }
            char *dst=task_edit_name?editing_task.name:editing_task.description;
            if(strcmp(dst,value)){
                copy_text(dst,task_edit_name?sizeof(editing_task.name):sizeof(editing_task.description),value);
                task_text_changed=true;
            }
            page=TASK_TEXT;draw();return;
        }
        if(field_return==NAME){copy_text(draft.name,sizeof(draft.name),value);pending_title[0]=0;}
        else if(field_return==DESCRIPTION)copy_text(draft.description,sizeof(draft.description),value);
        else if(wifi_edit_secret)copy_text(wifi_pass,sizeof(wifi_pass),value);
        else copy_text(wifi_ssid,sizeof(wifi_ssid),value);
        page=field_return;
        if(!network){
            int i=dict_field(page);
            free_capture();free_take(i);dictation.field[i]=DON_DICT_EMPTY;
            note("Texto aplicado. Revisa y continua.");
        }
    } else if(a==NEXT&&page==NAME&&don_voice_pending(&dictation,0)){page=DESCRIPTION;
    } else if(a==NEXT&&page==NAME&&(draft.name[0]||pending_title[0])) {
        if(pending_title[0]){field_return=NAME;page=FIELD_EDIT;note("Edita el nombre. El texto completo sigue aqui.");}
        else page=DESCRIPTION;
    } else if(a==NEXT && page==DESCRIPTION && draft.description[0]){
        if(dict_in_flight())note("Aun se esta procesando el dictado.");
        else if(dict_needs_name()||!draft.name[0])page=NAME;
        else if(dictation.field[1]!=DON_DICT_FAILED)page=PRIORITY;
    }
    else if(page==PRIORITY && a>=CHOOSE1 && a<=CHOOSE3) {
        const char *choices[]={"Alta","Media","Baja"};
        copy_text(draft.priority,sizeof(draft.priority),choices[a-CHOOSE1]); page=OWNER;
    } else if(page==OWNER && (a==CHOOSE1||a==CHOOSE2)) {
        copy_text(draft.owner,sizeof(draft.owner),a==CHOOSE1?"Yo":"Analista"); page=REVIEW;
    } else if(a==SAVE&&page==REVIEW) {
        if(dict_in_flight()||dict_needs_name()||!draft.name[0]||!draft.description[0]||
           dictation.field[1]==DON_DICT_FAILED){note("Revisa el dictado antes de guardar.");}
        else if(!don_sheets_configured()) {page=DONE;note("Dictado probado. No se envio a Sheets.");}
        else if(enqueue_draft())page=HOME;
    } else if(a==BACK) {
        if(page==DISCARD_DRAFT)page=REVIEW;
        else if(page==REVIEW&&submitted){page=HOME;note("Reintento cancelado. Se conserva la tarea.");}
        else if(page==FIELD_EDIT) page=field_return;
        else if(page==TASK_TEXT)page=TASK_EDIT;
        else if(page==WIFI_SETUP){memset(wifi_pass,0,sizeof(wifi_pass));page=WIFI_SCAN;}
        else if(page==MIC_TEST){mic_discard();page=mic_return;}
        else if(page==SOUND_SETTINGS||page==SHEETS_TEST||page==DIAGNOSTIC)page=SETTINGS;
        else if(page==ALARM_SETTINGS)page=TASKS_VIEW;
        else if(page==ALARM_HOURS)page=ALARM_SETTINGS;
        else if(page==ALARM_DAYS)page=ALARM_HOURS;
        else if(page==SETTINGS) page=last_page;
        else if(page==NAME){if(!dict_in_flight())page=HOME;}
        else if(page==DONE||page==OUTBOX||page==DON_MENU)page=HOME;
        else if(page>=DESCRIPTION&&page<=REVIEW) page=(Page)(page-1);
    } else if(a==OPEN_WIFI&&page==SETTINGS) {
        wifi_return=SETTINGS;tool_open(WIFI_SCAN);
    } else if(a==JOIN_WIFI&&page==WIFI_SETUP) {
        if(!wifi_open&&strlen(wifi_pass)<8){note("La clave debe tener 8 caracteres o mas.");}
        else if(don_wifi_configure(wifi_ssid,wifi_open?"":wifi_pass)){
            memset(wifi_pass,0,sizeof(wifi_pass));
            wifi_join_tracking=true;wifi_join_started=(uint64_t)esp_timer_get_time();
            page=WIFI_SCAN;note("Conectando a la red...");
        } else note("No se pudo iniciar la conexion.");
    } else if(page==SOUND_SETTINGS) {
        if(a==VOL_DOWN||a==VOL_UP) {
            if(a==VOL_DOWN)sound_volume=sound_volume>=10?sound_volume-10:0;
            else sound_volume=sound_volume<=90?sound_volume+10:100;
            preferences(true);sample(false);
        } else if(a==TOGGLE_SOUND) {sound_enabled=!sound_enabled;preferences(true);if(sound_enabled)sample(false);}
        else if(a==TOGGLE_ERRORS) {error_sound_enabled=!error_sound_enabled;preferences(true);if(error_sound_enabled)sample(true);}
        else if(a==TEST_ERROR)tone_probe(true);
    } else if(page==SHEETS_TEST&&a==RUN_SHEETS_TEST) {
        if(!don_sync_check())note("No se pudo iniciar la prueba.");
        else if(local_tasks)don_sync_snapshot(local_tasks,&sync_state);
    } else if(page==MIC_TEST&&(a==TEST_MIC||a==MIC_LISTEN)) {
        if(a==MIC_LISTEN)mic_listen();
        else if(!mic_enabled)note("Activa el microfono en Ajustes para probarlo.");
        else start(MIC_CHECK);
    } else if(page==ALARM_SETTINGS) {
        if(a==TOGGLE_REMIND){
            reminders_enabled=!reminders_enabled;
            if(!reminders_enabled){alert_active=false;focus_wakeup=false;remind_after=0;}
            preferences(true);
        } else if(a==ALARM_MORE||a==ALARM_LESS) {
            const int next=(int)reminder_config.interval+(a==ALARM_MORE?30:-30);
            if(next>=30&&next<=1440){reminder_config.interval=(uint16_t)next;preferences(true);}
        } else if(a==ALARM_WORK){reminder_config.work=!reminder_config.work;preferences(true);}
        else if(a==ALARM_HOUR_PAGE)page=ALARM_HOURS;
        else if(a==TEST_REMINDER) {
            memset(&editing_task,0,sizeof(editing_task));
            copy_text(editing_task.name,sizeof(editing_task.name),"Asi se vera tu proximo aviso.");
            focus_demo_armed=true;focus_demo_at=lv_tick_get();focus_demo_displayed=0;focus_demo_open=false;focus_demo_notice=false;
            focus_demo_audio=0;atomic_store(&focus_test_tone,0);focus_return=ALARM_SETTINGS;page=FOCUS_NOTICE;
        }
    } else if(page==ALARM_HOURS) {
        if(a==ALARM_DAY_PAGE)page=ALARM_DAYS;
        else if(a>=ALARM_START_LESS&&a<=ALARM_END_MORE){
            bool is_start=a<=ALARM_START_MORE;
            const int delta=(a==ALARM_START_MORE||a==ALARM_END_MORE)?15:-15;
            uint16_t *value=is_start?&reminder_config.start:&reminder_config.end;
            unsigned other=is_start?reminder_config.end:reminder_config.start;
            unsigned after=(unsigned)((*value+delta+1440)%1440);
            if(after==other)after=(unsigned)(((int)after+delta+1440)%1440);
            *value=(uint16_t)after;preferences(true);
        }
    } else if(page==ALARM_DAYS&&a>=ALARM_DAY_SUN&&a<=ALARM_DAY_SAT) {
        const unsigned bits=reminder_config.days^(1u<<(a-ALARM_DAY_SUN));
        if(bits){reminder_config.days=(uint8_t)bits;preferences(true);}
        else note("Selecciona al menos un dia.");
    } else if(page==SETTINGS) {
        if(a==BRIGHT) { brightness_step=(brightness_step+1)%3; apply_brightness(); preferences(true); }
        else if(a==SCREEN_TIMEOUT){idle_seconds=don_idle_timeout_next(idle_seconds);preferences(true);}
        else if(a==TOGGLE_MIC) { mic_enabled=!mic_enabled; preferences(true); }
        else if(a==OPEN_SOUND){sound_return=SETTINGS;tool_open(SOUND_SETTINGS);}
        else if(a==OPEN_DIAGNOSTIC)page=DIAGNOSTIC;
        else if(a==OPEN_SHEETS_TEST){
            page=SHEETS_TEST;
            if(!don_sync_check())note("No se pudo iniciar la prueba.");
            else if(local_tasks)don_sync_snapshot(local_tasks,&sync_state);
        }
        else if(a==OPEN_MIC) {
            mic_return=SETTINGS;tool_open(MIC_TEST);
        }
    }
    draw();
}
static bool mic_listen_cancelled(void){return atomic_load(&voice_cancel);}
static bool media_should_stop(void){return atomic_load(&media_cancel);}
static void worker(void *unused)
{
    (void)unused;
    Job j;
    for(;;) {
        if(xQueueReceive(jobs,&j,portMAX_DELAY)!=pdPASS)continue;
        if(j.kind==TONE_NOTICE||j.kind==TONE_ERROR){(void)don_play_tone(j.kind==TONE_ERROR,j.volume);continue;}
        if(j.kind==TONE_REVIEW){(void)don_play_review_tone(j.volume);continue;}
        if(j.kind==BOOK_READ){
            book_worker_read(j.book_id,j.book_chapter);continue;
        }
        if(j.kind==BOOK_AUDIO){
            const don_media_result_t r=don_play_sd_book(j.book_id,j.book_chapter,j.book_variant,j.volume,media_should_stop);
            atomic_store(&media_report,1+r);atomic_store(&media_running,false);continue;
        }
        if(j.kind==MEDIA_PLAY){
            don_media_result_t result=j.media_scene?don_play_scene(j.media_scene,j.volume,j.media_speed,media_should_stop):
                (j.story_effect?don_play_story_effect(j.media_effect,j.volume,media_should_stop):
                 don_play_effect(j.media_effect,j.volume,media_should_stop));
            if(result==DON_MEDIA_OK&&j.media_scene&&j.media_effect<DON_SFX_COUNT&&!media_should_stop())
                result=don_play_effect(j.media_effect,j.effect_volume,media_should_stop);
            atomic_store(&media_report,1+result);
            atomic_store(&media_running,false);
            continue;
        }
        if(j.kind==TTS_PLAY){
            const bool ok=don_play_text(tts_message,j.volume,tts_should_stop);
            atomic_store(&tts_outcome,atomic_load(&tts_cancel)?2:ok?1:-1);
            atomic_store(&tts_running,false);
            continue;
        }
        if(j.kind==TONE_REVIEW_TEST){
            atomic_store(&focus_test_tone,don_play_review_tone(j.volume)?1:-1);
            continue;
        }
        Result r={.kind=j.kind};
        if(j.kind==TONE_CHECK_NOTICE||j.kind==TONE_CHECK_ERROR)
            r.ok=don_play_tone(j.kind==TONE_CHECK_ERROR,j.volume);
        else if(j.kind==MIC_LISTEN_JOB)
            r.ok=don_play_recording(j.wav,j.len,j.volume,mic_listen_cancelled);
        else if(j.kind==CAPTURE||j.kind==MIC_CHECK) {
            uint8_t *wav=NULL;size_t len=0;
            r.ok=don_record(&wav,&len,&r.peak,voice_progress,j.kind==CAPTURE?voice_stopped:NULL,publish_wave);
            if(r.ok){
                r.wav=wav;r.len=len;r.duration_ms=(unsigned)((len-44)/32);
            }else free(wav);
            if(!r.ok&&j.kind==CAPTURE&&!atomic_load(&voice_cancel))
                r.error=voice_stopped()?"Toma muy corta. Vuelve a grabar.":"No se pudo abrir o leer el microfono.";
        }
        xQueueOverwrite(results,&r);
    }
    vTaskDelete(NULL);
}
static bool wire_progress(don_voice_phase_t phase,unsigned blocks,unsigned peak)
{
    (void)phase;(void)blocks;(void)peak;return true;
}
static void voice_wire_worker(void *unused)
{
    (void)unused;
    const VoiceTake *take=&takes[wire_field];
    wire_result=don_voice_transcribe(take->wav,take->len,wire_text,sizeof(wire_text),wire_progress);
    atomic_store_explicit(&wire_done,true,memory_order_release);
    vTaskDelete(NULL);
}
static void voice_kick(void)
{
    int i=don_voice_claim(&dictation);
    if(i<0)return;
    wire_field=i;
    atomic_store(&wire_done,false);
    atomic_store(&wire_active,true);
    wire_text[0]=0;
    don_sync_foreground(true);
    if(xTaskCreate(voice_wire_worker,"don_dictation",7168,NULL,3,NULL)!=pdPASS){
        takes[i].error="Memoria ocupada. Tu audio sigue aqui.";
        (void)don_voice_finish(&dictation,i,false);
        atomic_store(&wire_active,false);
        if(!busy)don_sync_foreground(false);
        note(takes[i].error);
        cue(true);
    }
}
static bool voice_collect(void)
{
    if(!atomic_load_explicit(&wire_done,memory_order_acquire))return false;
    atomic_store(&wire_done,false);
    atomic_store(&wire_active,false);
    const int i=wire_field;
    VoiceTake *take=&takes[i];
    const bool is_name=i==0;
    const char *label=is_name?"Nombre":"Descripcion";
    char *field=is_name?draft.name:draft.description;
    const size_t cap=is_name?sizeof(draft.name):sizeof(draft.description);
    const size_t used=take->append?strlen(field):0;
    const size_t incoming=strlen(wire_text);
    unsigned count=letter_count(wire_text)+(used?letter_count(field)+1:0);
    bool ok=wire_result==DON_VOICE_OK;
    if(!ok)take->error=voice_error(wire_result);
    else if(count>(is_name?200u:1400u)||used+incoming+(used?2u:1u)>cap){
        if(is_name){
            copy_text(pending_title,sizeof(pending_title),wire_text);
            free_take(i);
            take->error="Nombre largo. Edita el texto recibido.";
        }else take->error="Descripcion larga. Edita o graba una toma mas corta.";
        ok=false;
    }else{
        size_t start=used;
        if(start)field[start++]=' ';
        memcpy(field+start,wire_text,incoming+1);
        if(is_name)pending_title[0]=0;
        free_take(i);
    }
    (void)don_voice_finish(&dictation,i,ok);
    if(ok)snprintf(status,sizeof(status),"%s: texto listo. Revisalo antes de guardar.",label);
    else snprintf(status,sizeof(status),"%s: %s",label,take->error);
    cue(!ok);
    voice_kick();
    if(!atomic_load(&wire_active))don_sync_foreground(false);
    return true;
}
static const don_task_item_t *next_alarm(void)
{
    if(!local_tasks||!focus_today[0])return NULL;
    DON_PSRAM_BSS static don_task_item_t check;
    for(unsigned group=0;group<2;group++){
        const don_task_item_t *items=group?local_tasks->all:local_tasks->focus;
        unsigned n=group?local_tasks->all_n:local_tasks->focus_n;
        for(unsigned i=0;i<n;i++){
            check=items[i];don_outbox_pending_values(&check);
            if(don_focus_eligible(check.owner,check.state)&&don_focus_marked(check.focus_date,focus_today))return &check;
        }
    }
    return NULL;
}
static void agenda_tick(void)
{
    const uint32_t now=lv_tick_get();
    const don_agenda_stage_t before=agenda.stage;
    const don_agenda_stage_t stage=don_agenda_update(&agenda,now);
    if(stage==DON_AGENDA_NOTICE&&stage!=before)display_alert_pending=true;
    if(don_agenda_sound_due(&agenda)){
        if(!sound_enabled||!sound_volume)don_agenda_sound_handled(&agenda);
        else if(!busy){
            const Job ping={.kind=TONE_NOTICE,.volume=sound_volume};
            if(xQueueSend(jobs,&ping,0)==pdPASS)don_agenda_sound_handled(&agenda);
        }
    }
    if(page!=HOME&&page!=WORK_AGENDA)return;
    if(stage!=agenda_drawn&&!touch_down&&!slide_settling){
        draw();
    }else if(stage==agenda_drawn&&page==WORK_AGENDA)agenda_labels(now);
}
/* Do not alter the BOOT strap during reset. Once the app is running, GPIO0
   is the board's active-low key. A falling edge works even with a slow UI. */
static void IRAM_ATTR boot_press_isr(void *unused)
{
    (void)unused;
    atomic_store_explicit(&boot_fell,true,memory_order_relaxed);
}
static bool boot_button_start(void)
{
    const gpio_config_t cfg={.pin_bit_mask=1ULL<<GPIO_NUM_0,.mode=GPIO_MODE_INPUT,
                            .pull_up_en=GPIO_PULLUP_ENABLE,.pull_down_en=GPIO_PULLDOWN_DISABLE,
                            .intr_type=GPIO_INTR_NEGEDGE};
    if(gpio_config(&cfg)!=ESP_OK)return false;
    const esp_err_t irqs=gpio_install_isr_service(0);
    if(irqs!=ESP_OK&&irqs!=ESP_ERR_INVALID_STATE)return false;
    return gpio_isr_handler_add(GPIO_NUM_0,boot_press_isr,NULL)==ESP_OK;
}

static void clock_only_toggle(void)
{
    const bool enter=page!=CLOCK_ONLY;
    /* Do not lose in-progress field edits, audio, USB copy or Wi-Fi settings. */
    if(enter&&(busy||dict_in_flight()||atomic_load(&wire_active)||pending_audio||
       atomic_load(&media_running)||atomic_load(&tts_running)||don_usb_voice_active()||
       wifi_join_tracking||don_wifi_scan_active()||page==FIELD_EDIT||page==TASK_TEXT||page==WIFI_SETUP)){
        note("Termina lo que estas haciendo antes de usar Solo reloj.");draw();return;
    }
    const bool radio_ok=don_wifi_clock_mode(enter);
    if(enter&&!radio_ok){note("No se pudo apagar el Wi-Fi.");draw();return;}
    if(enter){
        clock_return=page;
        tool_leave(CLOCK_ONLY);
        if(page==MIC_TEST)mic_discard();
        page=CLOCK_ONLY;
        avatar_pending=false;avatar_taps=0;
        motion_tick();
        if(service_timer)lv_timer_set_period(service_timer,250);
        note("");
    }else{
        if(service_timer)lv_timer_set_period(service_timer,125);
        tool_open(radio_ok?clock_return:HOME);
        if(!radio_ok)note("Wi-Fi no inicio. Don sigue disponible sin conexion.");
        don_sync_hint();
        don_outbox_wake();
    }
    if(page!=QR_SHOW)apply_brightness();
    (void)wake_display(lv_tick_get());
    draw();
}
static void timer(lv_timer_t *t)
{
    (void)t;
    const uint32_t now=lv_tick_get();
    if(don_boot_key_take(&boot_key,atomic_exchange_explicit(&boot_fell,false,memory_order_relaxed),now))
        clock_toggle_pending=true;
    if(clock_toggle_pending&&!touch_down&&!slide_settling){
        clock_toggle_pending=false;
        clock_only_toggle();
    }
    if(page==CLOCK_ONLY){
        screen_idle_tick(now);
        if(!screen_idle.panel_off)clock_update();
        return;
    }
    tools_tick();
    agenda_tick();
    focus_notice_tick();
    screen_idle_tick(lv_tick_get());
    don_wifi_retry_tick();
    if(!screen_idle.panel_off)clock_update();
    DON_PSRAM_BSS static Result r;
    if(xQueueReceive(results,&r,0)!=pdPASS) {
        bool online=don_online();
        lv_indev_t *pointer=lv_indev_get_next(NULL);
        const bool finger_up=!pointer||lv_indev_get_state(pointer)==LV_INDEV_STATE_RELEASED;
        if(!busy&&finger_up&&voice_collect()&&page!=FIELD_EDIT)draw();
        unsigned last_rejected=outbox.rejected,last_confirmed=outbox.confirmed;
        static bool overlay_dirty=true;
        if(!busy&&finger_up&&!slide_settling&&don_outbox_snapshot(&outbox)){
            overlay_dirty=true;
            if(outbox.rejected!=last_rejected){cue(true);if(page==HOME)note(outbox.error);}
            if(page==TASKS_VIEW||page==FOCUS_VIEW)list_needs_draw=true;
            if(page==HOME||page==OUTBOX){
                if(page==HOME&&outbox.confirmed!=last_confirmed&&!outbox.count)note("Cambios confirmados en Google Sheets.");
                draw();
            }
        }
        bool safe=!touch_down&&!slide_settling&&(!busy||page!=TASKS_VIEW);
        if(page==SHEETS_TEST)safe=finger_up;
        if(page==TASKS_VIEW) safe=safe&&
            (!pointer||lv_indev_get_state(pointer)==LV_INDEV_STATE_RELEASED)&&
            (!task_scroll||!lv_obj_is_scrolling(task_scroll));
        // Keep the row indexes identical to what is drawn while a finger is down.
        if(page==TASKS_VIEW){
            don_sync_read_state(&badge_state);
            update_sync_badge();
        }
        const don_sync_check_t last_check=sync_state.check;
        const unsigned list_before=sync_state.data_version;
        bool snapshot=false;
        if(safe&&local_tasks){
            snapshot=overlay_dirty?don_sync_snapshot_force(local_tasks,&sync_state):don_sync_snapshot(local_tasks,&sync_state);
            if(snapshot){
                // Verify the legacy saved draft against authoritative Google rows only.
                if(submitted&&don_cache_contains(local_tasks,draft.id)){persist(true);submitted=false;}
                don_outbox_overlay(local_tasks);
                if(outbox.count)sync_state.available=true;
                if(overlay_dirty)list_needs_draw=true;
                overlay_dirty=false;
            }
        }
        if(snapshot){
            if(page==SHEETS_TEST&&last_check!=sync_state.check&&finger_up)draw();
            if(sync_state.data_version!=list_before)list_needs_draw=true;
            alarm_reset_if_hidden();
        }
        if(online!=list_online){list_online=online;list_needs_draw=true;}
        if(page==FOCUS_VIEW&&list_needs_draw&&finger_up&&!busy){list_needs_draw=false;draw();}
        if(page==TASKS_VIEW&&list_needs_draw&&safe) {
            if(task_scroll)list_position=lv_obj_get_scroll_y(task_scroll);
            list_needs_draw=false;
            draw();
        }
        if(busy&&(active_job==CAPTURE||active_job==MIC_CHECK))voice_update();
        if(!busy&&!alert_active&&reminders_enabled&&page!=REMINDER_VIEW&&
           page!=ALARM_SETTINGS&&page!=ALARM_HOURS&&page!=ALARM_DAYS) {
            const don_task_item_t *pending=next_alarm();
            time_t now=time(NULL);struct tm local={0};
            if(pending&&now>1700000000&&localtime_r(&now,&local)&&
               don_reminder_due(&reminder_clock,&reminder_config,&local,now,&remind_after)){
                alert_task=*pending;alert_active=true;list_needs_draw=true;focus_tone_pending=true;display_alert_pending=true;remember_alert();
                if(page==HOME&&finger_up)draw();
            }
        }
        return;
    }
    busy=false;
    if(!atomic_load(&wire_active))don_sync_foreground(false);
    if(r.kind==TONE_CHECK_NOTICE||r.kind==TONE_CHECK_ERROR){
        note(r.ok?"Tono enviado al altavoz.":"El reloj no pudo reproducir el tono.");
        draw();
        return;
    }
    if(r.kind==CAPTURE&&!r.ok&&!atomic_load(&voice_cancel))cue(true);
    if(r.kind==MIC_CHECK) {
        if(atomic_load(&voice_cancel)||page!=MIC_TEST){free(r.wav);note("Prueba cancelada.");}
        else if(!r.ok)note("No se pudo grabar. Intenta otra vez.");
        else{mic_wav=r.wav;mic_len=r.len;mic_peak=r.peak;note("");}
        screen_idle.last_activity=lv_tick_get();
    } else if(r.kind==MIC_LISTEN_JOB){
        const bool stopped=atomic_load(&voice_cancel);
        if(screen_idle.panel_off&&stopped)mic_discard();
        note(stopped?"Reproduccion detenida.":r.ok?"":"No se pudo reproducir. Prueba el altavoz en Ajustes.");
        screen_idle.last_activity=lv_tick_get();
    } else if(r.kind==CAPTURE&&atomic_load(&voice_cancel)){
        free(r.wav);
        note(voice_error(DON_VOICE_CANCELLED));
    } else if(r.kind==CAPTURE&&r.ok){
        pending_wav=r.wav;pending_len=r.len;pending_audio=true;pending_ms=r.duration_ms;note("");
    } else if(!r.ok)note(r.error?r.error:"No se pudo grabar.");
    draw();
}

void app_main(void)
{
    reset_cause=esp_reset_reason();
    if(reset_cause!=ESP_RST_POWERON&&previous.magic==BOOT_MARK){
        reset_origin=(BootMarker){BOOT_MARK,previous.action,previous.last_view};
    }
    previous.magic=BOOT_MARK;previous.action=0;previous.last_view=0;
    don_mem_log("boot");
    ESP_LOGI("don_boot","reset=%d prev_action=%lu prev_view=%lu",(int)reset_cause,
             (unsigned long)reset_origin.action,(unsigned long)reset_origin.last_view);
    nvs_ready=nvs_flash_init()==ESP_OK;
    if(!don_display_start()) return;
    preferences(false); apply_brightness();
    tools_restore();
    focus_preferences(false);
    cJSON_Hooks h={.malloc_fn=don_json_malloc,.free_fn=free};cJSON_InitHooks(&h);
    setenv("TZ",DON_SANTIAGO_TZ,1);tzset();
    (void)don_clock_rtc_restore();
    jobs=xQueueCreate(2,sizeof(Job)); results=xQueueCreate(1,sizeof(Result));
    if(!jobs||!results||xTaskCreate(worker,"don_io",16384,NULL,4,NULL)!=pdPASS) return;
    local_tasks=heap_caps_calloc(1,sizeof(*local_tasks),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    don_outbox_start();
    don_sync_start();
    restore();
    if(!bsp_display_lock(1000)) return;
    root_screen=lv_screen_active();lv_obj_remove_flag(root_screen,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(root_screen,lv_color_hex(sky),0);
    screen=block(root_screen,0,0,410,502,sky,0);
    lv_obj_add_flag(screen,LV_OBJ_FLAG_CLICKABLE);
    lv_indev_t *pointer=lv_indev_get_next(NULL);
    if(pointer){
        touch_driver_read=lv_indev_get_read_cb(pointer);
        if(touch_driver_read){
            wake_touch_device=pointer;
            lv_indev_set_read_cb(pointer,read_touch);
        }
        lv_indev_add_event_cb(pointer,pointer_list,LV_EVENT_PRESSED,NULL);
        lv_indev_add_event_cb(pointer,pointer_list,LV_EVENT_RELEASED,NULL);
    }
    if(!touch_driver_read)lv_obj_add_event_cb(screen,gesture,LV_EVENT_GESTURE,NULL);
    screen_idle.last_activity=lv_tick_get();
    don_pmu_start();
    render();
    frame_timer=lv_timer_create(render_tick,25,NULL);
    service_timer=lv_timer_create(timer,125,NULL);
    boot_key_available=boot_button_start();
    bsp_display_unlock();
    don_mem_log("before_wifi");
    if(nvs_ready)don_wifi_start();
}
