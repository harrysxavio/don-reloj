#include <stdbool.h>
#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>

typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(lock) do{assert(!*(lock));*(lock)=1;}while(0)
#define portEXIT_CRITICAL(lock) do{assert(*(lock));*(lock)=0;}while(0)
#define ESP_OK 0

static bool wifi_started=true, station_ready=true, online, scanning;
static unsigned attempts;
static int next_rc=ESP_OK;
static atomic_uint wifi_join_at;
static uint32_t now=100;
static uint32_t wifi_clock(void){return now;}
static bool don_online(void){return online;}
static bool don_wifi_scan_active(void){return scanning;}
static int esp_wifi_connect(void){attempts++;return next_rc;}

#include "don_wifi_backoff.inc"

static void elapsed(uint32_t n){now+=n;don_wifi_retry_tick();}

int main(void)
{
    static const uint32_t expected[]={2000,5000,10000,20000,30000,30000};
    for(unsigned i=0;i<sizeof(expected)/sizeof(expected[0]);i++){
        wifi_retry_queue(false);
        elapsed(expected[i]-1);
        wifi_retry_queue(false); /* duplicate event near deadline */
        assert(attempts==i);
        elapsed(1);
        assert(attempts==i+1&&atomic_load(&wifi_join_at)==now);
        elapsed(1); assert(attempts==i+1);
    }

    wifi_retry_clear(); wifi_retry_queue(false);
    scanning=true; elapsed(5100); assert(attempts==6);
    scanning=false; elapsed(1); assert(attempts==7);
    wifi_retry_queue(false); wifi_retry_cancel(); /* STA_CONNECTED, DHCP pending */
    elapsed(9999); assert(attempts==7);
    wifi_retry_queue(false); online=true; wifi_retry_clear(); /* GOT_IP */
    elapsed(9999); assert(attempts==7);
    online=false; wifi_retry_queue(false); elapsed(1999); assert(attempts==7);
    elapsed(1); assert(attempts==8);

    wifi_retry_clear(); wifi_retry_queue(true);
    next_rc=-1;
    elapsed(749); assert(attempts==8);
    elapsed(1); assert(attempts==9);
    elapsed(749); assert(attempts==9);
    next_rc=ESP_OK;
    elapsed(1); assert(attempts==10);

    now=UINT32_MAX-100;
    wifi_retry_clear(); wifi_retry_queue(false);
    elapsed(1999); assert(attempts==10);
    elapsed(1); assert(attempts==11);
    wifi_retry_queue(false);
    wifi_started=false;
    elapsed(10000); assert(attempts==11);
    wifi_started=true; station_ready=false;
    elapsed(10000); assert(attempts==11);
    puts("Wi-Fi backoff, duplicate events, scan, DHCP, manual retry and wraparound OK");
}
