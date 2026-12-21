#define _POSIX_C_SOURCE 200809L
#include "don_task_cache.h"
#include "don_focus_policy.h"
#include <string.h>
#include <stddef.h>
#include <unistd.h>

static unsigned rank(const char *p)
{
    return !strcmp(p,"Alta")?0:!strcmp(p,"Media")?1:!strcmp(p,"Baja")?2:3;
}
static bool before(const don_task_item_t *a,const don_task_item_t *b)
{
    unsigned ar=rank(a->priority),br=rank(b->priority);
    if(ar!=br)return ar<br;
    int date=strcmp(a->created,b->created);
    return date?date>0:strcmp(a->id,b->id)<0;
}
static bool apply(don_task_item_t *rows,uint32_t *count,const don_task_item_t *t,bool keep)
{
    for(unsigned i=0;i<*count;i++)if(!strcmp(rows[i].id,t->id)) {
        memmove(&rows[i],&rows[i+1],(--*count-i)*sizeof(*rows));
        memset(&rows[*count],0,sizeof(*rows));
        break;
    }
    if(!keep)return false;
    unsigned i=0;while(i<*count&&!before(t,&rows[i]))i++;
    bool full=*count==DON_CACHE_ROWS;
    if(i==DON_CACHE_ROWS)return true;
    if(!full)++*count;
    memmove(&rows[i+1],&rows[i],(*count-i-1)*sizeof(*rows));
    rows[i]=*t;
    return full;
}
void don_cache_apply(don_cache_t *c,const don_task_item_t *t)
{
    bool active=strcmp(t->state,"Hecha")!=0;
    bool over=apply(c->all,&c->all_n,t,active);
    over=apply(c->mine,&c->mine_n,t,active&&!strcmp(t->owner,"Yo")&&!strcmp(t->priority,"Alta"))||over;
    for(unsigned i=0;i<c->focus_n;i++)if(!strcmp(c->focus[i].id,t->id)){
        memmove(&c->focus[i],&c->focus[i+1],(--c->focus_n-i)*sizeof(*t));break;
    }
    if(active&&!strcmp(t->owner,"Yo")&&t->focus_date[0]&&c->focus_today[0]
       &&!strcmp(t->focus_date,c->focus_today)&&c->focus_n<5)c->focus[c->focus_n++]=*t;
    c->more=c->more||over;
}
unsigned don_cache_today(const don_cache_t *c,const char *day,don_task_item_t selected[5])
{
    if(!c||!day||!day[0])return 0;
    unsigned n=0;
    const don_task_item_t *groups[]={c->focus,c->all};
    const unsigned count[]={c->focus_n,c->all_n};
    for(unsigned g=0;g<2;g++)for(unsigned i=0;i<count[g]&&n<5;i++){
        const don_task_item_t *task=&groups[g][i];
        if(!don_focus_eligible(task->owner,task->state)||!don_focus_marked(task->focus_date,day))continue;
        bool duplicate=false;
        for(unsigned j=0;j<n;j++)if(!strcmp(selected[j].id,task->id)){duplicate=true;break;}
        if(!duplicate)selected[n++]=*task;
    }
    return n;
}
bool don_cache_contains(const don_cache_t *c,const char *id)
{
    if(!c||!id||!*id)return false;
    for(uint32_t i=0;i<c->all_n;i++)if(!strcmp(c->all[i].id,id))return true;
    for(uint32_t i=0;i<c->mine_n;i++)if(!strcmp(c->mine[i].id,id))return true;
    return false;
}
const don_task_item_t *don_cache_pending(const don_cache_t *c)
{
    if(c)for(unsigned i=0;i<c->mine_n;i++)
        if(!strcmp(c->mine[i].state,"Pendiente"))return &c->mine[i];
    return NULL;
}
static uint32_t checksum(const don_cache_t *c)
{
    const unsigned char *p=(const unsigned char *)c;
    uint32_t h=2166136261u;
    for(size_t i=0;i<sizeof(*c);i++)h=(h^p[i])*16777619u;
    return h;
}
typedef struct { uint32_t magic,length,sequence,hash; } Header;
#define DON_CACHE_MAGIC 0x444f4e34u
static FILE *slot(const char *base,unsigned slot,const char *mode)
{
    char path[128];
    int n=snprintf(path,sizeof(path),"%s%u.BIN",base,slot);
    return n<0||(size_t)n>=sizeof(path)?NULL:fopen(path,mode);
}
bool don_cache_save(const char *base,const don_cache_t *c,uint32_t sequence)
{
    FILE *f=slot(base,sequence&1,"wb");
    if(!f)return false;
    Header h={DON_CACHE_MAGIC,sizeof(*c),sequence,checksum(c)};
    bool ok=fwrite(&h,sizeof(h),1,f)==1&&fwrite(c,sizeof(*c),1,f)==1&&fflush(f)==0&&fsync(fileno(f))==0;
    return fclose(f)==0&&ok;
}
static bool rows_valid(const don_task_item_t *rows,uint32_t n)
{
    if(n>DON_CACHE_ROWS)return false;
    for(unsigned i=0;i<n;i++) {
        const don_task_item_t *t=&rows[i];
        if(!t->id[0]||t->id[sizeof(t->id)-1]||t->name[sizeof(t->name)-1]||
           t->owner[sizeof(t->owner)-1]||t->state[sizeof(t->state)-1]||
           t->priority[sizeof(t->priority)-1]||t->created[sizeof(t->created)-1]||t->description[sizeof(t->description)-1]||
           t->focus_date[sizeof(t->focus_date)-1])return false;
    }
    return true;
}
static uint32_t read_slot(const char *base,unsigned index,don_cache_t *c,bool check)
{
    FILE *f=slot(base,index,"rb");
    if(!f)return 0;
    Header h={0};
    bool ok=fread(&h,sizeof(h),1,f)==1&&h.magic==DON_CACHE_MAGIC&&h.length==sizeof(*c)&&h.sequence;
    if(ok&&check)ok=fread(c,sizeof(*c),1,f)==1&&fgetc(f)==EOF&&h.hash==checksum(c)
        &&rows_valid(c->all,c->all_n)&&rows_valid(c->mine,c->mine_n)
        &&c->focus_n<=5&&rows_valid(c->focus,c->focus_n)&&!c->focus_today[10];
    fclose(f);
    return ok?h.sequence:0;
}
uint32_t don_cache_load(const char *base,don_cache_t *c)
{
    uint32_t n0=read_slot(base,0,c,false),n1=read_slot(base,1,c,false);
    unsigned preferred=n1>n0;
    uint32_t n=read_slot(base,preferred,c,true);
    if(!n)n=read_slot(base,preferred^1u,c,true);
    if(!n)memset(c,0,sizeof(*c));
    return n;
}

#include "don_cache_legacy.inc"
