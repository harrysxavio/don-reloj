#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    DON_MANDO_OFF = 0, DON_MANDO_STARTING, DON_MANDO_WAIT_PAIR,
    DON_MANDO_ADVERTISING, DON_MANDO_CONNECTING, DON_MANDO_READY, DON_MANDO_ERROR, DON_MANDO_RETRY
} don_mando_state_t;

/* There is no pairing advertisement until pair() is called locally.
 * Only one PC is remembered. Call close() on exit or display sleep.
 * All Bluetooth and report work is asynchronous. */
bool don_mando_open(void);
bool don_mando_pair(void);
void don_mando_close(void);
bool don_mando_arrow(bool next);
bool don_mando_forget(void);
don_mando_state_t don_mando_state(void);
uint32_t don_mando_passkey(void); /* Zero when there is no code to show. */
bool don_mando_has_peer(void);

/* Relative HID pointer; all reports use the existing authenticated PC link.
 * X/Y and wheel accumulate within report limits. Clicks release automatically.
 * Clear queued pointer input when leaving the active touch surface. */
bool don_mando_mouse_ready(void);
bool don_mando_mouse_move(int dx,int dy);
bool don_mando_mouse_scroll(int delta);
bool don_mando_mouse_click(bool right);
void don_mando_mouse_clear(void);

#include "don_pc_proto.h"
bool don_pc_begin(unsigned seconds);
void don_pc_stop(void);
don_pc_state_t don_pc_snapshot(don_pc_sample_t *out);
bool don_pc_excel_begin(bool run);
don_excel_status_t don_pc_excel_result(int32_t *exitcode);
