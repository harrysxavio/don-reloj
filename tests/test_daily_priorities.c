#include "don_task_cache.h"
#include <assert.h>
#include <string.h>
static don_cache_t cache;
static don_task_item_t visible[5];
static void set(don_task_item_t *t,const char *id,const char *owner,const char *state,
                const char *priority,const char *date)
{
    snprintf(t->id,sizeof(t->id),"%s",id);
    snprintf(t->owner,sizeof(t->owner),"%s",owner);
    snprintf(t->state,sizeof(t->state),"%s",state);
    snprintf(t->priority,sizeof(t->priority),"%s",priority);
    snprintf(t->focus_date,sizeof(t->focus_date),"%s",date);
}
int main(void)
{
    const char *today="2026-12-04",*yesterday="2026-12-03";
    set(&cache.focus[0],"selected","Yo","En curso","Baja",today);
    set(&cache.focus[1],"previous","Yo","Pendiente","Alta",yesterday);
    cache.focus_n=2;
    cache.all[0]=cache.focus[0];
    set(&cache.all[1],"coworker","Analista","Pendiente","Alta",today);
    set(&cache.all[2],"done","Yo","Hecha","Alta",today);
    set(&cache.all[3],"unmarked","Yo","Pendiente","Alta","");
    set(&cache.all[4],"local-mark","Yo","Pendiente","Media",today);
    cache.all_n=5;
    assert(don_cache_today(&cache,today,visible)==2);
    assert(!strcmp(visible[0].id,"selected")&&!strcmp(visible[1].id,"local-mark"));
    assert(don_cache_today(&cache,"2026-12-05",visible)==0);
    assert(don_cache_today(&cache,"",visible)==0);
    assert(don_cache_today(NULL,today,visible)==0);
    puts("Only my active, marked tasks for today; no duplicate, stale, coworker or high-but-unmarked rows.");
}
