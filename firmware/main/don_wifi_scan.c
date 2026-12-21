#include "don_wifi_scan.h"

#include <stddef.h>
#include <string.h>
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* This snapshot is always copied under the same lock. No driver or task
 * operations run with the lock held. */
static portMUX_TYPE snapshot_lock = portMUX_INITIALIZER_UNLOCKED;
static don_wifi_scan_snapshot_t current_scan;

__attribute__((weak)) void don_wifi_scan_on_finished(void) {}

static don_wifi_scan_security_t classify(wifi_auth_mode_t authmode)
{
    switch (authmode) {
        case WIFI_AUTH_OPEN:
            return DON_WIFI_SCAN_OPEN;
        case WIFI_AUTH_WPA2_PSK:
        case WIFI_AUTH_WPA_WPA2_PSK:
        case WIFI_AUTH_WPA3_PSK:
        case WIFI_AUTH_WPA2_WPA3_PSK:
            return DON_WIFI_SCAN_PERSONAL;
        default:
            return DON_WIFI_SCAN_OTHER;
    }
}

/* SSID can contain arbitrary bytes, but do not hand hidden, malformed UTF-8,
 * control characters or formatting overrides to the UI. Keep the original
 * bytes of any supported name for joining, not a display-transformed name. */
static bool valid_ssid(const uint8_t *name, size_t n)
{
    if (n == 0 || n > 32) return false;
    for (size_t i = 0; i < n; ) {
        uint8_t first = name[i++];
        uint32_t cp = first;
        uint32_t minimum = 0;
        size_t extra = 0;
        if (first < 0x80) {
            if (first < 0x20 || first == 0x7f) return false;
            continue;
        } else if (first >= 0xc2 && first <= 0xdf) {
            extra = 1; minimum = 0x80; cp = first & 0x1fu;
        } else if (first >= 0xe0 && first <= 0xef) {
            extra = 2; minimum = 0x800; cp = first & 0x0fu;
        } else if (first >= 0xf0 && first <= 0xf4) {
            extra = 3; minimum = 0x10000; cp = first & 0x07u;
        } else return false;
        if (extra > n - i) return false;
        while (extra--) {
            uint8_t following = name[i++];
            if ((following & 0xc0u) != 0x80u) return false;
            cp = (cp << 6u) | (following & 0x3fu);
        }
        if (cp < minimum || cp > 0x10ffffu ||
            (cp >= 0x80u && cp <= 0x9fu) ||
            (cp >= 0xd800u && cp <= 0xdfffu) ||
            (cp >= 0x2028u && cp <= 0x202eu) ||
            (cp >= 0x2066u && cp <= 0x2069u)) return false;
    }
    return true;
}

static void add_ap(don_wifi_scan_snapshot_t *out, const wifi_ap_record_t *record)
{
    const size_t n = strnlen((const char *)record->ssid, sizeof(record->ssid));
    if (!valid_ssid(record->ssid, n)) return;
    const don_wifi_scan_security_t security = classify(record->authmode);
    size_t insert = out->count;
    for (size_t i = 0; i < out->count; i++) {
        if (out->ap[i].security == security && !strcmp(out->ap[i].ssid, (const char *)record->ssid)) {
            if (out->ap[i].rssi >= record->rssi) return;
            insert = i;
            break;
        }
    }
    if (insert == out->count) {
        if (insert < DON_WIFI_SCAN_MAX) {
            out->count++;
        } else {
            insert--;
            if (record->rssi <= out->ap[insert].rssi) return;
        }
    }
    while (insert > 0 && out->ap[insert - 1].rssi < record->rssi) {
        out->ap[insert] = out->ap[insert - 1];
        insert--;
    }
    don_wifi_scan_ap_t *ap = &out->ap[insert];
    memcpy(ap->ssid, record->ssid, n);
    ap->ssid[n] = '\0';
    ap->rssi = record->rssi;
    ap->security = security;
}

static void publish(don_wifi_scan_snapshot_t *result)
{
    portENTER_CRITICAL(&snapshot_lock);
    result->revision = current_scan.revision + 1u;
    current_scan = *result;
    portEXIT_CRITICAL(&snapshot_lock);
}

static void scan_worker(void *arg)
{
    (void)arg;
    don_wifi_scan_snapshot_t result = { .stage = DON_WIFI_SCAN_FAILED };
    /* Active scan with ESP-IDF dwell defaults. Never disconnect the station or
     * update credentials just to show nearby networks. If a pending join
     * already owns the radio, allow it to settle before giving up. */
    enum { max_tries = 5, retry_ms = 420, ap_budget = 96 };
    for (unsigned try = 0; try < max_tries; try++) {
        result.error = esp_wifi_scan_start(NULL, true);
        if (result.error != ESP_ERR_WIFI_STATE || try + 1u == max_tries) break;
        vTaskDelay(pdMS_TO_TICKS(retry_ms));
    }
    if (result.error == ESP_OK) {
        uint16_t count = 0;
        result.error = esp_wifi_scan_get_ap_num(&count);
        if (result.error == ESP_OK) {
            if (count > ap_budget) count = ap_budget;
            for (uint16_t i = 0; i < count; i++) {
                wifi_ap_record_t record;
                result.error = esp_wifi_scan_get_ap_record(&record);
                if (result.error != ESP_OK) break;
                add_ap(&result, &record);
            }
        }
        esp_wifi_clear_ap_list();
    } else if (result.error == ESP_ERR_WIFI_TIMEOUT) {
        esp_wifi_scan_stop();
        esp_wifi_clear_ap_list();
    }
    if (result.error == ESP_OK) {
        result.stage = DON_WIFI_SCAN_READY;
    } else {
        result.count = 0;
    }
    publish(&result);
    don_wifi_scan_on_finished();
    vTaskDelete(NULL);
}

bool don_wifi_scan_start(void)
{
    portENTER_CRITICAL(&snapshot_lock);
    if (current_scan.stage == DON_WIFI_SCAN_RUNNING) {
        portEXIT_CRITICAL(&snapshot_lock);
        return false;
    }
    current_scan.stage = DON_WIFI_SCAN_RUNNING;
    current_scan.revision++;
    current_scan.error = ESP_OK;
    current_scan.count = 0;
    portEXIT_CRITICAL(&snapshot_lock);
    if (xTaskCreate(scan_worker, "don_wifi_scan", 3072, NULL, 3, NULL) != pdPASS) {
        don_wifi_scan_snapshot_t result = {.stage = DON_WIFI_SCAN_FAILED, .error = ESP_ERR_NO_MEM};
        publish(&result);
        return false;
    }
    return true;
}

bool don_wifi_scan_active(void)
{
    portENTER_CRITICAL(&snapshot_lock);
    bool active = current_scan.stage == DON_WIFI_SCAN_RUNNING;
    portEXIT_CRITICAL(&snapshot_lock);
    return active;
}

void don_wifi_scan_snapshot(don_wifi_scan_snapshot_t *out)
{
    if (!out) return;
    portENTER_CRITICAL(&snapshot_lock);
    *out = current_scan;
    portEXIT_CRITICAL(&snapshot_lock);
}
