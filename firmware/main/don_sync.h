#pragma once
#include "don_task_cache.h"
#include <time.h>

typedef enum { DON_CHECK_NONE, DON_CHECK_WAIT, DON_CHECK_RUNNING, DON_CHECK_OK, DON_CHECK_FAIL } don_sync_check_t;
typedef struct {
    unsigned version,data_version;
    uint32_t completed;
    don_sync_check_t check;
    char check_info[112];
    bool available,working,failed,sd;
    time_t updated;
    char error[112];
} don_sync_state_t;
void don_sync_start(void);
void don_sync_hint(void);
void don_sync_force(void);
bool don_sync_check(void);
void don_sync_foreground(bool active);
void don_sync_writing(bool active);
bool don_sync_verified(const don_task_item_t *item,bool create,bool content,time_t updated_since);
bool don_sync_snapshot(don_cache_t *out,don_sync_state_t *state);
bool don_sync_snapshot_force(don_cache_t *out,don_sync_state_t *state);
bool don_sync_read_state(don_sync_state_t *out);
void don_sync_change(const don_task_item_t *item);
void don_sync_apply_focus(const char *id,const char *date);
bool don_sync_post(const char *route,const char *body,char *reply,size_t cap,char *error,size_t error_cap);
void don_sync_apply_edit(const don_task_item_t *change,bool content);
