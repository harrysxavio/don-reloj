#include "don_sync.h"
#include "don_io.h"
#include "don_outbox.h"
#include "don_memory.h"
#include "don_sync_page.h"
#include "bsp/esp-bsp.h"
#include "cJSON.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <string.h>

#ifdef CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL
#error Don must never format the SD card
#endif

enum { PAGE_SIZE=5, SCAN_PAGES=40, REPLY_CAP=58000 };
#define CACHE_BASE BSP_SD_MOUNT_POINT "/DONTK34"
static SemaphoreHandle_t access,cloud;
static don_cache_t *shared,*staging;
static TaskHandle_t task;
static atomic_bool foreground,writing,hint,manual,checking;
static don_sync_state_t state;
static unsigned revision;
static bool dirty;
static const char *tag="don_cache";

bool don_sync_post(const char *route,const char *body,char *reply,size_t cap,char *error,size_t error_cap)
{
    if(!cloud)return false;
    xSemaphoreTake(cloud,portMAX_DELAY);
    bool ok=don_post(route,"application/json",body,strlen(body),reply,cap);
    if(error&&error_cap) {
        // Also decode Google application errors while the transport state is ours.
        snprintf(error,error_cap,"%s",don_sheets_error(reply));
    }
    xSemaphoreGive(cloud);
    return ok;
}
void don_sync_foreground(bool active){atomic_store(&foreground,active);}
void don_sync_writing(bool active){atomic_store(&writing,active);}
static bool sync_busy(void){return atomic_load(&foreground)||atomic_load(&writing);}
bool don_sync_verified(const don_task_item_t *item,bool create,bool content,time_t updated_since)
{
    if(!access||!item)return false;
    xSemaphoreTake(access,portMAX_DELAY);
    if(!create&&state.updated<updated_since){xSemaphoreGive(access);return false;}
    bool found=false;
    const don_task_item_t *sets[]={shared->all,shared->mine};
    const unsigned counts[]={shared->all_n,shared->mine_n};
    for(unsigned n=0;n<2&&!found;n++)for(unsigned i=0;i<counts[n];i++){
        const don_task_item_t *t=&sets[n][i];
        if(!strcmp(item->id,t->id)&&(create||(!strcmp(item->state,t->state)&&
              !strcmp(item->owner,t->owner)&&!strcmp(item->priority,t->priority)&&
              (!content||(!strcmp(item->name,t->name)&&!strcmp(item->description,t->description)))))){found=true;break;}
    }
    xSemaphoreGive(access);
    return found;
}
void don_sync_hint(void){atomic_store(&hint,true);if(task)xTaskNotifyGive(task);}
void don_sync_force(void){atomic_store(&manual,true);if(task)xTaskNotifyGive(task);}
static void check_status(don_sync_check_t stage,const char *message)
{
    xSemaphoreTake(access,portMAX_DELAY);
    state.check=stage;
    snprintf(state.check_info,sizeof(state.check_info),"%s",message);
    ++state.version;
    xSemaphoreGive(access);
}
bool don_sync_check(void)
{
    if(!access||!task)return false;
    xSemaphoreTake(access,portMAX_DELAY);
    if(state.check!=DON_CHECK_WAIT&&state.check!=DON_CHECK_RUNNING){
        state.check=DON_CHECK_WAIT;
        snprintf(state.check_info,sizeof(state.check_info),"Lectura en espera.");
        ++state.version;
        atomic_store(&checking,true);
    }
    xSemaphoreGive(access);
    xTaskNotifyGive(task);
    return true;
}
static void run_check(char *reply)
{
    if(!don_online()){check_status(DON_CHECK_FAIL,"El reloj no tiene Wi-Fi.");return;}
    if(!don_sheets_configured()){check_status(DON_CHECK_FAIL,"Don no tiene configurada la conexion a Sheets.");return;}
    if(time(NULL)<1700000000){check_status(DON_CHECK_FAIL,"Espera a que el reloj sincronice la hora.");return;}
    check_status(DON_CHECK_RUNNING,"Leyendo Google Sheets...");
    char why[112]="Google no confirmo la lectura.";
    const char *req="{\"offset\":0,\"limit\":1,\"brief\":true}";
    bool ok=don_sync_post("/list",req,reply,REPLY_CAP,why,sizeof(why));
    DON_PSRAM_BSS static don_task_item_t page[1]; // runner is the only caller.
    unsigned received=0;
    bool more=false;
    ok=ok&&don_sync_page_parse(reply,1,page,&received,&more,why,sizeof(why));
    if(!ok){check_status(DON_CHECK_FAIL,why);return;}
    cJSON *body=cJSON_ParseWithOpts(reply,NULL,true);
    const char *day=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(body,"focus_today"));
    const bool focus=day&&day[0];
    const bool content=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(body,"content_edit"));
    cJSON_Delete(body);
    check_status(DON_CHECK_OK,focus&&content?"Sheets: Enfoque y edicion disponibles.":
                                focus?"Sheets: Enfoque activo. Falta actualizar edicion.":
                                      "Sheets lee tareas, pero falta publicar Enfoque.");

}
bool don_sync_read_state(don_sync_state_t *out)
{
    if(!out||!access||xSemaphoreTake(access,0)!=pdTRUE)return false;
    *out=state;
    xSemaphoreGive(access);
    return true;
}
static bool snapshot(don_cache_t *out,don_sync_state_t *s,bool force)
{
    if(!access||xSemaphoreTake(access,0)!=pdTRUE)return false;
    const bool changed=force||s->version!=state.version;
    if(changed){*s=state;memcpy(out,shared,sizeof(*out));}
    xSemaphoreGive(access);
    return changed;
}
bool don_sync_snapshot(don_cache_t *out,don_sync_state_t *s){return snapshot(out,s,false);}
bool don_sync_snapshot_force(don_cache_t *out,don_sync_state_t *s){return snapshot(out,s,true);}
void don_sync_change(const don_task_item_t *item)
{
    if(!access)return;
    xSemaphoreTake(access,portMAX_DELAY);
    don_cache_apply(shared,item);
    ++revision;++state.version;++state.data_version;
    state.available=true;dirty=true;
    xSemaphoreGive(access);
    don_sync_hint();
}
void don_sync_apply_edit(const don_task_item_t *change,bool content)
{
    if(!access||!change)return;
    xSemaphoreTake(access,portMAX_DELAY);
    DON_PSRAM_BSS static don_task_item_t edited;
    bool found=false;
    const don_task_item_t *sets[]={shared->all,shared->mine,shared->focus};
    const unsigned counts[]={shared->all_n,shared->mine_n,shared->focus_n};
    for(unsigned g=0;g<3&&!found;g++)for(unsigned i=0;i<counts[g];i++)
        if(!strcmp(sets[g][i].id,change->id)){edited=sets[g][i];found=true;break;}
    if(found){
        if(content){
            memcpy(edited.name,change->name,sizeof(edited.name));
            memcpy(edited.description,change->description,sizeof(edited.description));
        }
        memcpy(edited.owner,change->owner,sizeof(edited.owner));
        memcpy(edited.state,change->state,sizeof(edited.state));
        memcpy(edited.priority,change->priority,sizeof(edited.priority));
        don_cache_apply(shared,&edited);
        ++revision;++state.version;++state.data_version;dirty=true;
    }
    xSemaphoreGive(access);
    don_sync_hint();
}
void don_sync_apply_focus(const char *id,const char *date)
{
    if(!access||!id||!date)return;
    xSemaphoreTake(access,portMAX_DELAY);
    DON_PSRAM_BSS static don_task_item_t changed;
    bool found=false;
    const don_task_item_t *sets[]={shared->all,shared->mine,shared->focus};
    const unsigned counts[]={shared->all_n,shared->mine_n,shared->focus_n};
    for(unsigned g=0;g<3&&!found;g++)for(unsigned i=0;i<counts[g];i++)
        if(!strcmp(sets[g][i].id,id)){changed=sets[g][i];found=true;break;}
    if(found){
        snprintf(changed.focus_date,sizeof(changed.focus_date),"%.10s",date);
        if(date[0])snprintf(shared->focus_today,sizeof(shared->focus_today),"%.10s",date);
        don_cache_apply(shared,&changed);
        ++revision;++state.version;++state.data_version;dirty=true;
    }
    xSemaphoreGive(access);
    don_sync_hint();
}
static bool fetch(char *reply,unsigned offset,unsigned limit,bool *more,unsigned *received,char *reason)
{
    char request[80];
    snprintf(request,sizeof(request),"{\"offset\":%u,\"limit\":%u,\"brief\":false}",offset,limit);
    if(!don_sync_post("/list",request,reply,REPLY_CAP,reason,112))return false;
    DON_PSRAM_BSS static don_task_item_t page[PAGE_SIZE]; // runner is the only caller.
    if(!don_sync_page_parse(reply,limit,page,received,more,reason,112))return false;
    cJSON *doc=cJSON_ParseWithOpts(reply,NULL,true);
    if(!doc)return false;
    char server_day[11]="";
    don_sync_page_field(server_day,sizeof(server_day),doc,"focus_today");
    cJSON_Delete(doc);
    if(offset&&strcmp(server_day,staging->focus_today)){
        snprintf(reason,112,"Cambio de dia durante la lectura. Intentando de nuevo.");return false;
    }
    memcpy(staging->focus_today,server_day,sizeof(server_day));
    for(unsigned i=0;i<*received;i++)don_cache_apply(staging,&page[i]);
    return true;
}
static void runner(void *unused)
{
    (void)unused;
    unsigned seq=0;
    bool sd=bsp_sdcard_mount()==ESP_OK;
    if(sd)seq=don_cache_load(CACHE_BASE,staging);
    const bool migrated=sd&&!seq&&don_cache_load_legacy(BSP_SD_MOUNT_POINT "/DONTASK",staging);
    don_outbox_sd_ready(sd);
    xSemaphoreTake(access,portMAX_DELAY);
    state.sd=sd;
    if((seq||migrated)&&revision==0){*shared=*staging;state.available=true;dirty=migrated;++state.data_version;}
    ++state.version;
    xSemaphoreGive(access);
    char *reply=heap_caps_malloc(REPLY_CAP,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!reply){ESP_LOGE(tag,"No memory for refresh"); for(;;)vTaskDelay(portMAX_DELAY);}

    time_t attempt=0;
    bool was_online=false;
    int64_t last_hint_revision=-1;
    bool last_ok=false;
    for(;;) {
        ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(don_wifi_clock_only()?20000:750));
        if(don_wifi_clock_only())continue;
        if(sync_busy())continue;
        if(atomic_exchange(&checking,false)){run_check(reply);continue;}
        xSemaphoreTake(access,portMAX_DELAY);
        if(sd&&dirty){*staging=*shared;dirty=false;}
        else staging->all_n=UINT32_MAX;
        unsigned baseline=revision;
        xSemaphoreGive(access);
        if(staging->all_n!=UINT32_MAX) {
            if(don_cache_save(CACHE_BASE,staging,seq+1)) {
                ++seq;
                xSemaphoreTake(access,portMAX_DELAY);
                if(!state.sd){state.sd=true;++state.version;}
                xSemaphoreGive(access);
            } else {
                ESP_LOGW(tag,"The SD snapshot could not be written");
                xSemaphoreTake(access,portMAX_DELAY);state.sd=false;++state.version;xSemaphoreGive(access);
            }
        }

        bool online=don_online();
        if(!online){was_online=false;continue;}
        if(!don_sheets_configured()||time(NULL)<1700000000)continue;
        time_t now=time(NULL);
        if(now<attempt)attempt=0;
        bool requested=atomic_exchange(&hint,false);
        bool changed=(int64_t)baseline!=last_hint_revision;
        bool forced=atomic_load(&manual)&&now-attempt>=4;
        if(was_online&&!(changed||forced||now-attempt>=(last_ok?120:30)||
                          (requested&&now-attempt>=30)))continue;
        atomic_exchange(&manual,false);
        was_online=true;
        attempt=now;
        last_hint_revision=baseline;
        memset(staging,0,sizeof(*staging));
        xSemaphoreTake(access,portMAX_DELAY);
        state.working=true;state.failed=false;state.error[0]=0;++state.version;
        xSemaphoreGive(access);
        bool complete=false,more=false,interrupted=false;
        unsigned offset=0,limit=PAGE_SIZE;
        char reason[112]="La lista no se pudo confirmar.";
        for(unsigned i=0;i<SCAN_PAGES;i++) {
            if(sync_busy()){interrupted=true;break;}
            unsigned got=0;
            if(!fetch(reply,offset,limit,&more,&got,reason)){
                if(sync_busy()){interrupted=true;break;}
                // If a page was interrupted, request fewer rows from the very same offset.
                limit=2;
                if(!fetch(reply,offset,limit,&more,&got,reason))break;
            }
            offset+=got;
            xSemaphoreTake(access,portMAX_DELAY);
            if(revision!=baseline)interrupted=true;
            xSemaphoreGive(access);
            if(interrupted)break;
            if(!more){complete=true;break;}
            if(i+1==SCAN_PAGES)snprintf(reason,sizeof(reason),"La lista excede el limite de lectura de Don.");
            vTaskDelay(pdMS_TO_TICKS(80));
        }
        xSemaphoreTake(access,portMAX_DELAY);
        bool publish=complete&&revision==baseline&&!interrupted;
        if(publish) {
            staging->more=staging->more||more;
            if(!state.available||memcmp(shared,staging,sizeof(*shared))){dirty=true;++state.data_version;}
            *shared=*staging;
            state.available=true;state.updated=time(NULL);
        } else if(offset&&revision==baseline&&!interrupted){
            // Keep confirmed rows from a partial scan. Never drop unseen rows based on an incomplete read.
            for(unsigned i=0;i<staging->all_n;i++)don_cache_apply(shared,&staging->all[i]);
            for(unsigned i=0;i<staging->mine_n;i++)don_cache_apply(shared,&staging->mine[i]);
            state.available=true;dirty=true;++state.data_version;
        }
        state.working=false;
        if(!interrupted)++state.completed;
        state.failed=!publish&&!interrupted;
        if(state.failed)snprintf(state.error,sizeof(state.error),"%s",reason);
        ++state.version;
        xSemaphoreGive(access);
        last_ok=publish;
        if(interrupted)attempt=0;
    }
}
void don_sync_start(void)
{
    cloud=xSemaphoreCreateMutex();
    if(!cloud){don_outbox_sd_ready(false);return;}
    shared=heap_caps_calloc(1,sizeof(*shared),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    staging=heap_caps_calloc(1,sizeof(*staging),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!shared||!staging)goto fail;
    access=xSemaphoreCreateMutex();
    if(!access)goto fail;
    if(xTaskCreate(runner,"don_sync",7168,NULL,3,&task)==pdPASS)return;
    vSemaphoreDelete(access);access=NULL;
fail:
    free(shared);free(staging);shared=NULL;staging=NULL;
    don_outbox_sd_ready(false);
}
