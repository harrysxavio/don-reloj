/* Don's authenticated BLE presentation keyboard and relative mouse.
 * No movement, clicks or key presses are emitted from simply connecting. */
#include "sdkconfig.h"
#include "don_ble_mando.h"
#include "don_mando_retry.h"

#if CONFIG_BT_NIMBLE_ENABLED
#include <stdatomic.h>
#include <stddef.h>
#include <string.h>
#include "esp_err.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "don_io.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/ble_store.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#define NAME "Don Mando"
#define KEY_RIGHT 0x4f
#define KEY_LEFT 0x50
#define REPORT_LEN 8
#define MOUSE_LEN 4
#define MOUSE_HOLD_MS 28
#define PAIR_MS 60000
#define HOST_POLL_MS 45
#define KEY_HOLD_MS 45
#define CONN_WAIT_MS 12000

static const char *TAG = "don_mando";
static atomic_int public_state;
static atomic_bool wanted, init_started, pair_command, forget_command, public_bond;
static atomic_bool stop_command, retry_command;
static atomic_bool runtime_ready, fatal;
static atomic_uint public_code, pending_key;
static atomic_bool public_mouse;
static atomic_uint mouse_motion, mouse_click;
static bool synced, subscribed, secured, disconnecting, have_bond, suspended;
static bool key_held, mouse_subscribed;
static unsigned mouse_held;
static int64_t close_pair_at, close_connection_at, release_at, mouse_release_at;
static don_mando_retry_t adv_retry;
static uint16_t conn = BLE_HS_CONN_HANDLE_NONE, input_handle, mouse_handle, battery_handle;
static uint8_t own_addr;
static ble_addr_t bond;
static struct ble_npl_callout work;
static struct ble_npl_event kick_event;
void ble_store_config_init(void);

/* The monitor uses the same authenticated Windows bond. It advertises this
 * service only after a local tap and never executes commands from the PC. */
#define DON_PC_UUID(n) BLE_UUID128_INIT(0x61,0xa0,0x2f,0x00,0xb1,0x7a,0x41,0x98,0x9a,0x45,0x1b,0x56,n,0x37,0xe5,0xd0)
static const ble_uuid128_t pc_service=DON_PC_UUID(0);
static const ble_uuid128_t pc_request=DON_PC_UUID(1);
static const ble_uuid128_t pc_reply=DON_PC_UUID(2);
static atomic_bool pc_mode;
static portMUX_TYPE pc_lock=portMUX_INITIALIZER_UNLOCKED;
static don_pc_state_t pc_state;
static don_pc_sample_t pc_latest;
static don_pc_assembler_t pc_incoming;
static uint16_t pc_nonce;
static unsigned pc_seconds;
static don_excel_status_t pc_excel;
static int32_t pc_excel_exit;
static int64_t pc_deadline;

static int gap_cb(struct ble_gap_event *event, void *arg);
static bool pairing(void);

static void kick(void)
{
    if (atomic_load(&runtime_ready))
        ble_npl_eventq_put(nimble_port_get_dflt_eventq(), &kick_event);
}

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static bool same_peer(const ble_addr_t *a, const ble_addr_t *b)
{
    /* NimBLE may return *_ID types for the connection vs base types in NVS. */
    return (a->type & 1u) == (b->type & 1u) &&
           memcmp(a->val, b->val, sizeof(a->val)) == 0;
}

