#pragma once
#include <stdio.h>
#include <string.h>
#include "cJSON.h"
#include "don_task_cache.h"

static inline void don_sync_page_field(char *dest,size_t cap,const cJSON *row,const char *key)
{
    const char *value=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(row,key));
    if(!value)return;
    size_t n=strlen(value);
    if(n>=cap){n=cap-1;while(n&&((unsigned char)value[n]&0xc0)==0x80)n--;}
    memcpy(dest,value,n);dest[n]=0;
}
static inline bool don_sync_page_parse(const char *reply,unsigned limit,don_task_item_t *page,
                                        unsigned *received,bool *more,char *reason,size_t cap)
{
    cJSON *doc=cJSON_ParseWithOpts(reply,NULL,true);
    const cJSON *array=cJSON_GetObjectItemCaseSensitive(doc,"tasks");
    const cJSON *next=cJSON_GetObjectItemCaseSensitive(doc,"more");
    const char *why=NULL;
    if(!doc)why="Google no devolvio JSON para la lista.";
    else if(!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(doc,"ok"))){
        why="Apps Script no confirmo la lectura.";
        if(reason&&cap&&reason[0]){cJSON_Delete(doc);return false;}
    } else if(!cJSON_IsArray(array)||!cJSON_IsBool(next)||cJSON_GetArraySize(array)>(int)limit)
        why="Respuesta de lista no compatible. Revisa la version de Apps Script.";
    else {
        *more=cJSON_IsTrue(next);
        *received=(unsigned)cJSON_GetArraySize(array);
        if(*more&&!*received)why="Sheets entrego una pagina vacia con tareas pendientes.";
        const cJSON *row;
        unsigned i=0;
        cJSON_ArrayForEach(row,array){
            don_task_item_t *t=&page[i++];
            memset(t,0,sizeof(*t));
            don_sync_page_field(t->id,sizeof(t->id),row,"id");
            don_sync_page_field(t->name,sizeof(t->name),row,"name");
            don_sync_page_field(t->priority,sizeof(t->priority),row,"priority");
            don_sync_page_field(t->owner,sizeof(t->owner),row,"owner");
            don_sync_page_field(t->state,sizeof(t->state),row,"state");
            don_sync_page_field(t->created,sizeof(t->created),row,"created");
            don_sync_page_field(t->description,sizeof(t->description),row,"description");
            don_sync_page_field(t->focus_date,sizeof(t->focus_date),row,"focus_date");
            // Other fields may be blank on a manually amended row. Retain that
            // row, but never guess its owner, priority, or completion state.
            if(!t->id[0]||!t->name[0]){why="Sheets devolvio una tarea sin ID o sin nombre.";break;}
        }
    }
    if(why&&reason&&cap)snprintf(reason,cap,"%s",why);
    cJSON_Delete(doc);
    return !why;
}
