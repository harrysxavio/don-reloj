"""Exercise actual don_io.c Wi-Fi candidate code with a mocked ESP driver/NVS."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
c=(root/"firmware/main/don_io.c").read_text()
code=c[c.index("static bool wifi_apply("):c.index("\nbool don_record(")]
with tempfile.TemporaryDirectory() as d:
 p=Path(d)
 (p/"test.c").write_text(r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
typedef struct {struct{uint8_t ssid[32],password[64];struct{int authmode;}threshold;}sta;} wifi_config_t;
typedef struct {uint8_t ssid[33];} wifi_ap_record_t;
typedef int nvs_handle_t;
typedef struct { uint8_t ssid[32];uint8_t password[64]; } DonWifiStore;
enum {ESP_OK,WIFI_IF_STA,WIFI_AUTH_OPEN,WIFI_AUTH_WPA2_PSK, NVS_READWRITE,CONNECTED};
static wifi_config_t driver,wifi_previous,wifi_candidate;
static atomic_bool wifi_pending,wifi_link_associated;
static bool wifi_started=true,previous_ready,station_ready=true,scan,ip,association,nvs_error;
static atomic_uint wifi_join_at;
static unsigned net=1, writes, commits, direct_connects, retry_clears;
static DonWifiStore saved;
static wifi_ap_record_t seen;
static bool don_online(void){return ip;}
static bool don_wifi_clock_only(void){return false;}
static unsigned wifi_clock(void){return 77;}
static bool don_wifi_scan_active(void){return scan;}
static int xEventGroupClearBits(unsigned group,int bits){assert(group==net&&bits==CONNECTED);ip=false;return 0;}
static int esp_wifi_disconnect(void){association=false;return 0;}
static void wifi_retry_clear(void){retry_clears++;}
static void wifi_retry_queue(bool manual){(void)manual;assert(false);}
static int esp_wifi_connect(void){direct_connects++;return 0;}
static int esp_wifi_sta_get_ap_info(wifi_ap_record_t *a){*a=seen;return association?0:1;}
static int esp_wifi_set_config(int ifc,const wifi_config_t *s){assert(ifc==WIFI_IF_STA);driver=*s;return ESP_OK;}
static int esp_wifi_get_config(int ifc,wifi_config_t *s){assert(ifc==WIFI_IF_STA);*s=driver;return ESP_OK;}
static int nvs_open(const char* ns,int m,nvs_handle_t *h){assert(!strcmp(ns,"don_demo")&&m==NVS_READWRITE);*h=1;return 0;}
static int nvs_set_blob(int h,const char *k,const void*p,size_t n){
    assert(h==1&&!strcmp(k,"wifi_station")&&n==sizeof(saved));if(nvs_error)return 1;
    memcpy(&saved,p,n);writes++;return 0;
}
static int nvs_commit(int h){assert(h==1);commits++;return 0;}
static void nvs_close(int h){assert(h==1);}
''' + code + r'''
static void got_ip(const char *ssid){ip=association=true;snprintf((char*)seen.ssid,sizeof(seen.ssid),"%s",ssid);}
int main(void){
    strcpy((char*)driver.sta.ssid,"Anterior");strcpy((char*)driver.sta.password,"old-12345");
    scan=true;assert(!don_wifi_configure("Nueva","test-45678"));scan=false;
    assert(!don_wifi_configure("Nueva","corta"));
    assert(don_wifi_configure("Nueva","test-45678"));assert(wifi_pending);assert(writes==0);
    got_ip("Anterior");assert(!don_wifi_candidate_online());
    assert(!don_wifi_finish_join(false));
    assert(!wifi_pending&&!strcmp((char*)driver.sta.ssid,"Anterior"));
    assert(writes==0&&commits==0);
    assert(don_wifi_configure("Nueva","test-45678"));got_ip("Nueva");
    assert(don_wifi_candidate_online());assert(don_wifi_finish_join(true));
    assert(writes==1&&commits==1&&!strcmp((char*)saved.ssid,"Nueva"));
    assert(don_wifi_configure("Abierta",""));assert(driver.sta.threshold.authmode==WIFI_AUTH_OPEN);
    got_ip("Abierta");nvs_error=true;assert(!don_wifi_finish_join(true));
    assert(!strcmp((char*)driver.sta.ssid,"Nueva")&&writes==1&&commits==1);
    assert(direct_connects==5&&retry_clears==5);
    puts("Wi-Fi join only saves on matching SSID + IP; wrong secret and NVS failure restore prior network");
}
''')
 subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror",str(p/"test.c"),"-o",str(p/"test")],check=True)
 subprocess.run([str(p/"test")],check=True)