don_pc_state_t don_pc_snapshot(don_pc_sample_t *out)
{
    portENTER_CRITICAL(&pc_lock);
    if(out)*out=pc_latest;
    const don_pc_state_t phase=pc_state;
    portEXIT_CRITICAL(&pc_lock);
    return phase;
}
static void pc_exit(don_pc_state_t result)
{
    portENTER_CRITICAL(&pc_lock);
    if(pc_state==DON_PC_WAIT||pc_state==DON_PC_STREAM)pc_state=result;
    portEXIT_CRITICAL(&pc_lock);
    don_mando_close();
}
static bool pc_begin(unsigned seconds)
{
    const int64_t limit=now_ms()+15000;
    const uint16_t id=(uint16_t)(esp_random()%65535u+1u);
    portENTER_CRITICAL(&pc_lock);
    if(pc_state==DON_PC_WAIT||pc_state==DON_PC_STREAM){portEXIT_CRITICAL(&pc_lock);return false;}
    pc_state=DON_PC_WAIT;pc_seconds=seconds;pc_deadline=limit;pc_nonce=id;
    pc_incoming=(don_pc_assembler_t){0};
    pc_latest=(don_pc_sample_t){0};
    if(seconds<=DON_PC_EXCEL_RUN){pc_excel=DON_EXCEL_UNKNOWN;pc_excel_exit=0;}
    portEXIT_CRITICAL(&pc_lock);
    atomic_store(&pc_mode,true);
    if(don_mando_open())return true;
    pc_exit(DON_PC_NO_PC);
    return false;
}
bool don_pc_begin(unsigned seconds)
{
    return don_pc_seconds_ok(seconds)&&pc_begin(seconds);
}
bool don_pc_excel_begin(bool run)
{
    return pc_begin(run?DON_PC_EXCEL_RUN:DON_PC_EXCEL_READ);
}
don_excel_status_t don_pc_excel_result(int32_t *exitcode)
{
    portENTER_CRITICAL(&pc_lock);
    if(exitcode)*exitcode=pc_excel_exit;
    const don_excel_status_t value=pc_excel;
    portEXIT_CRITICAL(&pc_lock);
    return value;
}
void don_pc_stop(void)
{
    if(atomic_load(&pc_mode))pc_exit(DON_PC_STOP);
}
static int pc_access(uint16_t handle,uint16_t attr,struct ble_gatt_access_ctxt *ctx,void *arg)
{
    (void)attr;
    if(!atomic_load(&wanted)||!atomic_load(&pc_mode)||handle!=conn||!secured||!have_bond||disconnecting)
        return BLE_ATT_ERR_INSUFFICIENT_AUTHEN;
    const int64_t now=now_ms();
    if(!arg&&ctx->op==BLE_GATT_ACCESS_OP_READ_CHR){
        uint8_t reply[6];
        portENTER_CRITICAL(&pc_lock);
        if(pc_state!=DON_PC_WAIT||now>=pc_deadline){
            portEXIT_CRITICAL(&pc_lock);return BLE_ATT_ERR_UNLIKELY;
        }
        reply[0]=DON_PC_MAGIC;reply[1]=DON_PC_VERSION;
        reply[2]=(uint8_t)pc_nonce;reply[3]=(uint8_t)(pc_nonce>>8);
        reply[4]=(uint8_t)pc_seconds;reply[5]=pc_seconds>DON_PC_EXCEL_RUN?DON_PC_PERIOD:0;
        pc_state=DON_PC_STREAM;
        pc_deadline=now+(pc_seconds>DON_PC_EXCEL_RUN?(int64_t)pc_seconds*1000+3500:6500);
        portEXIT_CRITICAL(&pc_lock);
        return os_mbuf_append(ctx->om,reply,sizeof(reply))?BLE_ATT_ERR_INSUFFICIENT_RES:0;
    }
    uint8_t frame[DON_PC_FRAME];
    if(!arg||ctx->op!=BLE_GATT_ACCESS_OP_WRITE_CHR||OS_MBUF_PKTLEN(ctx->om)!=sizeof(frame)||
       os_mbuf_copydata(ctx->om,0,sizeof(frame),frame))return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    bool finished=false;int rc=-1;
    portENTER_CRITICAL(&pc_lock);
    if(pc_state==DON_PC_STREAM&&now<pc_deadline){
        if(pc_seconds<=DON_PC_EXCEL_RUN){
            if(frame[0]==DON_PC_MAGIC&&frame[1]==DON_PC_VERSION&&don_pc_u16(frame+2)==pc_nonce&&
               frame[4]==0&&frame[5]==DON_PC_EXCEL_SLOT&&frame[6]>DON_EXCEL_UNKNOWN&&frame[6]<=DON_EXCEL_LAUNCH_ERROR){
                pc_excel=(don_excel_status_t)frame[6];
                pc_excel_exit=(int32_t)don_pc_u32(frame+7);
                pc_state=DON_PC_DONE;finished=true;rc=1;
            }
        }else{
            rc=don_pc_assemble(&pc_incoming,pc_nonce,pc_seconds/DON_PC_PERIOD,frame,sizeof(frame));
            if(rc==1){
                pc_latest=pc_incoming.draft;
                if(pc_latest.sequence==pc_seconds/DON_PC_PERIOD){pc_state=DON_PC_DONE;finished=true;}
            }
        }

    }
    portEXIT_CRITICAL(&pc_lock);
    /* Allow the stack to acknowledge the final GATT write before we stop. */
    if(finished)ble_npl_callout_reset(&work,ble_npl_time_ms_to_ticks32(260));
    return rc<0?BLE_ATT_ERR_UNLIKELY:0;
}
static void pc_tick(int64_t now)
{
    if(!atomic_load(&pc_mode))return;
    if(atomic_load(&fatal)){pc_exit(DON_PC_NO_PC);return;}
    portENTER_CRITICAL(&pc_lock);
    const don_pc_state_t phase=pc_state;
    const bool expired=now>=pc_deadline;
    portEXIT_CRITICAL(&pc_lock);
    if(phase==DON_PC_DONE)don_mando_close();
    else if(synced&&!have_bond)pc_exit(DON_PC_PAIR);
    else if(expired)pc_exit(phase==DON_PC_WAIT?DON_PC_NO_PC:DON_PC_LOST);
}

