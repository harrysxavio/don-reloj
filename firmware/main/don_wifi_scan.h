#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#define DON_WIFI_SCAN_MAX 12

typedef enum {
    DON_WIFI_SCAN_IDLE,
    DON_WIFI_SCAN_RUNNING,
    DON_WIFI_SCAN_READY,
    DON_WIFI_SCAN_FAILED,
} don_wifi_scan_stage_t;

typedef enum {
    DON_WIFI_SCAN_OPEN,
    DON_WIFI_SCAN_PERSONAL,
    DON_WIFI_SCAN_OTHER,
} don_wifi_scan_security_t;

typedef struct {
    char ssid[33];
    int8_t rssi;
    don_wifi_scan_security_t security;
} don_wifi_scan_ap_t;

typedef struct {
    don_wifi_scan_stage_t stage;
    uint32_t revision;
    esp_err_t error;
    uint8_t count;
    don_wifi_scan_ap_t ap[DON_WIFI_SCAN_MAX];
} don_wifi_scan_snapshot_t;

/* Starts work outside the LVGL thread. Returns false if already running or
 * the worker could not be created. Check the latest snapshot for errors. */
bool don_wifi_scan_start(void);
bool don_wifi_scan_active(void);
void don_wifi_scan_snapshot(don_wifi_scan_snapshot_t *out);

/* Optional Wi-Fi manager hook: called from the worker after active clears. */
void don_wifi_scan_on_finished(void);
