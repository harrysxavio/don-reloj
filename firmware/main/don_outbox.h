#pragma once
#include "don_outbox_policy.h"
#include "don_task_cache.h"
typedef enum { DON_QUEUE_OK, DON_QUEUE_FULL, DON_QUEUE_DISK, DON_QUEUE_INVALID } don_queue_result_t;
typedef enum { DON_OUTBOX_QUEUED, DON_OUTBOX_SENDING, DON_OUTBOX_UNCERTAIN, DON_OUTBOX_BLOCKED } don_outbox_state_t;
typedef struct { char name[100]; don_outbox_state_t state; bool is_new,is_focus; } don_outbox_row_t;
typedef struct {
    unsigned version,count,rejected,confirmed,capacity; bool sd;
    char error[112];
    don_outbox_row_t rows[DON_OUTBOX_MAX];
} don_outbox_snapshot_t;
void don_outbox_start(void);
void don_outbox_wake(void);
don_queue_result_t don_outbox_add(const don_task_item_t *item,const char *description);
don_queue_result_t don_outbox_edit_text(const don_task_item_t *item);
bool don_outbox_snapshot(don_outbox_snapshot_t *s);
void don_outbox_retry(void);
void don_outbox_pending_values(don_task_item_t *item);
bool don_outbox_ready(void);
void don_outbox_sd_ready(bool mounted);
bool don_outbox_focus(const char *id,bool selected,const char *day);
void don_outbox_overlay(don_cache_t *ui);
