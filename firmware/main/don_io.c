#include "don_io.h"
#include "don_books_sd.h"
#include "don_clock_rtc.h"
#include "don_power_key.h"
#include "don_memory.h"
#include "don_wire.h"
#include "don_wav.h"
#include "don_mic_level.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bsp/esp-bsp.h"
#include "esp_codec_dev.h"
#include "don_audio_bus.h"
#include "esp_random.h"
#include "freertos/task.h"
#include "esp_crt_bundle.h"
#if __has_include("don_phone_pairing.h")
#include "don_phone_pairing.h"
#else
#define DON_PHONE_TOKEN ""
#endif
#include "lwip/inet.h"
#include "cJSON.h"
#include "nvs.h"
#include <time.h>
#include <strings.h>
#include <stdatomic.h>
#include "esp_event.h"
#include "esp_timer.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_tls_errors.h"
#include "mbedtls/platform.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
#include "don_wifi_scan.h"
#include "don_tts.h"
#include "don_spoken_chunk.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#if __has_include("don_config.h")
#include "don_config.h"
#else
#define DON_API_URL ""
#define DON_TOKEN ""
#endif
#define CONNECTED BIT0
static EventGroupHandle_t net;
static bool sntp_started;
static atomic_bool rtc_sync_requested;
static _Atomic bool wifi_started;
static atomic_bool wifi_stack_ready, wifi_clock_only_mode, wifi_events_armed, wifi_link_associated;
static _Atomic bool station_ready;
static atomic_bool wifi_pending;
static bool previous_ready;
static wifi_config_t wifi_previous,wifi_candidate;
typedef struct { uint8_t ssid[32]; uint8_t password[64]; } DonWifiStore;
static atomic_uint wifi_join_at;
static atomic_int battery_level=-1;
static unsigned wifi_clock(void){return (unsigned)(esp_timer_get_time()/1000);}
#include "don_wifi_backoff.inc"
don_wifi_state_t don_wifi_state(void)
{
    if(don_wifi_clock_only()||!wifi_started)return DON_WIFI_OFF;
    if(don_online())return DON_WIFI_OK;
    unsigned since=atomic_load(&wifi_join_at);
    return station_ready&&since&&wifi_clock()-since<12000U?DON_WIFI_JOINING:DON_WIFI_OFF;
}
int don_battery_percent(void){return atomic_load(&battery_level);}
static atomic_uint power_presses;
static bool pmu_read(void *dev,uint8_t reg,uint8_t *value)
{
    return i2c_master_transmit_receive(dev,&reg,1,value,1,25)==ESP_OK;
}
static bool pmu_write(void *dev,uint8_t reg,uint8_t value)
{
    uint8_t data[]={reg,value};
    return i2c_master_transmit(dev,data,sizeof(data),25)==ESP_OK;
}
static void pmu_worker(void *unused)
{
    (void)unused;
    i2c_master_dev_handle_t device=NULL;
    const i2c_device_config_t cfg={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=0x34,.scl_speed_hz=100000};
    bool armed=false,read_battery=true;
    TickType_t battery_at=0;
    for(;;){
        if(atomic_exchange(&rtc_sync_requested,false))(void)don_clock_rtc_save();
        if(!device){
            i2c_master_bus_handle_t bus=bsp_i2c_get_handle();
            if(!bus||i2c_master_bus_add_device(bus,&cfg,&device)!=ESP_OK){
                vTaskDelay(pdMS_TO_TICKS(1000));continue;
            }
        }
        if(!armed)armed=don_power_arm(device,pmu_read,pmu_write);
        else if(don_power_short_press(device,pmu_read,pmu_write))atomic_fetch_add(&power_presses,1u);
        const TickType_t now=xTaskGetTickCount();
        if(read_battery||now-battery_at>=pdMS_TO_TICKS(20000)){
            uint8_t raw=0;
            int level=pmu_read(device,0,&raw)&&(raw&8u)&&pmu_read(device,0xA4,&raw)&&raw<=100?
                      (int)raw:-1;
            atomic_store(&battery_level,level);
            battery_at=now;read_battery=false;
        }
        vTaskDelay(pdMS_TO_TICKS(armed?65:500));
    }
}
void don_pmu_start(void)
{
    if(xTaskCreate(pmu_worker,"don_pmu",3072,NULL,3,NULL)!=pdPASS)
        ESP_LOGW("don_pmu","No se pudo iniciar el boton PWR.");
}
bool don_take_power_toggle(void){return (atomic_exchange(&power_presses,0u)&1u)!=0;}

bool don_has_config(void) { return sizeof(DON_PHONE_TOKEN)==49; }
bool don_sheets_configured(void)
{
    const size_t n=strlen(DON_API_URL);
    return n>38 && !strncmp(DON_API_URL,"https://script.google.com/macros/s/",sizeof("https://script.google.com/macros/s/")-1) &&
        !strcmp(DON_API_URL+n-5,"/exec") && strlen(DON_TOKEN)==48 &&
        strspn(DON_TOKEN,"0123456789abcdef")==48;
}
bool don_wifi_clock_only(void){return atomic_load(&wifi_clock_only_mode);}
bool don_online(void){return !don_wifi_clock_only()&&wifi_started&&net&&(xEventGroupGetBits(net)&CONNECTED);}