/* Report ID #1, 8 byte input, 1 byte LEDs output. This is a report-protocol
 * keyboard, not a legacy boot-protocol keyboard. Report ID #2 is a
 * four-byte relative mouse: three button bits, X, Y, and vertical wheel. */
static const uint8_t map[] = {
    0x05,0x01, 0x09,0x06, 0xa1,0x01, 0x85,0x01,
    0x05,0x07, 0x19,0xe0, 0x29,0xe7, 0x15,0x00, 0x25,0x01,
    0x75,0x01, 0x95,0x08, 0x81,0x02, 0x75,0x08, 0x95,0x01, 0x81,0x03,
    0x05,0x08, 0x19,0x01, 0x29,0x05, 0x75,0x01, 0x95,0x05, 0x91,0x02,
    0x75,0x03, 0x95,0x01, 0x91,0x03,
    0x05,0x07, 0x19,0x00, 0x29,0x65, 0x15,0x00, 0x25,0x65,
    0x75,0x08, 0x95,0x06, 0x81,0x00, 0xc0,
    0x05,0x01, 0x09,0x02, 0xa1,0x01, 0x85,0x02,
    0x09,0x01, 0xa1,0x00,
    0x05,0x09, 0x19,0x01, 0x29,0x03, 0x15,0x00, 0x25,0x01,
    0x75,0x01, 0x95,0x03, 0x81,0x02, 0x75,0x05, 0x95,0x01, 0x81,0x03,
    0x05,0x01, 0x09,0x30, 0x09,0x31, 0x09,0x38,
    0x15,0x81, 0x25,0x7f, 0x75,0x08, 0x95,0x03, 0x81,0x06, 0xc0, 0xc0
};
static const uint8_t info[] = {0x11,0x01,0x00,0x02}; /* HID 1.11, normally connectable. */
static const uint8_t in_ref[] = {1,1}, out_ref[] = {1,2}, mouse_ref[] = {2,1};
static const uint8_t pnp[] = {1,0xff,0xff,0x35,0x00,0x00,0x01}; /* prototype, unassigned vendor */
static uint8_t input[REPORT_LEN];
static uint8_t leds;

enum { HID_INFO = 1, HID_MAP, HID_IN, HID_OUT, HID_CTRL, IN_REF, OUT_REF, BAS_LEVEL, PNP_ID, HID_MOUSE, MOUSE_REF };

static int append_out(struct ble_gatt_access_ctxt *ctx, const void *buf, size_t n)
{
    return os_mbuf_append(ctx->om, buf, n) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
}

static int read_write(uint16_t ch, uint16_t attr, struct ble_gatt_access_ctxt *ctx, void *arg)
{
    (void)ch;
    (void)attr;
    switch ((intptr_t)arg) {
    case HID_INFO: return append_out(ctx, info, sizeof(info));
    case HID_MAP: return append_out(ctx, map, sizeof(map));
    case HID_IN: return append_out(ctx, input, sizeof(input));
    case HID_MOUSE: {
        const uint8_t value[MOUSE_LEN]={(uint8_t)mouse_held,0,0,0};
        return append_out(ctx,value,sizeof(value));
    }
    case MOUSE_REF: return append_out(ctx,mouse_ref,sizeof(mouse_ref));
    case IN_REF: return append_out(ctx, in_ref, sizeof(in_ref));
    case OUT_REF: return append_out(ctx, out_ref, sizeof(out_ref));
    case PNP_ID: return append_out(ctx, pnp, sizeof(pnp));
    case BAS_LEVEL: {
        int pct = don_battery_percent();
        if (pct < 0) pct = 0;
        if (pct > 100) pct = 100;
        uint8_t value = (uint8_t)pct;
        return append_out(ctx, &value, sizeof(value));
    }
    case HID_OUT:
        if (ctx->op == BLE_GATT_ACCESS_OP_READ_CHR) return append_out(ctx, &leds, 1);
        if (OS_MBUF_PKTLEN(ctx->om) != 1 || os_mbuf_copydata(ctx->om, 0, 1, &leds))
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        return 0;
    case HID_CTRL: {
        uint8_t value;
        if (OS_MBUF_PKTLEN(ctx->om) != 1 || os_mbuf_copydata(ctx->om, 0, 1, &value))
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if (value > 1) return BLE_ATT_ERR_UNLIKELY;
        suspended = value == 0;
        if (suspended) {
            atomic_store(&pending_key, 0);
            atomic_store(&public_mouse,false);
            don_mando_mouse_clear();
        }
        kick();
        return 0;
    }
    default: return BLE_ATT_ERR_UNLIKELY;
    }
}

