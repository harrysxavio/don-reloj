#define _POSIX_C_SOURCE 200809L
#include "don_outbox.h"
#include "don_outbox_store.h"
#include "don_io.h"
#include "don_sync.h"
#include "don_memory.h"
#include "bsp/esp-bsp.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "nvs.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <time.h>

enum { LEGACY_MAGIC=0x444F5131, OUTBOX_MAGIC=0x444F5133, REPLY_CAP=14000, NVS_SLOTS=6 };
typedef enum { Q_CREATE=1,Q_UPDATE,Q_FOCUS,Q_CONTENT } Kind;
/* Exact 3.3 persistence layout, independent of enlarged live rows. */
typedef struct { char id[36],name[801],priority[9],owner[9],state[13],created[25]; } Small;
typedef struct { uint32_t magic,seq;Small task;char description[5601]; } Legacy;
typedef struct { uint32_t magic,seq;uint8_t kind,selected;Small task;char focus_date[11],description[5601]; } Durable;
typedef struct {
    Durable d;
    int64_t ready;
    time_t since;
    uint32_t gen;
    bool sending,uncertain,blocked,damaged;
    unsigned tries;
} Slot;
static Slot *slots;
static SemaphoreHandle_t lock;
static TaskHandle_t writer;
static nvs_handle_t disk;
static bool nvs_ok,sd_ok,sd_warning,sd_history;
static atomic_bool storage_ready;
static unsigned version,rejected,confirmed;
static uint32_t next_seq;
static char last_error[112];
DON_PSRAM_BSS static union {Legacy old;Durable new;} persisted;
DON_PSRAM_BSS static don_task_item_t accepted; /* only writer accesses */
DON_PSRAM_BSS static don_task_item_t overlay_row; /* protected by outbox lock */
static void key_for(unsigned i,char key[8]){snprintf(key,8,"job%u",i);}
#define META_FIELDS(M) M(id) M(name) M(priority) M(owner) M(state) M(created)
#define PUT_SMALL(f) memcpy(d->task.f,item->f,sizeof(d->task.f));
#define GET_SMALL(f) memcpy(item->f,d->task.f,sizeof(d->task.f));
static void decode_item(don_task_item_t *item,const Durable *d){
    memset(item,0,sizeof(*item));
    META_FIELDS(GET_SMALL)
    if(d->kind==Q_CREATE||d->kind==Q_CONTENT)strcpy(item->description,d->description);
}
static bool text_present(const char *s){return s&&s[strspn(s," \t\n\r")];}
static bool day_ok(const char *d){
    if(!d||strlen(d)!=10)return false;
    for(unsigned j=0;j<10;j++)if(j==4||j==7 ? d[j]!='-' : d[j]<'0'||d[j]>'9')return false;
    return true;
}
static bool valid_task(const Small *t){
    if(!t->id[0]||t->id[sizeof(t->id)-1])return false;
    return t->name[0]&&!t->name[sizeof(t->name)-1]&&t->priority[0]&&!t->priority[sizeof(t->priority)-1]&&
      t->owner[0]&&!t->owner[sizeof(t->owner)-1]&&t->state[0]&&!t->state[sizeof(t->state)-1]&&!t->created[sizeof(t->created)-1];
}
static bool valid(const Durable *d,size_t n){
    if(n<offsetof(Durable,description)+1||n>sizeof(*d)||d->magic!=OUTBOX_MAGIC||!d->seq||
      !memchr(d->description,0,n-offsetof(Durable,description)))return false;
    if(d->kind==Q_FOCUS)return d->task.id[0]&&!d->task.id[sizeof(d->task.id)-1]&&
                         d->focus_date[10]==0&&day_ok(d->focus_date)&&d->selected<=1;
    if(d->kind==Q_CONTENT)return valid_task(&d->task);
    return (d->kind==Q_CREATE||d->kind==Q_UPDATE)&&valid_task(&d->task)&&
           (d->kind==Q_CREATE?d->description[0]!=0:d->description[0]==0);
}
static size_t rec_size(const Durable *d){return offsetof(Durable,description)+strlen(d->description)+1;}
static bool save_job(unsigned i,bool clear){
    Slot *s=&slots[i];
    if(i<NVS_SLOTS){
        if(!nvs_ok)return false;
        char key[8];key_for(i,key);
        esp_err_t rc=clear?nvs_erase_key(disk,key):nvs_set_blob(disk,key,&s->d,rec_size(&s->d));
        return (rc==ESP_OK||(clear&&rc==ESP_ERR_NVS_NOT_FOUND))&&nvs_commit(disk)==ESP_OK;
    }
    if(!sd_ok||s->gen==UINT32_MAX)return false;
    if(!don_q_write(BSP_SD_MOUNT_POINT,i,s->gen+1,&s->d,clear?0:rec_size(&s->d)))return false;
    ++s->gen;return true;
}
static don_queue_result_t add_job(const don_task_item_t *item,const char *description,const char *id,bool selected,const char *day,bool content){
    if(!lock||!writer||!atomic_load(&storage_ready))return DON_QUEUE_DISK;
    if(item ? (!item->id[0]||!text_present(item->name)||!item->priority[0]||!item->owner[0]||!item->state[0]||
        (description&&((!content&&!text_present(description))||strlen(description)>=sizeof(slots[0].d.description)))) :
        (!id||!*id||strlen(id)>=sizeof(slots[0].d.task.id)||!day_ok(day)))return DON_QUEUE_INVALID;
    bool ok=false,space=false;
    xSemaphoreTake(lock,portMAX_DELAY);
    bool reserved=false;
    if(next_seq==UINT32_MAX){xSemaphoreGive(lock);return DON_QUEUE_DISK;}
    for(unsigned step=0;step<DON_OUTBOX_MAX;step++){
        unsigned i=(step+NVS_SLOTS)%DON_OUTBOX_MAX;
        Slot *s=&slots[i];
        if(s->d.seq||s->damaged||(i<NVS_SLOTS?!nvs_ok:!sd_ok))continue;
        space=true;
        if(!reserved){
            if(nvs_ok&&(nvs_set_u32(disk,"sequence",next_seq+1)!=ESP_OK||nvs_commit(disk)!=ESP_OK)){
                xSemaphoreGive(lock);return DON_QUEUE_DISK;
            }
            if(nvs_ok&&i>=NVS_SLOTS&&!sd_history){
                if(nvs_set_u8(disk,"used_sd",1)==ESP_OK&&nvs_commit(disk)==ESP_OK)sd_history=true;
            }
            ++next_seq;reserved=true;
        }
        uint32_t gen=s->gen;memset(s,0,sizeof(*s));s->gen=gen;
        Durable *d=&s->d;d->magic=OUTBOX_MAGIC;d->seq=next_seq;
        if(item){
            META_FIELDS(PUT_SMALL)
            d->kind=content?Q_CONTENT:description?Q_CREATE:Q_UPDATE;
            if(description)strcpy(d->description,description);
            if(d->kind==Q_CREATE){
                time_t at=time(NULL);struct tm utc;
                if(at>1700000000&&gmtime_r(&at,&utc))
                    strftime(d->task.created,sizeof(d->task.created),"%Y-%m-%dT%H:%M:%S.000Z",&utc);
            }
        } else {
            d->kind=Q_FOCUS;d->selected=selected;
            strcpy(d->task.id,id);strcpy(d->task.name,selected?"Agregar a Enfoque":"Quitar de Enfoque");
            strcpy(d->focus_date,day);
        }
        ok=save_job(i,false);
        if(ok){++version;break;}
        s->d.seq=0;
        if(i>=NVS_SLOTS)step=DON_OUTBOX_MAX-NVS_SLOTS-1;else break;
    }
    xSemaphoreGive(lock);
    if(ok)xTaskNotifyGive(writer);
    return ok?DON_QUEUE_OK:space?DON_QUEUE_DISK:DON_QUEUE_FULL;
}
don_queue_result_t don_outbox_add(const don_task_item_t *item,const char *description){return add_job(item,description,NULL,false,NULL,false);}
don_queue_result_t don_outbox_edit_text(const don_task_item_t *item){return add_job(item,item->description,NULL,false,NULL,true);}
bool don_outbox_focus(const char *id,bool selected,const char *day){return add_job(NULL,NULL,id,selected,day,false)==DON_QUEUE_OK;}
bool don_outbox_snapshot(don_outbox_snapshot_t *s)
{
    if(!lock||!atomic_load(&storage_ready)||xSemaphoreTake(lock,0)!=pdTRUE)return false;
    if(s->version==version){xSemaphoreGive(lock);return false;}
    memset(s,0,sizeof(*s));
    s->version=version;s->rejected=rejected;s->confirmed=confirmed;
    memcpy(s->error,last_error,sizeof(s->error));
    s->sd=sd_ok;s->capacity=(nvs_ok?NVS_SLOTS:0)+(sd_ok?DON_OUTBOX_MAX-NVS_SLOTS:0);
    if(!sd_ok&&sd_history&&!s->error[0])snprintf(s->error,sizeof(s->error),"SD ausente: cola de la tarjeta no visible.");
    else if(sd_warning&&!s->error[0])snprintf(s->error,sizeof(s->error),"Revisar registros de la SD.");
    // Display in order of insertion, even when slots have been reused.
    uint32_t after=0;
    for(unsigned k=0;k<DON_OUTBOX_MAX;k++){
        const Slot *best=NULL;
        for(unsigned i=0;i<DON_OUTBOX_MAX;i++)if(slots[i].d.seq>after&&(!best||slots[i].d.seq<best->d.seq))
            best=&slots[i];
        if(!best)break;
        after=best->d.seq;
        don_outbox_row_t *row=&s->rows[s->count++];
        snprintf(row->name,sizeof(row->name),"%.99s",best->d.task.name);
        row->is_new=best->d.kind==Q_CREATE;row->is_focus=best->d.kind==Q_FOCUS;
        row->state=best->sending?DON_OUTBOX_SENDING:best->blocked?DON_OUTBOX_BLOCKED:
                   best->uncertain?DON_OUTBOX_UNCERTAIN:DON_OUTBOX_QUEUED;
    }
    xSemaphoreGive(lock);
    return true;
}
static void pending_locked(don_task_item_t *item){
    const Durable *edit=NULL,*focus=NULL,*text=NULL;
    for(unsigned i=0;i<DON_OUTBOX_MAX;i++){
        const Durable *d=&slots[i].d;
        if(!d->seq||strcmp(item->id,d->task.id))continue;
        if(d->kind==Q_FOCUS){if(!focus||d->seq>focus->seq)focus=d;}
        else {
            if(!edit||d->seq>edit->seq)edit=d;
            if((d->kind==Q_CONTENT||d->kind==Q_CREATE)&&(!text||d->seq>text->seq))text=d;
        }
    }
    if(edit){
        memcpy(item->priority,edit->task.priority,sizeof(edit->task.priority));
        memcpy(item->owner,edit->task.owner,sizeof(edit->task.owner));
        memcpy(item->state,edit->task.state,sizeof(edit->task.state));
    }
    if(text){
        strcpy(item->name,text->task.name);
        strcpy(item->description,text->description);
    }
    if(focus)snprintf(item->focus_date,sizeof(item->focus_date),"%s",focus->selected?focus->focus_date:"");
}
void don_outbox_pending_values(don_task_item_t *item){
    if(!lock||!item||!atomic_load(&storage_ready))return;
    xSemaphoreTake(lock,portMAX_DELAY);pending_locked(item);xSemaphoreGive(lock);
}
void don_outbox_overlay(don_cache_t *ui){
    if(!lock||!ui||!atomic_load(&storage_ready))return;
    xSemaphoreTake(lock,portMAX_DELAY);
    for(unsigned i=0;i<DON_OUTBOX_MAX;i++){
        const Durable *d=&slots[i].d;if(!d->seq)continue;
        const Durable *create=NULL;bool skip=false;
        for(unsigned j=0;j<DON_OUTBOX_MAX;j++){
            const Durable *other=&slots[j].d;
            if(!other->seq||strcmp(other->task.id,d->task.id))continue;
            if(j<i){skip=true;break;}
            if(other->kind==Q_CREATE)create=other;
        }
        if(skip)continue;
        const don_task_item_t *row=NULL;
        for(unsigned j=0;j<ui->all_n;j++)if(!strcmp(ui->all[j].id,d->task.id)){row=&ui->all[j];break;}
        if(!row)for(unsigned j=0;j<ui->mine_n;j++)if(!strcmp(ui->mine[j].id,d->task.id)){row=&ui->mine[j];break;}
        if(!row)for(unsigned j=0;j<ui->focus_n;j++)if(!strcmp(ui->focus[j].id,d->task.id)){row=&ui->focus[j];break;}
        if(row)overlay_row=*row;
        else if(create)decode_item(&overlay_row,create);
        else continue;
        pending_locked(&overlay_row);don_cache_apply(ui,&overlay_row);
    }
    xSemaphoreGive(lock);
}
void don_outbox_retry(void)
{
    if(!lock||!writer||!atomic_load(&storage_ready))return;
    xSemaphoreTake(lock,portMAX_DELAY);
    const int64_t now=esp_timer_get_time();
    for(unsigned i=0;i<DON_OUTBOX_MAX;i++)if(slots[i].d.seq&&!slots[i].sending){
        slots[i].ready=slots[i].uncertain?now+12000000:0;slots[i].blocked=false;slots[i].tries=0;
    }
    last_error[0]=0;++version;
    xSemaphoreGive(lock);
    xTaskNotifyGive(writer);
}
static bool terminal(const char *error)
{
    return error&&(!strcmp(error,"unauthorized")||!strcmp(error,"invalid_request")||
           !strcmp(error,"wrong_headers")||!strcmp(error,"missing_sheet")||
           !strcmp(error,"not_configured")||!strcmp(error,"invalid_task")||
           !strcmp(error,"not_found")||!strcmp(error,"duplicate_id")||!strcmp(error,"focus_schema_conflict"));
}
static int send_order(const Durable *d,char *reply,char *reason,size_t cap){
    bool create=d->kind==Q_CREATE,focus=d->kind==Q_FOCUS,content=d->kind==Q_CONTENT;
    cJSON *o=cJSON_CreateObject();
    bool fields=o&&cJSON_AddStringToObject(o,"id",d->task.id);
    if(fields&&focus)fields=cJSON_AddBoolToObject(o,"selected",d->selected)&&cJSON_AddStringToObject(o,"focus_date",d->focus_date);
    else if(fields){
        fields=cJSON_AddStringToObject(o,"owner",d->task.owner)&&cJSON_AddStringToObject(o,"priority",d->task.priority);
        if(fields&&!create)fields=cJSON_AddStringToObject(o,"state",d->task.state)!=NULL;
        if(fields&&(create||content))fields=cJSON_AddStringToObject(o,"name",d->task.name)&&cJSON_AddStringToObject(o,"description",d->description);
    }
    char *body=fields?cJSON_PrintUnformatted(o):NULL;
    cJSON_Delete(o);if(!body)return 0;
    bool transport=don_sync_post(focus?"/set_focus":create?"/tasks":content?"/update_content":"/update",body,reply,REPLY_CAP,reason,cap);
    cJSON_free(body);if(!transport)return 0;
    o=cJSON_ParseWithOpts(reply,NULL,true);
    const char *id=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,"id"));
    const char *dst=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,"destination"));
    const char *state=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,"state"));
    const char *day=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,"focus_date"));
    const char *today=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,"focus_today"));
    const char *error=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,"error"));
    bool ok=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"ok"))&&id&&!strcmp(d->task.id,id)&&dst&&!strcmp(dst,"sheets")&&
        (focus?(day&&today&&!strcmp(today,d->focus_date)&&
                (d->selected?!strcmp(day,d->focus_date):strcmp(day,d->focus_date)!=0)):
               (create||(state&&!strcmp(state,d->task.state)&&
                        (!content||cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"content_saved"))))));
    bool focus_done=focus&&error&&(!strcmp(error,"focus_day_changed")||!strcmp(error,"focus_limit")||!strcmp(error,"focus_ineligible")||!strcmp(error,"not_found"));
    bool hard=terminal(error);
    if((focus||content)&&error&&!strcmp(error,"invalid_request"))
        snprintf(reason,cap,focus?"Actualiza Apps Script para usar Enfoque.":"Actualiza Apps Script para editar texto.");
    cJSON_Delete(o);return ok?1:focus_done?-2:hard?-1:0;
}
static void run(void *ignored)
{
    (void)ignored;
    char *reply=heap_caps_malloc(REPLY_CAP,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!reply)reply=malloc(REPLY_CAP);
    if(!reply)for(;;)vTaskDelay(portMAX_DELAY);
    for(;;) {
        ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(don_wifi_clock_only()?20000:700));
        if(don_wifi_clock_only())continue;
        if(!atomic_load(&storage_ready)||!don_online()||time(NULL)<1700000000||!don_sheets_configured())continue;
        int64_t now=esp_timer_get_time();
        xSemaphoreTake(lock,portMAX_DELAY);
        don_outbox_plan_t plan[DON_OUTBOX_MAX];
        for(unsigned i=0;i<DON_OUTBOX_MAX;i++)plan[i]=(don_outbox_plan_t){
            slots[i].d.seq,slots[i].d.task.id,!slots[i].blocked&&now>=slots[i].ready};
        int i=don_outbox_next(plan);
        if(i<0){xSemaphoreGive(lock);continue;}
        Slot *s=&slots[i];
        s->sending=true;++version;
        xSemaphoreGive(lock);
        const Durable *d=&s->d;
        const bool create=d->kind==Q_CREATE,focus=d->kind==Q_FOCUS,content=d->kind==Q_CONTENT;
        decode_item(&accepted,d);
        bool found=!focus&&(create||s->since)&&don_sync_verified(&accepted,create,content,s->since);
        char reason[112]="Google aun no confirma el cambio.";
        int result=1;const time_t sent_at=time(NULL);
        if(!found){don_sync_writing(true);result=send_order(d,reply,reason,sizeof(reason));}
        if(result==1&&!found){
            if(focus)don_sync_apply_focus(d->task.id,d->selected?d->focus_date:"");
            else if(create){
                time_t at=time(NULL);struct tm utc;
                if(gmtime_r(&at,&utc))strftime(accepted.created,sizeof(accepted.created),"%Y-%m-%dT%H:%M:%S.000Z",&utc);
                don_sync_change(&accepted);
            } else don_sync_apply_edit(&accepted,content);
        }
        don_sync_writing(false);
        xSemaphoreTake(lock,portMAX_DELAY);
        s->sending=false;
        if(result==1||result==-2) {
            if(save_job((unsigned)i,true)){
                s->d.seq=0;
                if(result==1)++confirmed;
                else {++rejected;snprintf(last_error,sizeof(last_error),"%s",reason);}
            } else {s->uncertain=true;s->ready=esp_timer_get_time()+30000000;}
        } else if(result==-1) {
            s->blocked=true;++rejected;
            snprintf(last_error,sizeof(last_error),"%s",reason);
        } else {
            ++s->tries;s->uncertain=true;
            if(!s->since)s->since=sent_at;
            s->ready=esp_timer_get_time()+1000000LL*(s->tries<=1?20:s->tries==2?45:120);
            don_sync_force();
        }
        ++version;
        xSemaphoreGive(lock);
    }
}
bool don_outbox_ready(void){return atomic_load(&storage_ready);}
static void load_nvs(void){
    if(!nvs_ok)return;
    uint8_t used=0;
    if(nvs_get_u8(disk,"used_sd",&used)==ESP_OK)sd_history=used==1;
    (void)nvs_get_u32(disk,"sequence",&next_seq);
    for(unsigned i=0;i<NVS_SLOTS;i++){
        char key[8];key_for(i,key);size_t n=sizeof(persisted);
        memset(&persisted,0,sizeof(persisted));
        esp_err_t rc=nvs_get_blob(disk,key,&persisted,&n);
        if(rc==ESP_ERR_NVS_NOT_FOUND)continue;
        if(rc!=ESP_OK){slots[i].damaged=true;sd_warning=true;continue;}
        Durable *d=&slots[i].d;
        if(valid(&persisted.new,n))*d=persisted.new;
        else if(n>=offsetof(Legacy,description)+1&&n<=sizeof(Legacy)&&persisted.old.magic==LEGACY_MAGIC&&
           persisted.old.seq&&valid_task(&persisted.old.task)&&
           memchr(persisted.old.description,0,n-offsetof(Legacy,description))){
            d->magic=OUTBOX_MAGIC;d->seq=persisted.old.seq;d->task=persisted.old.task;
            d->kind=persisted.old.description[0]?Q_CREATE:Q_UPDATE;
            strcpy(d->description,persisted.old.description);
        } else {slots[i].damaged=true;sd_warning=true;}
    }
}
void don_outbox_sd_ready(bool mounted){
    if(!lock||!slots||atomic_load(&storage_ready))return;
    sd_ok=mounted;
    if(mounted)for(unsigned i=NVS_SLOTS;i<DON_OUTBOX_MAX;i++){
        Slot *s=&slots[i];bool seen_bad=false;
        for(unsigned copy=0;copy<2;copy++){
            don_q_head h={0};memset(&persisted,0,sizeof(persisted));
            int rc=don_q_read(BSP_SD_MOUNT_POINT,i,copy,&persisted.new,sizeof(persisted.new),&h);
            if(rc<0||(rc==1&&(h.gen&1)!=copy)||(rc==1&&h.len&&!valid(&persisted.new,h.len))){seen_bad=true;continue;}
            if(rc==1&&h.gen>s->gen){s->gen=h.gen;s->d=persisted.new;}
        }
        if(seen_bad){sd_warning=true;s->damaged=!s->gen;}
    }
    for(unsigned i=0;i<DON_OUTBOX_MAX;i++)if(slots[i].d.seq){
        slots[i].ready=esp_timer_get_time()+12000000;
        if(slots[i].d.seq>next_seq)next_seq=slots[i].d.seq;
    }
    version=1;atomic_store(&storage_ready,true);
    if(next_seq)don_sync_force();
    if(writer)xTaskNotifyGive(writer);
}
void don_outbox_wake(void){if(writer)xTaskNotifyGive(writer);}
void don_outbox_start(void){
    nvs_ok=nvs_open("don_outbox",NVS_READWRITE,&disk)==ESP_OK;
    slots=heap_caps_calloc(DON_OUTBOX_MAX,sizeof(*slots),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!slots)goto disk_fail;
    lock=xSemaphoreCreateMutex();if(!lock)goto memory_fail;
    load_nvs();
    if(xTaskCreate(run,"don_outbox",7168,NULL,4,&writer)==pdPASS)return;
    vSemaphoreDelete(lock);lock=NULL;
memory_fail:free(slots);slots=NULL;
disk_fail:if(nvs_ok)nvs_close(disk);
}