static void clock_sntp_synced(struct timeval *tv)
{
    (void)tv;
    atomic_store(&rtc_sync_requested,true);
}
static void wifi_event(void *arg,esp_event_base_t base,int32_t id,void *data)
{
    (void)arg; (void)data;
    if(don_wifi_clock_only()||!wifi_started)return;
    if(base==WIFI_EVENT&&id==WIFI_EVENT_STA_START){
        atomic_store(&wifi_events_armed,true);
        wifi_retry_clear();
        if(station_ready){
            atomic_store(&wifi_join_at,wifi_clock());
            if(esp_wifi_connect()!=ESP_OK)wifi_retry_queue(false);
        }
        return;
    }
    /* During re-entry, discard old IP/disconnect events until the new
       WIFI_EVENT_STA_START. Accept IP only after station association. */
    if(!atomic_load(&wifi_events_armed))return;
    if(base==WIFI_EVENT&&id==WIFI_EVENT_STA_CONNECTED){
        atomic_store(&wifi_link_associated,true);
        wifi_retry_cancel();
    }
    if(base==WIFI_EVENT&&id==WIFI_EVENT_STA_DISCONNECTED) {
        atomic_store(&wifi_link_associated,false);
        xEventGroupClearBits(net,CONNECTED);
        if(station_ready&&!don_wifi_scan_active())wifi_retry_queue(atomic_load(&wifi_pending));
    }
    if(base==IP_EVENT&&id==IP_EVENT_STA_GOT_IP&&atomic_load(&wifi_link_associated)) {
        wifi_retry_clear();
        don_mem_log("wifi_ip");
        xEventGroupSetBits(net,CONNECTED);
        atomic_store(&wifi_join_at,0);
        if(!sntp_started) {
            esp_sntp_config_t cfg=ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(2,
                ESP_SNTP_SERVER_LIST("time.google.com","time.cloudflare.com"));
            cfg.wait_for_sync=false;
            cfg.sync_cb=clock_sntp_synced;
            sntp_started=esp_netif_sntp_init(&cfg)==ESP_OK;
        }else if(time(NULL)<=1700000000){
            (void)esp_netif_sntp_start();
        }
    }
}
static void wifi_load_station(void)
{
    wifi_config_t sta={0};
    nvs_handle_t h;
    if(nvs_open("don_demo",NVS_READONLY,&h)==ESP_OK) {
        size_t ns=sizeof(sta.sta.ssid),np=sizeof(sta.sta.password);
        DonWifiStore stored;
        size_t size=sizeof(stored);
        if(nvs_get_blob(h,"wifi_station",&stored,&size)==ESP_OK&&size==sizeof(stored)){
            memcpy(sta.sta.ssid,stored.ssid,sizeof(sta.sta.ssid));
            memcpy(sta.sta.password,stored.password,sizeof(sta.sta.password));
            memset(&stored,0,sizeof(stored));
        }else if(nvs_get_blob(h,"wifi_ssid",sta.sta.ssid,&ns)!=ESP_OK ||
           nvs_get_blob(h,"wifi_pass",sta.sta.password,&np)!=ESP_OK) memset(&sta,0,sizeof(sta));
        nvs_close(h);
    }
    sta.sta.threshold.authmode=sta.sta.password[0]?WIFI_AUTH_WPA2_PSK:WIFI_AUTH_OPEN;
    station_ready=sta.sta.ssid[0]&&esp_wifi_set_config(WIFI_IF_STA,&sta)==ESP_OK;
    memset(&sta,0,sizeof(sta));
}
static bool wifi_start_driver(void)
{
    wifi_retry_clear();
    atomic_store(&wifi_events_armed,false);
    atomic_store(&wifi_link_associated,false);
    atomic_store(&wifi_join_at,0);
    xEventGroupClearBits(net,CONNECTED);
    wifi_load_station(); /* Re-read only the last confirmed network from NVS. */
    wifi_started=true; /* STA_START may dispatch before esp_wifi_start returns. */
    const esp_err_t err=esp_wifi_start();
    if(err==ESP_OK)return true;
    wifi_started=false;
    ESP_LOGW("don_wifi","Wi-Fi no pudo iniciar: %s",esp_err_to_name(err));
    return false;
}
bool don_wifi_clock_mode(bool enabled)
{
    if(enabled==don_wifi_clock_only()){
        if(!enabled&&atomic_load(&wifi_stack_ready)&&!wifi_started)return wifi_start_driver();
        return true;
    }
    atomic_store(&wifi_clock_only_mode,enabled);
    if(!atomic_load(&wifi_stack_ready))return true; /* persisted flag before boot init */

    if(enabled){
        if(wifi_started){
            /* Gate event handlers before stopping. Other tasks see offline now. */
            const esp_err_t err=esp_wifi_stop();
            if(err!=ESP_OK){
                atomic_store(&wifi_clock_only_mode,false);
                ESP_LOGW("don_wifi","Wi-Fi no pudo detenerse: %s",esp_err_to_name(err));
                if(station_ready&&!don_online())wifi_retry_queue(atomic_load(&wifi_pending));
                return false;
            }
        }
        wifi_started=false;
        atomic_store(&wifi_events_armed,false);
        atomic_store(&wifi_link_associated,false);
        atomic_store(&wifi_join_at,0);
        wifi_retry_clear();
        xEventGroupClearBits(net,CONNECTED);
        atomic_store(&wifi_pending,false);
        memset(&wifi_candidate,0,sizeof(wifi_candidate));
        memset(&wifi_previous,0,sizeof(wifi_previous));
        return true;
    }
    /* Even if the radio fails, leave clock-only and let Don work offline. */
    return wifi_start_driver();
}
void don_wifi_start(void)
{
    if(esp_netif_init()!=ESP_OK || esp_event_loop_create_default()!=ESP_OK) return;
    if(!esp_netif_create_default_wifi_sta()) return;
    net=xEventGroupCreate();
    if(!net) return;
    wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();
    if(esp_wifi_init(&cfg)!=ESP_OK || esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK) return;
    if(esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,wifi_event,NULL)!=ESP_OK ||
       esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,wifi_event,NULL)!=ESP_OK) return;
    if(esp_wifi_set_mode(WIFI_MODE_STA)!=ESP_OK) return;
    atomic_store(&wifi_stack_ready,true);
    if(!don_wifi_clock_only())(void)wifi_start_driver();
}
void don_wifi_scan_on_finished(void)
{
    wifi_ap_record_t ap;
    if(!don_wifi_clock_only()&&wifi_started&&atomic_load(&wifi_events_armed)&&
       station_ready&&esp_wifi_sta_get_ap_info(&ap)!=ESP_OK){
        wifi_retry_clear();
        atomic_store(&wifi_join_at,wifi_clock());
        if(esp_wifi_connect()!=ESP_OK)wifi_retry_queue(atomic_load(&wifi_pending));
    }
}
static bool wifi_apply(wifi_config_t *sta,bool ready)
{
    station_ready=false;
    atomic_store(&wifi_link_associated,false);
    wifi_retry_clear();
    (void)esp_wifi_disconnect();
    xEventGroupClearBits(net,CONNECTED);
    if(esp_wifi_set_config(WIFI_IF_STA,sta)!=ESP_OK)return false;
    if(ready){
        atomic_store(&wifi_join_at,wifi_clock());
        station_ready=true;
        if(esp_wifi_connect()!=ESP_OK)wifi_retry_queue(atomic_load(&wifi_pending));
    }else atomic_store(&wifi_join_at,0);
    return true;
}
bool don_wifi_configure(const char *ssid,const char *password)
{
    if(!ssid||!password)return false;
    size_t ns=strlen(ssid),np=strlen(password);
    if(don_wifi_clock_only()||!wifi_started||atomic_load(&wifi_pending)||don_wifi_scan_active()||ns<1||ns>32||(np&&np<8)||np>63)return false;
    if(esp_wifi_get_config(WIFI_IF_STA,&wifi_previous)!=ESP_OK)return false;
    previous_ready=station_ready;
    wifi_candidate=(wifi_config_t){0};
    memcpy(wifi_candidate.sta.ssid,ssid,ns);memcpy(wifi_candidate.sta.password,password,np);
    wifi_candidate.sta.threshold.authmode=np?WIFI_AUTH_WPA2_PSK:WIFI_AUTH_OPEN;
    atomic_store(&wifi_pending,true);
    if(!wifi_apply(&wifi_candidate,true)){
        atomic_store(&wifi_pending,false);
        (void)wifi_apply(&wifi_previous,previous_ready);
        memset(&wifi_candidate,0,sizeof(wifi_candidate));memset(&wifi_previous,0,sizeof(wifi_previous));
        return false;
    }
    return true;
}
bool don_wifi_candidate_online(void)
{
    wifi_ap_record_t ap;
    return atomic_load(&wifi_pending)&&don_online()&&esp_wifi_sta_get_ap_info(&ap)==ESP_OK&&
        !strncmp((const char *)ap.ssid,(const char *)wifi_candidate.sta.ssid,32);
}
bool don_wifi_finish_join(bool commit)
{
    if(!atomic_load(&wifi_pending))return false;
    bool ok=false;
    if(commit&&don_wifi_candidate_online()){
        nvs_handle_t h;
        if(nvs_open("don_demo",NVS_READWRITE,&h)==ESP_OK){
            DonWifiStore dst;
            memcpy(dst.ssid,wifi_candidate.sta.ssid,sizeof(dst.ssid));
            memcpy(dst.password,wifi_candidate.sta.password,sizeof(dst.password));
            ok=nvs_set_blob(h,"wifi_station",&dst,sizeof(dst))==ESP_OK&&nvs_commit(h)==ESP_OK;
            memset(&dst,0,sizeof(dst));nvs_close(h);
        }
    }
    atomic_store(&wifi_pending,false);
    if(!ok)(void)wifi_apply(&wifi_previous,previous_ready);
    memset(&wifi_candidate,0,sizeof(wifi_candidate));memset(&wifi_previous,0,sizeof(wifi_previous));
    return ok;
}