#define READ_HID (BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC)
#define WRITE_HID BLE_GATT_CHR_F_WRITE_ENC
#define CHR(id, flags_, what) { .uuid=BLE_UUID16_DECLARE(id), .flags=(flags_), .access_cb=read_write, .arg=(void *)(intptr_t)(what) }
static struct ble_gatt_dsc_def desc_in[] = {
    {.uuid=BLE_UUID16_DECLARE(0x2908), .att_flags=BLE_ATT_F_READ|BLE_ATT_F_READ_ENC,
     .access_cb=read_write, .arg=(void *)(intptr_t)IN_REF}, {0}
};
static struct ble_gatt_dsc_def desc_mouse[] = {
    {.uuid=BLE_UUID16_DECLARE(0x2908), .att_flags=BLE_ATT_F_READ|BLE_ATT_F_READ_ENC,
     .access_cb=read_write, .arg=(void *)(intptr_t)MOUSE_REF}, {0}
};
static struct ble_gatt_dsc_def desc_out[] = {
    {.uuid=BLE_UUID16_DECLARE(0x2908), .att_flags=BLE_ATT_F_READ|BLE_ATT_F_READ_ENC,
     .access_cb=read_write, .arg=(void *)(intptr_t)OUT_REF}, {0}
};

static const struct ble_gatt_svc_def services[5];
static const struct ble_gatt_svc_def *included[] = { &services[0], NULL };
static const struct ble_gatt_svc_def services[5] = {
    {
        .type=BLE_GATT_SVC_TYPE_PRIMARY, .uuid=BLE_UUID16_DECLARE(0x180f),
        .characteristics=(struct ble_gatt_chr_def[]) {
            {.uuid=BLE_UUID16_DECLARE(0x2a19), .flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_NOTIFY,
             .val_handle=&battery_handle, .access_cb=read_write, .arg=(void *)(intptr_t)BAS_LEVEL}, {0}
        }
    },
    {
        .type=BLE_GATT_SVC_TYPE_PRIMARY, .uuid=BLE_UUID16_DECLARE(0x180a),
        .characteristics=(struct ble_gatt_chr_def[]) { CHR(0x2a50, BLE_GATT_CHR_F_READ, PNP_ID), {0} }
    },
    {
        .type=BLE_GATT_SVC_TYPE_PRIMARY, .uuid=BLE_UUID16_DECLARE(0x1812), .includes=included,
        .characteristics=(struct ble_gatt_chr_def[]) {
            CHR(0x2a4a, READ_HID, HID_INFO),
            CHR(0x2a4b, READ_HID, HID_MAP),
            CHR(0x2a4c, BLE_GATT_CHR_F_WRITE_NO_RSP | WRITE_HID, HID_CTRL),
            {.uuid=BLE_UUID16_DECLARE(0x2a4d), .flags=READ_HID | BLE_GATT_CHR_F_NOTIFY,
             .access_cb=read_write, .arg=(void *)(intptr_t)HID_IN, .val_handle=&input_handle, .descriptors=desc_in},
            {.uuid=BLE_UUID16_DECLARE(0x2a4d), .flags=READ_HID | WRITE_HID | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP,
             .access_cb=read_write, .arg=(void *)(intptr_t)HID_OUT, .descriptors=desc_out},
            {.uuid=BLE_UUID16_DECLARE(0x2a4d), .flags=READ_HID | BLE_GATT_CHR_F_NOTIFY,
             .access_cb=read_write, .arg=(void *)(intptr_t)HID_MOUSE, .val_handle=&mouse_handle, .descriptors=desc_mouse}, {0}
        }
    }, {
        .type=BLE_GATT_SVC_TYPE_PRIMARY,.uuid=&pc_service.u,
        .characteristics=(struct ble_gatt_chr_def[]){
            {.uuid=&pc_request.u,.flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_READ_ENC|BLE_GATT_CHR_F_READ_AUTHEN,
             .access_cb=pc_access},
            {.uuid=&pc_reply.u,.flags=BLE_GATT_CHR_F_WRITE|BLE_GATT_CHR_F_WRITE_ENC|BLE_GATT_CHR_F_WRITE_AUTHEN,
             .access_cb=pc_access,.arg=(void *)1},{0}
        }
    }, {0}
};

static bool pairing(void)
{
    return close_pair_at > now_ms();
}

static void publish(void)
{
    don_mando_state_t state = DON_MANDO_OFF;
    if (atomic_load(&wanted)) {
        if (atomic_load(&fatal)) state = DON_MANDO_ERROR;
        else if (!synced) state = DON_MANDO_STARTING;
        else if (don_mando_retry_paused(&adv_retry)) state = DON_MANDO_RETRY;
        else if (conn != BLE_HS_CONN_HANDLE_NONE)
            state = secured && have_bond && subscribed && !suspended && !disconnecting ?
                    DON_MANDO_READY : DON_MANDO_CONNECTING;
        else if (have_bond || pairing()) state = DON_MANDO_ADVERTISING;
        else state = DON_MANDO_WAIT_PAIR;
    }
    atomic_store(&public_state, state);
    atomic_store(&public_mouse,atomic_load(&wanted)&&!atomic_load(&fatal)&&synced&&
        conn!=BLE_HS_CONN_HANDLE_NONE&&secured&&have_bond&&mouse_subscribed&&!suspended&&!disconnecting);
}

