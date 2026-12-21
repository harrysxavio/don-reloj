#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define DON_CACHE_ROWS 48
typedef struct {
    char id[36], name[801], priority[9], owner[9], state[13], created[25];
    char description[5601], focus_date[11];
} don_task_item_t;
typedef struct {
    uint32_t all_n,mine_n;
    bool more;
    don_task_item_t all[DON_CACHE_ROWS], mine[DON_CACHE_ROWS];
    uint32_t focus_n;
    don_task_item_t focus[5];
    char focus_today[11];
} don_cache_t;
void don_cache_apply(don_cache_t *cache,const don_task_item_t *item);
unsigned don_cache_today(const don_cache_t *cache,const char *day,don_task_item_t selected[5]);
bool don_cache_contains(const don_cache_t *cache,const char *id);
const don_task_item_t *don_cache_pending(const don_cache_t *cache);
bool don_cache_save(const char *base,const don_cache_t *cache,uint32_t sequence);
uint32_t don_cache_load(const char *base,don_cache_t *cache);
bool don_cache_load_legacy(const char *base,don_cache_t *cache);