bool don_record(uint8_t **wav,size_t *length,unsigned *peak,don_voice_progress_t progress,bool (*stop)(void),don_wave_progress_t wave)
{
    enum { rate=16000, block=512 };
    const unsigned blocks=stop?625:125;
    static esp_codec_dev_handle_t mic;
    const size_t bytes=44+2*block*blocks;
    int16_t stereo[block*2],mono[block];
    don_mic_mix_t mix={0};
    uint8_t *buf=heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    *wav=NULL; *length=0; *peak=0;
    if(!buf) return false;
    if(progress&&!progress(DON_PHASE_PREPARE,0,0)) { free(buf); return false; }
    if(!mic)mic=don_codec(false);
    esp_codec_dev_sample_info_t cfg={.sample_rate=rate,.channel=2,.bits_per_sample=16};
    if(!mic){free(buf);return false;}
    if(esp_codec_dev_open(mic,&cfg)!=ESP_CODEC_DEV_OK){esp_codec_dev_close(mic);free(buf);return false;}
    unsigned written=0;
    bool ok=esp_codec_dev_set_in_gain(mic,25.0f)==ESP_CODEC_DEV_OK;
    // Drain one block after opening; write only four seconds following the explicit tap.
    if(ok&&esp_codec_dev_read(mic,stereo,sizeof(stereo))!=ESP_OK)ok=false;
    if(ok&&progress&&!progress(DON_PHASE_RECORD,0,0)) ok=false;
    for(unsigned k=0;ok&&k<blocks;k++) {
        if(stop&&stop()) break;
        if(esp_codec_dev_read(mic,stereo,sizeof(stereo))!=ESP_OK) { ok=false; break; }
        don_mic_mono(&mix,stereo,mono,block);
        unsigned level=0;
        int16_t min=INT16_MAX,max=INT16_MIN;
        for(unsigned j=0;j<block;j++) {
            int16_t s=mono[j];
            if(wave){
                if(s<min)min=s;
                if(s>max)max=s;
                if((j&63u)==63u){wave(min,max);min=INT16_MAX;max=INT16_MIN;}
            }
            unsigned p=(unsigned)(s<0?-(int)s:s);
            if(p>*peak) *peak=p;
            if(p>level) level=p;
            unsigned ix=44+2*(k*block+j);
            buf[ix]=(uint8_t)s; buf[ix+1]=(uint8_t)((uint16_t)s>>8);
        }
        written=k+1;
        if(progress&&!progress(DON_PHASE_RECORD,written,level)) ok=false;
    }
    if(esp_codec_dev_close(mic)!=ESP_CODEC_DEV_OK)ok=false;
    if(!ok||written<8) { free(buf); return false; }
    const unsigned gain=don_mic_normalize(buf+44,(size_t)block*written);
    *peak=*peak*gain/256u;
    don_wav_header(buf,rate,block*written);
    *wav=buf; *length=44+2*block*written;
    return true;
}