static bool send_report(unsigned key)
{
    memset(input, 0, sizeof(input));
    input[2] = (uint8_t)key;
    struct os_mbuf *om = ble_hs_mbuf_from_flat(input, sizeof(input));
    if (!om) return false;
    return ble_gatts_notify_custom(conn, input_handle, om) == 0;
}

static bool send_mouse(unsigned buttons, unsigned motion)
{
    const uint8_t payload[MOUSE_LEN]={(uint8_t)(buttons&3u),(uint8_t)motion,
        (uint8_t)(motion>>8),(uint8_t)(motion>>16)};
    struct os_mbuf *om=ble_hs_mbuf_from_flat(payload,sizeof(payload));
    return om&&ble_gatts_notify_custom(conn,mouse_handle,om)==0;
}

static void hang_up(void)
{
    if (conn == BLE_HS_CONN_HANDLE_NONE || disconnecting) return;
    if (key_held && subscribed && secured) (void)send_report(0);
    key_held = false;
    if(mouse_held&&mouse_subscribed&&secured&&send_mouse(0,0))mouse_held=0;
    atomic_store(&public_mouse,false);
    don_mando_mouse_clear();
    atomic_store(&pending_key, 0);
    atomic_store(&public_code, 0);
    int rc=ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
    disconnecting=rc==0||rc==BLE_HS_EALREADY;
    if(rc==BLE_HS_ENOTCONN){
        conn=BLE_HS_CONN_HANDLE_NONE;
        subscribed=mouse_subscribed=secured=suspended=false;
        mouse_held=0;
    }else if(!disconnecting)ESP_LOGW(TAG,"Desconexion pendiente (%d)",rc);
}

static int begin_adv(void)
{
    static ble_uuid16_t hid_uuid = BLE_UUID16_INIT(0x1812);
    struct ble_hs_adv_fields f = {
        .flags=BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP,
        .name=(const uint8_t *)NAME, .name_len=sizeof(NAME)-1, .name_is_complete=1,
        .uuids16=&hid_uuid, .num_uuids16=1, .uuids16_is_complete=1,
        .appearance=0x03c1, .appearance_is_present=1
    };
    struct ble_gap_adv_params p = {
        .conn_mode=BLE_GAP_CONN_MODE_UND, .disc_mode=BLE_GAP_DISC_MODE_GEN,
    };
    if(atomic_load(&pc_mode)){
        f=(struct ble_hs_adv_fields){
            .flags=BLE_HS_ADV_F_DISC_GEN|BLE_HS_ADV_F_BREDR_UNSUP,
            .uuids128=&pc_service,.num_uuids128=1,.uuids128_is_complete=1,
            .name=(const uint8_t *)"Don PC",.name_len=6,.name_is_complete=1
        };
        p.itvl_min=240;p.itvl_max=320; /* 150 to 200 ms during the 15-second discovery window */
    }
    int rc = ble_gap_adv_set_fields(&f);
    return rc ? rc : ble_gap_adv_start(own_addr, NULL, BLE_HS_FOREVER, &p, gap_cb, NULL);
}

static void mouse_tick(int64_t now)
{
    if(!mouse_subscribed||!secured||!have_bond||disconnecting)return;
    if(mouse_held&&now>=mouse_release_at){
        if(!send_mouse(0,0)){hang_up();return;}
        mouse_held=0;
    }
    if(suspended||mouse_held)return;
    unsigned button=atomic_exchange(&mouse_click,0);
    unsigned motion=atomic_exchange(&mouse_motion,0);
    /* Keep relative movement separate, so a buffered swipe cannot become a drag. */
    if(motion)(void)send_mouse(0,motion);
    if((button==1||button==2)&&send_mouse(button,0)){
        mouse_held=button;
        mouse_release_at=now+MOUSE_HOLD_MS;
    }
}

