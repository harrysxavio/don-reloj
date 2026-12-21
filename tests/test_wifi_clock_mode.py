"""Compile the Wi-Fi lifecycle/mode functions from don_io.c with ESP-IDF fakes."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "firmware/main/don_io.c").read_text()
LOGIC = SOURCE[SOURCE.index("bool don_wifi_clock_only("):SOURCE.index("static bool wifi_apply(")]

STUBS = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
typedef int esp_err_t;
typedef int esp_event_base_t;
typedef int nvs_handle_t;
typedef int wifi_init_config_t;
struct timeval { int dummy; };
typedef struct {struct{uint8_t ssid[32],password[64];struct{int authmode;}threshold;}sta;} wifi_config_t;
typedef struct {uint8_t ssid[33];} wifi_ap_record_t;
typedef struct {bool wait_for_sync;void (*sync_cb)(struct timeval *);} esp_sntp_config_t;
typedef struct {uint8_t ssid[32],password[64];} DonWifiStore;
enum {ESP_OK=0,WIFI_EVENT,IP_EVENT,ESP_EVENT_ANY_ID,WIFI_EVENT_STA_START,WIFI_EVENT_STA_CONNECTED,
      WIFI_EVENT_STA_DISCONNECTED,IP_EVENT_STA_GOT_IP,CONNECTED,WIFI_STORAGE_RAM,WIFI_MODE_STA,WIFI_IF_STA,
      WIFI_AUTH_OPEN,WIFI_AUTH_WPA2_PSK,NVS_READONLY};
#define WIFI_INIT_CONFIG_DEFAULT() 123
#define ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(count,list) (esp_sntp_config_t){0}
static void check_log(int a,const char *a1,const char *a2,const char *a3){(void)a;(void)a1;(void)a2;(void)a3;}
#define ESP_LOGW(a,b,c) check_log(0,a,b,c)
static bool sntp_started;
static atomic_bool rtc_sync_requested,wifi_started,station_ready,wifi_pending,wifi_stack_ready,wifi_clock_only_mode;
static atomic_bool wifi_events_armed,wifi_link_associated;
static atomic_uint wifi_join_at;
static wifi_config_t wifi_previous,wifi_candidate;
static unsigned net, bits, timers, inits, starts, stops, connects, clears, loads, queues, cancels;
static bool stack_on, associated, scan, fail_start, fail_stop, have_save=true;
static wifi_config_t driver_config;
static DonWifiStore saved;
static void submit(int kind,int id);
static unsigned wifi_clock(void){return 123;}
static void wifi_retry_queue(bool manual){(void)manual;queues++;}
static void wifi_retry_clear(void){clears++;}
static void wifi_retry_cancel(void){cancels++;}
static bool don_wifi_scan_active(void){return scan;}
static unsigned xEventGroupCreate(void){return 1;}
static unsigned xEventGroupGetBits(unsigned g){assert(g==1);return bits;}
static void xEventGroupSetBits(unsigned g,unsigned b){assert(g==1);bits|=b;}
static void xEventGroupClearBits(unsigned g,unsigned b){assert(g==1);bits&=~b;}
static const char *esp_err_to_name(esp_err_t e){return e?"FAILED":"ESP_OK";}
static void don_mem_log(const char *s){assert(!strcmp(s,"wifi_ip"));}
static int esp_netif_init(void){return ESP_OK;}
static int esp_event_loop_create_default(void){return ESP_OK;}
static int esp_netif_create_default_wifi_sta(void){return 1;}
static esp_err_t esp_wifi_init(const int *cfg){assert(*cfg==123);inits++;return ESP_OK;}
static esp_err_t esp_wifi_set_mode(int m){assert(m==WIFI_MODE_STA);return ESP_OK;}
static esp_err_t esp_wifi_set_storage(int m){assert(m==WIFI_STORAGE_RAM);return ESP_OK;}
static esp_err_t esp_event_handler_register(int event,int id,void (*cb)(void *,int,int32_t,void *),void *arg){
    assert((event==WIFI_EVENT||event==IP_EVENT)&&id&&cb&&!arg);return ESP_OK;
}
static esp_err_t esp_wifi_start(void){
    assert(!stack_on);starts++;
    if(fail_start)return -1;
    stack_on=true;
    /* Simulate delayed old GOT_IP followed by a new driver-start event. */
    submit(IP_EVENT,IP_EVENT_STA_GOT_IP);
    submit(WIFI_EVENT,WIFI_EVENT_STA_START);
    return ESP_OK;
}
static esp_err_t esp_wifi_stop(void){
    assert(stack_on);stops++;
    if(fail_stop)return -1;
    stack_on=associated=false;
    /* Queued disconnect/IP notifications must not reconnect or mark online. */
    submit(WIFI_EVENT,WIFI_EVENT_STA_DISCONNECTED);
    submit(IP_EVENT,IP_EVENT_STA_GOT_IP);
    memset(&driver_config,0,sizeof(driver_config)); /* model losing RAM driver cfg */
    return ESP_OK;
}
static esp_err_t esp_wifi_connect(void){assert(stack_on);connects++;return ESP_OK;}
static esp_err_t esp_wifi_sta_get_ap_info(wifi_ap_record_t *o){(void)o;return associated?ESP_OK:-1;}
static esp_err_t esp_wifi_set_config(int i,wifi_config_t *c){assert(i==WIFI_IF_STA);driver_config=*c;return ESP_OK;}
static esp_err_t esp_netif_sntp_init(const esp_sntp_config_t *c){assert(!c->wait_for_sync&&c->sync_cb);timers++;return ESP_OK;}
static esp_err_t esp_netif_sntp_start(void){return ESP_OK;}
static int nvs_open(const char *n,int mode,nvs_handle_t *h){assert(!strcmp(n,"don_demo")&&mode==NVS_READONLY);*h=1;return ESP_OK;}
static int nvs_get_blob(nvs_handle_t h,const char *key,void *buf,size_t *n){
    assert(h==1);
    if(!strcmp(key,"wifi_station")&&have_save){assert(*n==sizeof(saved));memcpy(buf,&saved,*n);loads++;return ESP_OK;}
    return -1;
}
static void nvs_close(nvs_handle_t h){assert(h==1);}
'''

SCENARIOS = r'''
static void submit(int kind,int id){wifi_event(NULL,kind,id,NULL);}
static void link_up(void){
    associated=true;
    submit(WIFI_EVENT,WIFI_EVENT_STA_CONNECTED);
    submit(IP_EVENT,IP_EVENT_STA_GOT_IP);
    assert(don_online()&&timers==1);
}
int main(void){
    strcpy((char *)saved.ssid,"Red guardada");
    strcpy((char *)saved.password,"clave-de-prueba");

    /* Boot already in Solo reloj: initialize stack once, no RF start. */
    assert(don_wifi_clock_mode(true));
    don_wifi_start();
    assert(don_wifi_clock_only()&&inits==1&&starts==0&&connects==0&&!don_online());
    assert(don_wifi_clock_mode(true)&&stops==0);
    assert(don_wifi_clock_mode(false));
    assert(!don_wifi_clock_only()&&starts==1&&connects==1&&loads==1);
    assert(!don_online()&&!strcmp((char *)driver_config.sta.ssid,"Red guardada"));
    submit(IP_EVENT,IP_EVENT_STA_GOT_IP); /* new START but no association yet */
    assert(!don_online());
    link_up();
    assert(don_wifi_clock_mode(false)&&starts==1&&connects==1);

    /* A failed stop must not strand the UI in clock-only mode. */
    fail_stop=true;
    assert(!don_wifi_clock_mode(true)&&!don_wifi_clock_only()&&don_online());
    fail_stop=false;
    atomic_store(&wifi_pending,true); /* a trial network was not yet committed */
    strcpy((char *)wifi_candidate.sta.ssid,"No confirmada");
    assert(don_wifi_clock_mode(true)&&stops==2&&!wifi_pending&&!don_online());
    assert(!wifi_candidate.sta.ssid[0]&&!wifi_previous.sta.ssid[0]);
    submit(WIFI_EVENT,WIFI_EVENT_STA_START);
    submit(WIFI_EVENT,WIFI_EVENT_STA_CONNECTED);
    submit(WIFI_EVENT,WIFI_EVENT_STA_DISCONNECTED);
    submit(IP_EVENT,IP_EVENT_STA_GOT_IP);
    don_wifi_scan_on_finished();
    assert(connects==1&&queues==0&&timers==1&&!don_online());
    assert(don_wifi_clock_mode(true)&&stops==2);

    /* Failed restart keeps clock-only active and can retry. */
    fail_start=true;
    assert(!don_wifi_clock_mode(false)&&!don_wifi_clock_only()&&starts==2&&!don_online());
    fail_start=false;
    assert(don_wifi_clock_mode(false)&&!don_wifi_clock_only()&&starts==3&&connects==2);
    assert(!strcmp((char *)driver_config.sta.password,"clave-de-prueba"));
    assert(inits==1&&loads==3&&clears>=5&&cancels==1);
    link_up();
    assert(don_wifi_clock_mode(true)&&stops==3);
    have_save=false;
    assert(don_wifi_clock_mode(false)&&starts==4&&connects==2); /* no saved network */
    assert(!station_ready&&!don_online());
    puts("Solo reloj: deferred boot, RF stop/start, saved credentials, stale events and idempotency OK");
}
'''

with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    source = folder / "test.c"
    source.write_text(STUBS + LOGIC + SCENARIOS)
    exe = folder / "test"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", str(source), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