static esp_codec_dev_handle_t speaker;
static bool speaker_start(unsigned volume)
{
    if(!volume)return false;
    if(!speaker)speaker=don_codec(true);
    if(!speaker){ESP_LOGW("don_audio","No se pudo inicializar ES8311");return false;}
    esp_codec_dev_sample_info_t cfg={.sample_rate=16000,.channel=2,.bits_per_sample=16};
    int rc=esp_codec_dev_open(speaker,&cfg);
    if(rc!=ESP_CODEC_DEV_OK){ESP_LOGW("don_audio","No se pudo abrir ES8311: %d",rc);esp_codec_dev_close(speaker);return false;}
    rc=esp_codec_dev_set_out_vol(speaker,volume>100?100:(int)volume);
    if(rc!=ESP_CODEC_DEV_OK)
        ESP_LOGW("don_audio","No se pudo ajustar volumen: %d",rc);
    else{
        rc=esp_codec_dev_set_out_mute(speaker,false);
        if(rc==ESP_CODEC_DEV_OK)return true;
        ESP_LOGW("don_audio","No se pudo quitar el silencio del altavoz: %d",rc);
    }
    esp_codec_dev_close(speaker);return false;
}
static bool play_tone(unsigned kind,unsigned volume)
{
    const bool error=kind==1,review=kind==2;
    if(!speaker_start(volume))return false;
    bool ok=true;
    int16_t frames[160*2];
    for(unsigned b=0;ok&&b<(error?42U:review?53U:22U);b++) {
        const unsigned note=error?b/14:0;
        const unsigned period=review?(b<16?32:b<34?24:18):error?(note==0?16:note==1?23:38):(b<10?23:17);
        const unsigned tblock=review?b%18:error?b%14:b%11;
        for(unsigned j=0;j<160;j++) {
            const unsigned t=tblock*160+j;
            unsigned amp=t<160?t:t>=1280?(1760-(t<1760?t:1760))/3:160;
            if((error||review)&&t>=1440)amp=0;
            const int16_t x=(t%period<period/2?1:-1)*(int16_t)(amp*(error?32:20));
            frames[2*j]=x;frames[2*j+1]=x;
        }
        if(esp_codec_dev_write(speaker,frames,sizeof(frames))!=ESP_CODEC_DEV_OK)ok=false;
    }
    return esp_codec_dev_close(speaker)==ESP_CODEC_DEV_OK&&ok;
}

bool don_play_tone(bool error,unsigned volume){return play_tone(error?1:0,volume);}
bool don_play_review_tone(unsigned volume){return play_tone(2,volume);}
static bool speaker_samples(const int16_t *mono,size_t n,void *ctx)
{
    (void)ctx;int16_t frames[160*2];
    for(size_t k=0;k<n;){
        size_t len=n-k>160?160:n-k;
        for(size_t i=0;i<len;i++)frames[i*2]=frames[i*2+1]=mono[k+i];
        if(esp_codec_dev_write(speaker,frames,len*4)!=ESP_CODEC_DEV_OK)return false;
        k+=len;
    }
    return true;
}
/* Only plays the canonical 16 kHz, 16-bit mono WAV produced by don_record.
   Keep amplitude unchanged: this is a diagnosis, not a volume correction. */
bool don_play_recording(const uint8_t *wav,size_t len,unsigned volume,bool (*cancel)(void))
{
    if(!wav||len<46||len>44+2*16000*4||(len&1))return false;
    uint8_t header[44];
    don_wav_header(header,16000,(uint32_t)((len-44)/2));
    if(memcmp(header,wav,sizeof(header))||(cancel&&cancel())||!speaker_start(volume))return false;
    bool ok=true;
    int16_t mono[128];
    for(size_t pos=44;ok&&pos<len&&!(cancel&&cancel());){
        size_t n=(len-pos)/2;
        if(n>128)n=128;
        for(size_t i=0;i<n;i++,pos+=2){
            unsigned v=(unsigned)wav[pos]|((unsigned)wav[pos+1]<<8);
            mono[i]=(int16_t)(v>=32768?(int)v-65536:(int)v);
        }
        ok=speaker_samples(mono,n,NULL);
    }
    /* The DMA queue can still contain the last syllable. Flush it with silence. */
    memset(mono,0,sizeof(mono));
    for(unsigned i=0;ok&&i<8&&!(cancel&&cancel());i++)
        ok=speaker_samples(mono,128,NULL);
    return esp_codec_dev_close(speaker)==ESP_CODEC_DEV_OK&&ok&&!(cancel&&cancel());
}

/* Assets are checked as canonical mono PCM before the codec is opened.
   For the SD, consume 256-byte blocks, never load a narrated scene into RAM. */