static void tick(struct ble_npl_event *unused)
{
    (void)unused;
    const int64_t now = now_ms();
    pc_tick(now);
    if (synced && !atomic_load(&fatal)) {
        if (atomic_exchange(&stop_command, false)) {
            if (ble_gap_adv_active()) (void)ble_gap_adv_stop();
            hang_up();
            close_pair_at=0;
            don_mando_retry_reset(&adv_retry, now+350);
        }
        if (atomic_exchange(&retry_command, false))
            don_mando_retry_reset(&adv_retry, now);
        if (atomic_exchange(&forget_command, false)) {
            close_pair_at = 0;
            (void)ble_gap_adv_stop();
            hang_up();
            if (have_bond) {
                int rc = ble_gap_unpair(&bond);
                if (rc == 0 || rc == BLE_HS_ENOENT) {
                    have_bond = false;
                    atomic_store(&public_bond, false);
                } else {
                    ESP_LOGW(TAG, "No se pudo olvidar PC (%d)", rc);
                }
            }
        }
        if (atomic_load(&wanted)) {
            if (atomic_exchange(&pair_command, false) && !have_bond) {
                close_pair_at = now + PAIR_MS;
                if(don_mando_retry_paused(&adv_retry))don_mando_retry_reset(&adv_retry,now);
            }
            if (!pairing() && !have_bond) {
                if (ble_gap_adv_active()) (void)ble_gap_adv_stop();
                hang_up();
            } else if (conn == BLE_HS_CONN_HANDLE_NONE && !ble_gap_adv_active() &&
                       don_mando_retry_due(&adv_retry,now)) {
                int rc = begin_adv();
                if (rc && rc != BLE_HS_EALREADY) {
                    don_mando_retry_fail(&adv_retry,now);
                    ESP_LOGW(TAG,"Anuncio Bluetooth pendiente (%d), intento %u",rc,adv_retry.count);
                } else don_mando_retry_reset(&adv_retry,now);
            } else if (conn != BLE_HS_CONN_HANDLE_NONE && !disconnecting) {
                if ((!secured || (!atomic_load(&pc_mode)&&!subscribed&&!mouse_subscribed)) && now >= close_connection_at) hang_up();
                mouse_tick(now);
                if (!disconnecting && key_held && now >= release_at) {
                    if (subscribed && secured && send_report(0)) key_held = false;
                    else hang_up();   /* best-effort release again before disconnecting */
                }
                if (!disconnecting && !key_held && secured && have_bond && subscribed && !suspended) {
                    unsigned k = atomic_exchange(&pending_key, 0);
                    if (k == KEY_LEFT || k == KEY_RIGHT) {
                        if (send_report(k)) {
                            key_held = true;
                            release_at = now + KEY_HOLD_MS;
                        } else hang_up();
                    }
                }
            }
        } else {
            close_pair_at = 0;
            atomic_store(&pair_command, false);
            if (ble_gap_adv_active()) (void)ble_gap_adv_stop();
            hang_up();
        }
        publish();
    }
    if (!atomic_load(&fatal) &&
        (atomic_load(&pc_mode) || conn != BLE_HS_CONN_HANDLE_NONE || (!atomic_load(&wanted) && ble_gap_adv_active()) ||
         (atomic_load(&wanted) && !don_mando_retry_paused(&adv_retry) && (have_bond || pairing()))))
        ble_npl_callout_reset(&work, ble_npl_time_ms_to_ticks32(atomic_load(&pc_mode)?250:mouse_held?MOUSE_HOLD_MS:HOST_POLL_MS));
}

