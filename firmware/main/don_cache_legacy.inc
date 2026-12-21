/* Read the two V3.3 cache files using the original binary layout. A new
   firmware never overwrites them, so older firmware remains recoverable. */
typedef struct {
    char id[36], name[801], priority[9], owner[9], state[13], created[25];
} LegacyTask;
typedef struct {
    uint32_t all_n,mine_n;
    bool more;
    LegacyTask all[48],mine[48];
} LegacyLayout;
_Static_assert(offsetof(don_task_item_t,description)==sizeof(LegacyTask),"task prefix changed");
static bool old_bytes(FILE *f,void *p,size_t n,uint32_t *sum)
{
    if(fread(p,1,n,f)!=n)return false;
    const unsigned char *bytes=p;
    for(size_t j=0;j<n;j++)*sum=(*sum^bytes[j])*16777619u;
    return true;
}
static uint32_t old_read(const char *base,unsigned index,don_cache_t *c,bool check)
{
    FILE *f=slot(base,index,"rb");
    if(!f)return 0;
    Header h={0};
    bool ok=fread(&h,sizeof(h),1,f)==1&&h.magic==0x444f4e32u&&h.length==sizeof(LegacyLayout)&&h.sequence;
    if(ok&&check){
        unsigned char prefix[offsetof(LegacyLayout,all)],padding[4];
        uint32_t sum=2166136261u,n[2]={0};
        memset(c,0,sizeof(*c));
        ok=old_bytes(f,prefix,sizeof(prefix),&sum);
        if(ok){
            memcpy(n,prefix,sizeof(n));
            c->all_n=n[0];c->mine_n=n[1];c->more=prefix[offsetof(LegacyLayout,more)]==1;
            ok=n[0]<=48&&n[1]<=48&&prefix[offsetof(LegacyLayout,more)]<=1;
        }
        for(unsigned g=0;g<2&&ok;g++){
            don_task_item_t *out=g?c->mine:c->all;
            for(unsigned i=0;i<48&&ok;i++){
                LegacyTask v;
                ok=old_bytes(f,&v,sizeof(v),&sum);
                if(ok&&i<n[g])memcpy(&out[i],&v,sizeof(v));
            }
        }
        const size_t tail=sizeof(LegacyLayout)-sizeof(prefix)-96*sizeof(LegacyTask);
        ok=ok&&tail<=sizeof(padding)&&old_bytes(f,padding,tail,&sum)&&fgetc(f)==EOF&&!ferror(f)
            &&sum==h.hash&&rows_valid(c->all,c->all_n)&&rows_valid(c->mine,c->mine_n);
    }
    fclose(f);
    return ok?h.sequence:0;
}
bool don_cache_load_legacy(const char *base,don_cache_t *c)
{
    uint32_t a=old_read(base,0,c,false),b=old_read(base,1,c,false);
    unsigned preferred=b>a;
    if((a||b)&&(old_read(base,preferred,c,true)||old_read(base,preferred^1u,c,true)))return true;
    memset(c,0,sizeof(*c));return false;
}