static uint32_t wav_u32(const uint8_t *p)
{
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static bool media_header(const uint8_t *p,size_t max_bytes,size_t *bytes)
{
    uint32_t n=wav_u32(p+40);
    if(n<2||n>max_bytes||(n&1))return false;
    uint8_t expected[44];don_wav_header(expected,16000,n/2);
    if(memcmp(expected,p,sizeof(expected)))return false;
    *bytes=n;return true;
}
static don_media_result_t media_pcm(const uint8_t *samples,FILE *file,size_t bytes,
                                    unsigned volume,unsigned speed,bool (*cancel)(void))
{
    if(cancel&&cancel())return DON_MEDIA_STOPPED;
    if(!speaker_start(volume))return DON_MEDIA_OUTPUT_FAILED;
    don_media_result_t result=DON_MEDIA_OK;
    uint8_t raw[256];int16_t mono[128]={0};
    if(speed!=85&&speed!=115)speed=100;
    /* Start with 40 ms of silence so opening the DAC/amp does not eat an attack.
       Stream at 16 kHz; narrations use linear interpolation between samples.
       Effects do not change speed. No story-sized allocation. */
    for(unsigned i=0;i<5;i++){
        if(cancel&&cancel()){result=DON_MEDIA_STOPPED;break;}
        if(!speaker_samples(mono,128,NULL)){result=DON_MEDIA_OUTPUT_FAILED;break;}
    }
    int previous=0;
    unsigned phase=0,used=0;
    while(bytes&&result==DON_MEDIA_OK){
        if(cancel&&cancel()){result=DON_MEDIA_STOPPED;break;}
        const size_t n=bytes>sizeof(raw)?sizeof(raw):bytes;
        if(file&&fread(raw,1,n,file)!=n){result=DON_MEDIA_INVALID;break;}
        const uint8_t *p=file?raw:samples;
        for(size_t i=0;i<n/2&&result==DON_MEDIA_OK;i++){
            const unsigned v=(unsigned)p[i*2]|((unsigned)p[i*2+1]<<8);
            const int x=v>=32768?(int)v-65536:(int)v;
            if(speed==100){
                mono[used++]=(int16_t)x;
                if(used==128){
                    if(!speaker_samples(mono,128,NULL))result=DON_MEDIA_OUTPUT_FAILED;
                    used=0;
                }
            }else{
                while(phase<100){
                    mono[used++]=(int16_t)((previous*(100-(int)phase)+x*(int)phase)/100);
                    phase+=speed;
                    if(used==128){
                        if(!speaker_samples(mono,128,NULL)){result=DON_MEDIA_OUTPUT_FAILED;break;}
                        used=0;
                    }
                }
                phase-=100;
                previous=x;
            }
        }
        if(!file)samples+=n;
        bytes-=n;
    }
    if(result==DON_MEDIA_OK&&used&&!speaker_samples(mono,used,NULL))result=DON_MEDIA_OUTPUT_FAILED;
    memset(mono,0,sizeof(mono));
    for(unsigned i=0;result==DON_MEDIA_OK&&i<8;i++){
        if(cancel&&cancel())result=DON_MEDIA_STOPPED;
        else if(!speaker_samples(mono,128,NULL))result=DON_MEDIA_OUTPUT_FAILED;
    }
    if(esp_codec_dev_close(speaker)!=ESP_CODEC_DEV_OK&&result==DON_MEDIA_OK)result=DON_MEDIA_OUTPUT_FAILED;
    return result;
}
#define DON_ASSET_LINK(name) \
    extern const uint8_t name##_start[] asm("_binary_" #name "_wav_start"); \
    extern const uint8_t name##_end[] asm("_binary_" #name "_wav_end")
DON_ASSET_LINK(whip);DON_ASSET_LINK(zap);DON_ASSET_LINK(boing);DON_ASSET_LINK(duck);DON_ASSET_LINK(tada);
DON_ASSET_LINK(pop);DON_ASSET_LINK(knocks);DON_ASSET_LINK(wind);DON_ASSET_LINK(bricks);DON_ASSET_LINK(pig);DON_ASSET_LINK(rimshot);DON_ASSET_LINK(trombone);
#define DON_ASSET_ITEM(n) {n##_start,n##_end}
typedef struct {const uint8_t *start,*end;} don_wav_asset_t;

static don_media_result_t media_embedded(don_wav_asset_t wav,size_t max_pcm,unsigned volume,bool (*cancel)(void))
{
    const size_t len=(uintptr_t)wav.end-(uintptr_t)wav.start;
    size_t payload;
    if(len<46||!media_header(wav.start,max_pcm,&payload)||payload!=len-44)return DON_MEDIA_INVALID;
    return media_pcm(wav.start+44,NULL,payload,volume,100,cancel);
}
don_media_result_t don_play_effect(unsigned effect,unsigned volume,bool (*cancel)(void))
{
    static const don_wav_asset_t effects[DON_SFX_COUNT]={
        DON_ASSET_ITEM(whip), DON_ASSET_ITEM(zap), DON_ASSET_ITEM(boing), DON_ASSET_ITEM(duck),
        DON_ASSET_ITEM(tada), DON_ASSET_ITEM(pop), DON_ASSET_ITEM(knocks), DON_ASSET_ITEM(wind),
        DON_ASSET_ITEM(bricks), DON_ASSET_ITEM(pig), DON_ASSET_ITEM(rimshot), DON_ASSET_ITEM(trombone)
    };
    if(effect>=DON_SFX_COUNT)return DON_MEDIA_INVALID;
    /* ESP Codec Dev maps the UI percentage from -50 to 0 dB. A
       short effect at 40% was attenuated by 30 dB. Preserve true mute,
       and use a gentler curve for short clips (40% now maps to -18 dB). */
    if(volume<100){
        const unsigned headroom=volume<50?volume:100-volume;
        volume+=headroom*3/5;
    }
    return media_embedded(effects[effect],4*16000*2,volume,cancel);
}
/* Map the previous story player to SD effects instead of embedding a second copy. */
don_media_result_t don_play_story_effect(unsigned effect,unsigned volume,bool (*cancel)(void))
{
    unsigned scene;
    switch(effect){
        case 9: scene=1;break;
        case 7: scene=2;break;
        case 6: scene=3;break;
        case 8:case 10: scene=4;break;
        case 4: scene=5;break;
        default:return DON_MEDIA_INVALID;
    }
    return don_play_sd_book(DON_BOOK_CERDITOS,scene,DON_BOOK_FX_A,volume,cancel);
}
don_media_result_t don_play_scene(unsigned scene,unsigned volume,unsigned speed,bool (*cancel)(void))
{
    const size_t max_pcm=30*16000*2;
    if(scene<1||scene>DON_STORY_PREVIEW)return DON_MEDIA_INVALID;
    if(cancel&&cancel())return DON_MEDIA_STOPPED;
    /* The USB loader and manual alternative both use Don/Voz.
       Do not pick up the original narrator from Don/Cerditos. */
    char path[80];
    snprintf(path,sizeof(path),"%s/Don/Voz/%02u.wav",BSP_SD_MOUNT_POINT,scene);
    FILE *f=fopen(path,"rb");
    if(f){
        uint8_t header[44];
        size_t bytes;
        if(fread(header,1,sizeof(header),f)==sizeof(header)&&media_header(header,max_pcm,&bytes)&&
           fseek(f,0,SEEK_END)==0&&ftell(f)==(long)(sizeof(header)+bytes)&&
           fseek(f,sizeof(header),SEEK_SET)==0){
            const don_media_result_t override=media_pcm(NULL,f,bytes,volume,speed,cancel);
            fclose(f);
            return override;
        }
        fclose(f); /* Missing or incomplete override: use the built-in audio. */
    }
    return DON_MEDIA_MISSING;
}
don_media_result_t don_play_sd_book(unsigned book,unsigned scene,unsigned variant,unsigned volume,bool (*cancel)(void))
{
    if(cancel&&cancel())return DON_MEDIA_STOPPED;
    char path[128];
    if(!don_book_audio_path(path,sizeof(path),BSP_SD_MOUNT_POINT,book,scene,variant))return DON_MEDIA_INVALID;
    FILE *f=fopen(path,"rb");
    if(!f)return DON_MEDIA_MISSING;
    const size_t limit=8u*16000u*2u;
    uint8_t header[44];
    size_t bytes;
    don_media_result_t result=DON_MEDIA_INVALID;
    if(fread(header,1,sizeof(header),f)==sizeof(header)&&media_header(header,limit,&bytes)&&
       fseek(f,0,SEEK_END)==0&&ftell(f)==(long)(sizeof(header)+bytes)&&
       fseek(f,sizeof(header),SEEK_SET)==0){
        if(volume<100){const unsigned room=volume<50?volume:100-volume;volume+=room/3;}
        result=media_pcm(NULL,f,bytes,volume,100,cancel);
    }
    fclose(f);return result;
}
bool don_play_text(const char *text,unsigned volume,bool (*cancel)(void))
{
    if((cancel&&cancel())||!speaker_start(volume))return false;
    char part[DON_TTS_MAX_INPUT_BYTES+1];
    bool ok=true;
    while(ok&&*text&&!(cancel&&cancel())){
        const size_t n=don_spoken_chunk(text,DON_TTS_MAX_INPUT_BYTES);
        if(!n){ok=false;break;}
        memcpy(part,text,n);part[n]=0;
        ok=don_tts_render(part,speaker_samples,NULL,cancel);
        text+=n;
    }
    memset(part,0,sizeof(part));
    return esp_codec_dev_close(speaker)==ESP_CODEC_DEV_OK&&ok;
}


typedef struct {char *data;size_t cap,used;bool overflow;char location[2048];} response_t;
static esp_err_t on_http(esp_http_client_event_t *e)
{
    response_t *r=e->user_data;
    if(e->event_id==HTTP_EVENT_ON_HEADER && e->header_key && e->header_value &&
       !strcasecmp(e->header_key,"Location") && strlen(e->header_value)<sizeof(r->location))
        strcpy(r->location,e->header_value);
    return ESP_OK;
}
static const char *sheets_transport_error;
static bool sheets_tls_prepared;
static char sheets_http_error[112];

static void *sheets_calloc(size_t n,size_t size)
{
    if(size&&n>SIZE_MAX/size)return NULL;
    const size_t bytes=n*size;
    void *p=heap_caps_calloc(n,size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!p&&bytes<=SIZE_MAX-16u*1024u&&don_internal_free()>=bytes+16u*1024u)
        p=heap_caps_calloc(n,size,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    return p;
}
static void prepare_sheets_tls(void)
{
    if(!sheets_tls_prepared)
        sheets_tls_prepared=mbedtls_platform_set_calloc_free(sheets_calloc,heap_caps_free)==0;
}
static int https_once(const char *url,const char *body,size_t n,response_t *r,bool list)
{
    r->used=0;r->overflow=false;r->location[0]=0;r->data[0]=0;
    sheets_transport_error=NULL;
    esp_http_client_config_t cfg={.url=url,.method=body?HTTP_METHOD_POST:HTTP_METHOD_GET,
        .timeout_ms=list?9000:11000,.buffer_size=2048,.buffer_size_tx=1024,
        .event_handler=on_http,.user_data=r,.disable_auto_redirect=true,
        .crt_bundle_attach=esp_crt_bundle_attach};
    esp_http_client_handle_t c=esp_http_client_init(&cfg);
    if(!c){sheets_transport_error="No hay memoria para iniciar Sheets.";return -1;}
    bool ok=esp_http_client_set_header(c,"Accept","application/json")==ESP_OK&&
            esp_http_client_set_header(c,"Accept-Encoding","identity")==ESP_OK&&
            esp_http_client_set_header(c,"Connection","close")==ESP_OK;
    if(body)ok=ok&&esp_http_client_set_header(c,"Content-Type","application/json")==ESP_OK;
    const char *phase="conectar";
    esp_err_t result=ok?esp_http_client_open(c,body?(int)n:0):ESP_ERR_NO_MEM;
    unsigned char chunk[768]; // staging stays in internal RAM
    for(size_t offset=0;result==ESP_OK&&body&&offset<n;) {
        phase="enviar";
        size_t bytes=n-offset<sizeof(chunk)?n-offset:sizeof(chunk);
        memcpy(chunk,body+offset,bytes);
        int sent=esp_http_client_write(c,(const char *)chunk,(int)bytes);
        if(sent<=0||(size_t)sent>bytes)result=ESP_ERR_HTTP_WRITE_DATA;
        else offset+=(size_t)sent;
    }
    int code=-1;
    if(result==ESP_OK) {
        phase="cabecera";
        // Apps Script execution and its lock happen before the POST response.
        // Do not retransmit a write just to extend the time we wait for it.
        esp_http_client_set_timeout_ms(c,body?15000:10000);
        int64_t length=esp_http_client_fetch_headers(c);
        code=esp_http_client_get_status_code(c);
        // The Apps Script redirect only needs the status and Location, never its HTML.
        if(length<0&&!((code==302||code==303)&&r->location[0]))
            result=length==-ESP_ERR_HTTP_EAGAIN?ESP_ERR_HTTP_EAGAIN:ESP_ERR_HTTP_FETCH_HEADER;
    }
    if(result==ESP_OK&&code==200) {
        phase="respuesta";
        esp_http_client_set_timeout_ms(c,1600);
        const TickType_t began=xTaskGetTickCount();
        const TickType_t budget=pdMS_TO_TICKS(8500);
        for(;;){
            int got=esp_http_client_read(c,(char *)chunk,sizeof(chunk));
            if(got==-ESP_ERR_HTTP_EAGAIN&&xTaskGetTickCount()-began<budget)continue;
            if(got<=0)break;
            if((size_t)got>=r->cap-r->used){r->overflow=true;break;}
            memcpy(r->data+r->used,chunk,(size_t)got);
            r->used+=(size_t)got;r->data[r->used]=0;
            if(xTaskGetTickCount()-began>=budget)break;
        }
        // A valid full JSON response is still usable if Google closed before
        // the final HTTP framing marker; never accept a truncated JSON object.
        if(!esp_http_client_is_complete_data_received(c)&&!r->overflow) {
            cJSON *complete=cJSON_ParseWithOpts(r->data,NULL,true);
            if(!complete)result=ESP_ERR_HTTP_INCOMPLETE_DATA;
            cJSON_Delete(complete);
        }
    }
    if(result!=ESP_OK) {
        int tls_code=0,tls_flags=0;
        esp_err_t tls=esp_http_client_get_and_clear_last_tls_error(c,&tls_code,&tls_flags);
        if(tls_flags||tls_code==MBEDTLS_ERR_X509_CERT_VERIFY_FAILED)
            sheets_transport_error="El reloj no pudo verificar el certificado de Google.";
        else if(result==ESP_ERR_NO_MEM||tls_code==MBEDTLS_ERR_SSL_ALLOC_FAILED)
            sheets_transport_error="El reloj se quedo sin memoria para conectar con Google.";
        else if(tls==ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME) {
            sheets_transport_error="El reloj no pudo resolver la direccion de Google.";
        } else if(tls==ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST||tls==ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT) {
            sheets_transport_error="El reloj no alcanzo Google a traves del Wi-Fi.";
        } else if(tls==ESP_ERR_MBEDTLS_SSL_HANDSHAKE_FAILED) {
            sheets_transport_error="El reloj no pudo negociar la conexion segura con Google.";
        } else {
            if(result==ESP_ERR_HTTP_INCOMPLETE_DATA)
                sheets_transport_error="La respuesta de Google llego incompleta.";
            else if(result==ESP_ERR_HTTP_EAGAIN)
                sheets_transport_error=body?"Google tardo en responder al script.":"Google tardo en devolver la confirmacion.";
            else if(result==ESP_ERR_HTTP_WRITE_DATA)
                sheets_transport_error="Se corto la conexion al enviar a Google.";
            else
                sheets_transport_error=body?"El reloj no pudo obtener la respuesta inicial de Sheets.":
                                             "No se pudo obtener la confirmacion de Google.";
        }
    }
    if(result!=ESP_OK)ESP_LOGW("don_sheets","%s %s fallo: esp=%s status=%d",
                             body?"POST":"GET",phase,esp_err_to_name(result),code);
    esp_http_client_cleanup(c);
    return result==ESP_OK?code:-1;
}
static uint32_t phone_gateway(void)
{
    if(!don_online())return 0;
    esp_netif_t *sta=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t info={0};
    if(!sta||esp_netif_get_ip_info(sta,&info)!=ESP_OK||!info.gw.addr)return 0;
    uint32_t gateway=ntohl(info.gw.addr);
    bool local=(gateway>>24)==10||(gateway>>20)==0xac1||(gateway>>16)==0xc0a8;
    return local?info.gw.addr:0;
}
static don_voice_progress_t active_progress;
static don_voice_phase_t active_phase;
static bool voice_interrupt(void)
{
    return active_progress&&!active_progress(active_phase,0,0);
}
static int phone_request(uint32_t gateway,const char *route,bool post,const void *body,
                         size_t n,char *out,size_t cap,int timeout,don_voice_phase_t phase,bool can_cancel)
{
    active_phase=phase;
    return don_wire_exchange(gateway,8765,post,route,DON_PHONE_TOKEN,body,n,out,cap,
                             timeout,can_cancel?voice_interrupt:NULL);
}
static bool response_ok(const char *data)
{
    cJSON *o=cJSON_ParseWithOpts(data,NULL,true);
    bool ok=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"ok"));
    cJSON_Delete(o);
    return ok;
}
don_voice_result_t don_voice_transcribe(const void *audio,size_t length,char *out,size_t cap,don_voice_progress_t progress)
{
    if(length<8236||length>640044||!out||!cap||!progress)return DON_VOICE_BAD_AUDIO;
    uint32_t gateway=phone_gateway();
    if(!gateway)return DON_VOICE_NO_GATEWAY;
    active_progress=progress;
    if(!progress(DON_PHASE_LINK,0,0))return DON_VOICE_CANCELLED;
    int code=phone_request(gateway,"/health",false,NULL,0,out,cap,2700,DON_PHASE_LINK,true);
    if(code==DON_WIRE_CANCEL)return DON_VOICE_CANCELLED;
    if(code!=200||!response_ok(out)){
        ESP_LOGW("don_voice","Don Voz health failed: code=%d",code);
        don_mem_log("voice_health_failed");
        return DON_VOICE_NO_LISTENER;
    }

    static char request_id[17];
    static const void *previous_audio;
    static size_t previous_length;
    static uint32_t previous_fingerprint;
    uint32_t fingerprint=2166136261U;
    const uint8_t *samples=audio;
    for(size_t i=0;i<length;i++)fingerprint=(fingerprint^samples[i])*16777619U;
    if(previous_audio!=audio||previous_length!=length||previous_fingerprint!=fingerprint||!request_id[0]) {
        snprintf(request_id,sizeof(request_id),"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());
        previous_audio=audio;previous_length=length;previous_fingerprint=fingerprint;
    }
    char route[48],status_route[32];
    snprintf(status_route,sizeof(status_route),"/voice/%s",request_id);
    snprintf(route,sizeof(route),"%s/start",status_route);
    if(!progress(DON_PHASE_SEND,0,0))return DON_VOICE_CANCELLED;
    code=phone_request(gateway,route,true,audio,length,out,cap,9000+(int)(length/64),DON_PHASE_SEND,true);
    if(code==DON_WIRE_CANCEL||!progress(DON_PHASE_CHECK,0,0))goto cancel;
    if(code==DON_WIRE_UPLOAD)return DON_VOICE_WRITE_FAILED;
    if(code==429)return DON_VOICE_BUSY;
    if(code==403)return DON_VOICE_BAD_PAIRING;
    if(code==404)return DON_VOICE_PHONE_VERSION;
    if(code==400)return DON_VOICE_BAD_AUDIO;
    bool ack=code==202&&response_ok(out);
    unsigned failures=0;
    if(ack&&!progress(DON_PHASE_RECEIVED,0,0))goto cancel;
    if(ack)vTaskDelay(pdMS_TO_TICKS(250));
    TickType_t began=xTaskGetTickCount();
    while(xTaskGetTickCount()-began<pdMS_TO_TICKS(65000)) {
        don_voice_phase_t stage=ack?DON_PHASE_WAIT:DON_PHASE_CHECK;
        if(!progress(stage,0,0))goto cancel;
        code=phone_request(gateway,status_route,false,NULL,0,out,cap,3000,stage,true);
        if(code==DON_WIRE_CANCEL||!progress(stage,0,0))goto cancel;
        if(code==403)return DON_VOICE_BAD_PAIRING;
        if(code!=200) {
            if(++failures>=(ack?4:3))return ack?DON_VOICE_REPLY_LOST:DON_VOICE_ACK_LOST;
        } else {
            if(!ack&&!progress(DON_PHASE_RECEIVED,0,0))goto cancel;
            ack=true;failures=0;
            cJSON *o=cJSON_ParseWithOpts(out,NULL,true);
            const char *state=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,"state"));
            const char *err=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,"error"));
            don_voice_result_t result=DON_VOICE_WAITING;
            if(!state)result=DON_VOICE_ENGINE;
            else if(!strcmp(state,"done")) {
                const char *heard=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,"text"));
                if(heard&&heard[0]){snprintf(out,cap,"%s",heard);result=DON_VOICE_OK;}
                else result=DON_VOICE_NO_VOICE;
            } else if(!strcmp(state,"failed")) {
                result=err&&!strcmp(err,"timeout")?DON_VOICE_TIMEOUT:
                       err&&!strcmp(err,"no_voice")?DON_VOICE_NO_VOICE:
                       err&&!strcmp(err,"too_long")?DON_VOICE_TEXT_TOO_LONG:DON_VOICE_ENGINE;
            } else if(!strcmp(state,"cancelled"))result=DON_VOICE_CANCELLED;
            else if(strcmp(state,"received")&&strcmp(state,"working"))result=DON_VOICE_ENGINE;
            cJSON_Delete(o);
            if(result!=DON_VOICE_WAITING){request_id[0]=0;return result;}
        }
        vTaskDelay(pdMS_TO_TICKS(450));
    }
    return DON_VOICE_TIMEOUT;
