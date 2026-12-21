#define _POSIX_C_SOURCE 200809L
#include "don_focus_policy.h"
#include "don_task_cache.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
static don_cache_t cache,out;
static don_task_item_t task;
static void test_focus(void)
{
    struct tm tm={.tm_year=126,.tm_yday=337,.tm_wday=5,.tm_hour=7,.tm_min=59};
    const don_reminder_config_t config=DON_REMINDER_DEFAULT;
    assert(!don_focus_hour(&config,&tm));
    tm.tm_hour=8;tm.tm_min=0;
    long long first=don_focus_hour(&config,&tm);assert(first>0);
    tm.tm_min=59;assert(don_focus_hour(&config,&tm)==first);
    tm.tm_hour=9;assert(don_focus_hour(&config,&tm)==first+1);
    tm.tm_hour=10;assert(don_focus_hour(&config,&tm)==first+2);
    tm.tm_hour=17;tm.tm_min=29;assert(don_focus_hour(&config,&tm)==first+9);
    tm.tm_min=30;assert(!don_focus_hour(&config,&tm));
    tm.tm_wday=6;tm.tm_hour=8;assert(!don_focus_hour(&config,&tm));
    assert(don_focus_eligible("Yo","En curso")&&don_focus_eligible("Yo","Pendiente"));
    assert(!don_focus_eligible("Yo","Hecha")&&!don_focus_eligible("Analista","Pendiente"));
    assert(don_focus_marked("2026-12-04","2026-12-04"));
    assert(!don_focus_marked("2026-12-04","2026-12-05")&&!don_focus_marked("",""));
}
static void test_cache(void)
{
    strcpy(cache.focus_today,"2026-12-04");
    strcpy(task.owner,"Yo");strcpy(task.state,"En curso");strcpy(task.priority,"Alta");
    strcpy(task.created,"2026-12-04T09:00:00Z");strcpy(task.name,"Tabla de Databricks");
    memset(task.description,'x',sizeof(task.description)-1);
    for(unsigned i=0;i<DON_CACHE_ROWS+4;i++){
        snprintf(task.id,sizeof(task.id),"DON-%016x",i+1);
        don_cache_apply(&cache,&task);
    }
    strcpy(task.id,"DON-0000000000009999");strcpy(task.priority,"Baja");
    strcpy(task.focus_date,cache.focus_today);don_cache_apply(&cache,&task);
    assert(cache.all_n==DON_CACHE_ROWS&&cache.more);
    assert(cache.focus_n==1&&!strcmp(cache.focus[0].id,task.id));
    char temp[]="/tmp/don-cache34XXXXXX",base[96],path[112];assert(mkdtemp(temp));
    snprintf(base,sizeof(base),"%s/Tasks",temp);
    assert(don_cache_save(base,&cache,1));
    strcpy(task.state,"Hecha");don_cache_apply(&cache,&task);
    assert(cache.focus_n==0&&don_cache_save(base,&cache,2));
    assert(don_cache_load(base,&out)==2&&out.focus_n==0);
    snprintf(path,sizeof(path),"%s0.BIN",base);FILE *f=fopen(path,"wb");assert(f);fputc(0,f);fclose(f);
    assert(don_cache_load(base,&out)==1&&out.focus_n==1&&strlen(out.focus[0].description)==5600);
    remove(path);snprintf(path,sizeof(path),"%s1.BIN",base);remove(path);rmdir(temp);
}
int main(void){test_focus();test_cache();puts("Focus schedule, date reset, active states, long description, offline SD and CRC rollback: OK");}