static int gap_cb(struct ble_gap_event *ev, void *unused)
{
    (void)unused;
    struct ble_gap_conn_desc d;
    switch (ev->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (ev->connect.status != 0) break;
        conn = ev->connect.conn_handle;
        subscribed = mouse_subscribed = secured = suspended = key_held = disconnecting = false;
        mouse_held=0;
        don_mando_mouse_clear();
        memset(input, 0, sizeof(input));
        atomic_store(&pending_key, 0);
        if (!atomic_load(&wanted) || ble_gap_conn_find(conn, &d) ||
            (have_bond ? !same_peer(&bond, &d.peer_id_addr) : !pairing())) {
            hang_up();
            break;
        }
        close_connection_at = have_bond ? now_ms() + CONN_WAIT_MS : close_pair_at;
        int rc = ble_gap_security_initiate(conn);
        if (rc && rc != BLE_HS_EALREADY) {
            ESP_LOGW(TAG,"No se inicio seguridad Bluetooth (%d)",rc);
            hang_up();
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        if(atomic_load(&pc_mode)&&don_pc_snapshot(NULL)==DON_PC_STREAM)pc_exit(DON_PC_LOST);
        ESP_LOGI(TAG,"Enlace Bluetooth cerrado (%d)",ev->disconnect.reason);
        conn = BLE_HS_CONN_HANDLE_NONE;
        don_mando_retry_reset(&adv_retry,now_ms()+350);
        subscribed = mouse_subscribed = secured = suspended = key_held = disconnecting = false;
        mouse_held=0;
        don_mando_mouse_clear();
        atomic_store(&pending_key, 0);
        atomic_store(&public_code, 0);
        break;
    case BLE_GAP_EVENT_ENC_CHANGE:
        if (ev->enc_change.conn_handle != conn) break;
        if (ev->enc_change.status || ble_gap_conn_find(conn, &d)) {
            ESP_LOGW(TAG,"No se confirmo el enlace Bluetooth (%d)",ev->enc_change.status);
            hang_up();
            break;
        }
        const bool secure_bond = d.sec_state.encrypted && d.sec_state.authenticated && d.sec_state.bonded;
        if (!have_bond && d.sec_state.bonded && (!atomic_load(&wanted) || !pairing() || !secure_bond)) {
            /* NimBLE commits keys before this callback. Do not let a pairing
             * that completed after timeout/page exit become trusted on reboot. */
            ble_addr_t rejected = d.peer_id_addr;
            rejected.type &= 1u;
            (void)ble_gap_unpair(&rejected);
        }
        if (!secure_bond) {
            hang_up();
            break;
        }
        if (!have_bond && atomic_load(&wanted) && pairing()) {
            bond = d.peer_id_addr;
            bond.type &= 1u;
            have_bond = true;
            atomic_store(&public_bond, true);
            close_pair_at = 0;
        }
        if (!have_bond || !same_peer(&bond, &d.peer_id_addr)) {
            hang_up();
            break;
        }
        secured = true;
        close_connection_at = now_ms() + CONN_WAIT_MS;
        atomic_store(&public_code, 0);
        break;
    case BLE_GAP_EVENT_SUBSCRIBE:
        if (ev->subscribe.conn_handle == conn && ev->subscribe.attr_handle == input_handle) {
            subscribed = ev->subscribe.cur_notify;
            if (!subscribed) {
                atomic_store(&pending_key, 0);
                if (key_held) hang_up();
            }
        }else if(ev->subscribe.conn_handle==conn&&ev->subscribe.attr_handle==mouse_handle){
            mouse_subscribed=ev->subscribe.cur_notify;
            if(!mouse_subscribed){
                don_mando_mouse_clear();
                if(mouse_held)hang_up();
            }
        }
        break;
    case BLE_GAP_EVENT_PASSKEY_ACTION: {
        if (ev->passkey.conn_handle != conn || !atomic_load(&wanted) || have_bond || !pairing() ||
            ev->passkey.params.action != BLE_SM_IOACT_DISP) {
            hang_up();
            break;
        }
        uint32_t code = esp_random() % 900000u + 100000u;
        struct ble_sm_io pass = { .action=BLE_SM_IOACT_DISP, .passkey=code };
        if (ble_sm_inject_io(conn, &pass) != 0) hang_up();
        else atomic_store(&public_code, code);
        break;
    }
    case BLE_GAP_EVENT_REPEAT_PAIRING:
        /* Forget on the watch and PC is required to replace a stale bond. */
        hang_up();
        publish();
        return BLE_GAP_REPEAT_PAIRING_IGNORE;
    default: break;
    }
    publish();
    return 0;
}

static void reset_cb(int reason)
{
    if(atomic_load(&pc_mode)&&don_pc_snapshot(NULL)==DON_PC_STREAM)pc_exit(DON_PC_LOST);
    ESP_LOGW(TAG, "Reset de Bluetooth (%d)", reason);
    conn = BLE_HS_CONN_HANDLE_NONE;
    synced = subscribed = mouse_subscribed = secured = suspended = disconnecting = key_held = false;
    mouse_held=0;
    don_mando_mouse_clear();
    close_pair_at = 0;
    don_mando_retry_reset(&adv_retry,now_ms()+350);
    atomic_store(&pending_key, 0);
    atomic_store(&public_code, 0);
    publish();
}

static void sync_cb(void)
{
    int count = 0;
    if (ble_hs_util_ensure_addr(0) || ble_hs_id_infer_auto(0, &own_addr) ||
        ble_store_util_bonded_peers(&bond, &count, 1)) {
        atomic_store(&fatal, true);
        pc_tick(now_ms());
        publish();
        return;
    }
    have_bond = count == 1;
    atomic_store(&public_bond, have_bond);
    synced = true;
    publish();
    kick();
}

static void host_task(void *arg)
{
    (void)arg;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

static void start_worker(void *arg)
{
    (void)arg;
    if (nimble_port_init() == ESP_OK) {
        ble_hs_cfg.reset_cb = reset_cb;
        ble_hs_cfg.sync_cb = sync_cb;
        ble_hs_cfg.sm_io_cap = BLE_HS_IO_DISPLAY_ONLY;
        ble_hs_cfg.sm_bonding = 1;
        ble_hs_cfg.sm_mitm = 1;
        ble_hs_cfg.sm_sc = 1;
        ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
        ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
        ble_svc_gap_init();
        ble_svc_gatt_init();
        if (!ble_svc_gap_device_name_set(NAME) && !ble_svc_gap_device_appearance_set(0x03c1) &&
            !ble_gatts_count_cfg(services) && !ble_gatts_add_svcs(services)) {
            ble_store_config_init();
            ble_npl_callout_init(&work, nimble_port_get_dflt_eventq(), tick, NULL);
            ble_npl_event_init(&kick_event, tick, NULL);
            atomic_store(&runtime_ready, true);
            nimble_port_freertos_init(host_task);
            vTaskDelete(NULL);
            return;
        }
        (void)nimble_port_deinit();
    }
    atomic_store(&fatal, true);
    pc_tick(now_ms());
    publish();
    vTaskDelete(NULL);
}

bool don_mando_open(void)
{
    atomic_store(&wanted, true);
    bool no = false;
    if (atomic_compare_exchange_strong(&init_started, &no, true)) {
        atomic_store(&public_state, DON_MANDO_STARTING);
        if (xTaskCreate(start_worker, "don_ble_init", 6144, NULL, 4, NULL) != pdPASS) {
            atomic_store(&fatal, true);
            publish();
            return false;
        }
    }
    if (atomic_load(&fatal)) return false;
    if (don_mando_state()==DON_MANDO_RETRY)atomic_store(&retry_command,true);
    kick();
    return true;
}

bool don_mando_pair(void)
{
    if (!atomic_load(&wanted) || atomic_load(&public_bond) || don_mando_state() == DON_MANDO_ERROR)
        return false;
    atomic_store(&pair_command, true);
    kick();
    return true;
}

void don_mando_close(void)
{
    atomic_store(&pc_mode,false);
    atomic_store(&wanted, false);
    atomic_store(&public_mouse,false);
    don_mando_mouse_clear();
    atomic_store(&stop_command, true);
    atomic_store(&pending_key, 0);
    atomic_store(&public_code, 0);
    atomic_store(&pair_command, false);
    kick();
}

bool don_mando_arrow(bool next)
{
    if (don_mando_state() != DON_MANDO_READY) return false;
    unsigned empty = 0;
    if (!atomic_compare_exchange_strong(&pending_key, &empty, next ? KEY_RIGHT : KEY_LEFT)) return false;
    kick();
    return true;
}

bool don_mando_forget(void)
{
    if (!atomic_load(&runtime_ready) || !atomic_load(&public_bond)) return false;
    atomic_store(&pending_key, 0);
    atomic_store(&forget_command, true);
    kick();
    return true;
}

don_mando_state_t don_mando_state(void)
{
    return atomic_load(&wanted) ? atomic_load(&public_state) : DON_MANDO_OFF;
}
uint32_t don_mando_passkey(void) { return atomic_load(&wanted) ? atomic_load(&public_code) : 0; }
bool don_mando_has_peer(void) { return atomic_load(&public_bond); }
bool don_mando_mouse_ready(void){return atomic_load(&wanted)&&atomic_load(&public_mouse);}
void don_mando_mouse_clear(void)
{
    atomic_store(&mouse_motion,0);
    atomic_store(&mouse_click,0);
}
static int rail(int v){return v < -127 ? -127 : v > 127 ? 127 : v;}
static int signed_octet(unsigned v){v&=255u;return v<128?(int)v:(int)v-256;}
static bool queue_mouse(int dx,int dy,int wheel)
{
    if(!don_mando_mouse_ready())return false;
    dx=rail(dx);dy=rail(dy);wheel=rail(wheel);
    unsigned old=atomic_load(&mouse_motion),next;
    do{
        next=(unsigned)(uint8_t)rail(signed_octet(old)+dx)
             | ((unsigned)(uint8_t)rail(signed_octet(old>>8)+dy)<<8)
             | ((unsigned)(uint8_t)rail(signed_octet(old>>16)+wheel)<<16);
    }while(!atomic_compare_exchange_weak(&mouse_motion,&old,next));
    if(next)kick();
    return true;
}
bool don_mando_mouse_move(int dx,int dy){return queue_mouse(dx,dy,0);}
bool don_mando_mouse_scroll(int delta){return queue_mouse(0,0,delta);}
bool don_mando_mouse_click(bool right)
{
    if(!don_mando_mouse_ready())return false;
    unsigned empty=0;
    if(!atomic_compare_exchange_strong(&mouse_click,&empty,right?2:1))return false;
    kick();
    return true;
}
#else
bool don_pc_excel_begin(bool run){(void)run;return false;}
don_excel_status_t don_pc_excel_result(int32_t *exitcode){if(exitcode)*exitcode=0;return DON_EXCEL_UNKNOWN;}
bool don_pc_begin(unsigned seconds){(void)seconds;return false;}
void don_pc_stop(void){}
don_pc_state_t don_pc_snapshot(don_pc_sample_t *out){if(out)*out=(don_pc_sample_t){0};return DON_PC_NO_PC;}
bool don_mando_open(void) { return false; }
bool don_mando_pair(void) { return false; }
void don_mando_close(void) {}
bool don_mando_arrow(bool next) { (void)next; return false; }
bool don_mando_forget(void) { return false; }
don_mando_state_t don_mando_state(void) { return DON_MANDO_ERROR; }
uint32_t don_mando_passkey(void) { return 0; }
bool don_mando_has_peer(void) { return false; }
bool don_mando_mouse_ready(void){return false;}
void don_mando_mouse_clear(void){}
bool don_mando_mouse_move(int dx,int dy){(void)dx;(void)dy;return false;}
bool don_mando_mouse_scroll(int delta){(void)delta;return false;}
bool don_mando_mouse_click(bool right){(void)right;return false;}
#endif