cancel:
    snprintf(route,sizeof(route),"%s/cancel",status_route);
    phone_request(gateway,route,true,NULL,0,out,cap,1000,DON_PHASE_CHECK,false);
    request_id[0]=0;
    return DON_VOICE_CANCELLED;
}


const char *don_sheets_error(const char *reply)
{
    if(sheets_transport_error)return sheets_transport_error;
    cJSON *o=reply?cJSON_ParseWithOpts(reply,NULL,true):NULL;
    const char *error=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,"error"));
    const char *msg="Sheets devolvio una respuesta no esperada.";
    if(error) {
        if(!strcmp(error,"unauthorized"))msg="La clave de Sheets no coincide.";
        else if(!strcmp(error,"invalid_request"))msg="Apps Script publicado no reconoce esta funcion.";
        else if(!strcmp(error,"wrong_headers")||!strcmp(error,"missing_sheet"))msg="Sheets: revisa la pestana Tareas y sus encabezados.";
        else if(!strcmp(error,"busy"))msg="Sheets esta ocupado. Puedes reintentar.";
        else if(!strcmp(error,"not_configured"))msg="Apps Script no tiene una hoja configurada.";
        else if(!strcmp(error,"invalid_task"))msg="Sheets rechazo los datos de esta tarea.";
        else if(!strcmp(error,"sheet_unavailable"))msg="Apps Script no pudo acceder a la hoja.";
        else if(!strcmp(error,"not_found"))msg="La tarea no existe en Sheets.";
        else if(!strcmp(error,"duplicate_id"))msg="Hay dos tareas con el mismo ID en Sheets.";
        else if(!strcmp(error,"focus_limit"))msg="Maximo cinco tareas de hoy.";
        else if(!strcmp(error,"focus_day_changed"))msg="Ese cambio de foco era de otro dia.";
        else if(!strcmp(error,"focus_ineligible"))msg="El foco solo aplica a tareas activas tuyas.";
        else if(!strcmp(error,"focus_schema_conflict"))msg="Hay dos columnas Fecha foco en Sheets.";
        else if(!strcmp(error,"id_conflict"))msg="Ese ID ya existe en Sheets con otros datos.";
    }
    cJSON_Delete(o);
    return msg;
}
bool don_post(const char *route,const char *type,const void *body,size_t length,char *out,size_t cap)
{
    sheets_transport_error=NULL;
    if(!cap||!out)return false;
    out[0]=0;
    if(!don_online()) {sheets_transport_error="No hay Wi-Fi. Se pueden ver las tareas guardadas.";return false;}
    if(!don_sheets_configured()) {sheets_transport_error="Don no tiene la configuracion de Sheets.";return false;}
    if(time(NULL)<1700000000) {sheets_transport_error="El reloj aun no tiene hora para validar Google.";return false;}
    if(!don_tls_headroom()){
        sheets_transport_error="RAM interna baja. El cambio se conserva en la cola.";
        don_mem_log("sheets_deferred");
        return false;
    }
    if(strcmp(type,"application/json"))return false;
    const char *action=!strcmp(route,"/tasks")?"tasks":!strcmp(route,"/list")?"list":
                       !strcmp(route,"/update")?"update":!strcmp(route,"/update_content")?"update_content":!strcmp(route,"/set_focus")?"set_focus":NULL;
    if(!action||!body||length>16000) return false;
    char *json=NULL;
    cJSON *o=cJSON_Parse(body);
    if(o && cJSON_AddStringToObject(o,"action",action) &&
       cJSON_AddStringToObject(o,"token",DON_TOKEN)) json=cJSON_PrintUnformatted(o);
    cJSON_Delete(o);
    if(!json) return false;
    prepare_sheets_tls();
    response_t *r=sheets_calloc(1,sizeof(*r));
    if(!r){cJSON_free(json);sheets_transport_error="No hay memoria para la respuesta de Sheets.";return false;}
    r->data=out;r->cap=cap;
    const bool list=!strcmp(route,"/list");
    int code=https_once(DON_API_URL,json,strlen(json),r,list);
    if(code==302||code==303){
        static const char permitted[]="https://script.googleusercontent.com/";
        if(strncmp(r->location,permitted,sizeof(permitted)-1)!=0){
            sheets_transport_error="Google cambio la direccion o pidio iniciar sesion.";
        } else {
            size_t size=strlen(r->location)+1;
            char *location=sheets_calloc(1,size);
            if(!location)sheets_transport_error="No hay memoria para leer la confirmacion de Google.";
            else {
                memcpy(location,r->location,size);
                code=https_once(location,NULL,0,r,list);
                heap_caps_free(location);
            }
        }
    }
    bool success=code==200&&!r->overflow;
    cJSON_free(json);
    if(!success&&r->overflow)
        sheets_transport_error="La respuesta de Google excede el tamano esperado.";
    heap_caps_free(r);
    if(!success&&!sheets_transport_error){
        if(code==401||code==403)sheets_transport_error="Google rechazo el acceso al script.";
        else if(code==404)sheets_transport_error="No se encontro la implementacion publicada.";
        else if(code==429)sheets_transport_error="Google limito las solicitudes. Intenta mas tarde.";
        else if(code>0){
            snprintf(sheets_http_error,sizeof(sheets_http_error),"Google devolvio HTTP %d.",code);
            sheets_transport_error=sheets_http_error;
        } else sheets_transport_error="Google no devolvio una respuesta valida.";
    }
    return success;
}
