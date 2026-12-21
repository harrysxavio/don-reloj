/* Included in don_io.c after wifi_clock(). All schedule updates run under a
 * tiny critical section. Network calls occur outside it.
 */
#include "don_wifi_backoff.h"

static portMUX_TYPE wifi_retry_lock=portMUX_INITIALIZER_UNLOCKED;
static don_wifi_backoff_t wifi_retry;

static void wifi_retry_clear(void)
{
    portENTER_CRITICAL(&wifi_retry_lock);
    don_wifi_backoff_clear(&wifi_retry);
    portEXIT_CRITICAL(&wifi_retry_lock);
}

static void wifi_retry_cancel(void)
{
    portENTER_CRITICAL(&wifi_retry_lock);
    don_wifi_backoff_cancel(&wifi_retry);
    portEXIT_CRITICAL(&wifi_retry_lock);
}

static void wifi_retry_queue(bool manual)
{
    const uint32_t now=wifi_clock();
    portENTER_CRITICAL(&wifi_retry_lock);
    don_wifi_backoff_queue(&wifi_retry,now,manual);
    portEXIT_CRITICAL(&wifi_retry_lock);
}

void don_wifi_retry_tick(void)
{
    if(!wifi_started||!station_ready||don_online()||don_wifi_scan_active()) return;
    const uint32_t now=wifi_clock();
    bool manual=false;
    portENTER_CRITICAL(&wifi_retry_lock);
    const bool due=don_wifi_backoff_take(&wifi_retry,now,&manual);
    portEXIT_CRITICAL(&wifi_retry_lock);
    if(!due) return;
    /* A race with the UI scan is harmless: defer and let scan completion take
     * the direct-connect path. Never hold our lock while calling ESP-IDF. */
    if(!station_ready||don_online()) return;
    if(don_wifi_scan_active()){
        wifi_retry_queue(manual);
        return;
    }
    atomic_store(&wifi_join_at,now?now:1u);
    if(esp_wifi_connect()!=ESP_OK&&station_ready&&!don_online()) wifi_retry_queue(manual);
}
