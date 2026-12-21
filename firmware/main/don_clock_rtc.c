#include "don_clock_rtc.h"

#include "bsp/esp-bsp.h"
#include "driver/i2c_master.h"

#include <stdint.h>
#include <time.h>
#include <sys/time.h>

/* NXP PCF85063A data sheet, sections 7.2, 7.3 and 8.5:
 * https://www.nxp.com/docs/en/data-sheet/PCF85063A.pdf
 * Board RTC location: https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06
 * A single burst freezes the clock registers for a coherent read/write.
 * Do not change chip mode, divider, STOP, timer, alarm, interrupt or offset. */
enum {
    RTC_ADDR=0x51, RTC_CONTROL1=0x00, RTC_RAM=0x03, RTC_SECONDS=0x04,
    RTC_DON_UTC=0xd6, RTC_OS=0x80, RTC_STOP=0x20, RTC_12H=0x02, RTC_TIMEOUT=12
};
#define RTC_MIN_EPOCH INT64_C(1700000000)
#define RTC_END_EPOCH INT64_C(4102444800)
static bool rtc_epoch_ok(int64_t t) { return t>RTC_MIN_EPOCH&&t<RTC_END_EPOCH; }

static bool rtc_device(i2c_master_dev_handle_t *out)
{
    static i2c_master_dev_handle_t rtc;
    if(!rtc){
        i2c_master_bus_handle_t i2c=bsp_i2c_get_handle();
        if(!i2c)return false; /* leave the BSP to initialize and own the shared bus */
        const i2c_device_config_t cfg={
            .dev_addr_length=I2C_ADDR_BIT_LEN_7, .device_address=RTC_ADDR, .scl_speed_hz=100000
        };
        if(i2c_master_bus_add_device(i2c,&cfg,&rtc)!=ESP_OK){rtc=NULL;return false;}
    }
    *out=rtc;
    return true;
}
static bool rtc_read(i2c_master_dev_handle_t d,uint8_t reg,uint8_t *bytes,size_t n)
{
    return i2c_master_transmit_receive(d,&reg,1,bytes,n,RTC_TIMEOUT)==ESP_OK;
}
static bool rtc_write(i2c_master_dev_handle_t d,const uint8_t *bytes,size_t n)
{
    return i2c_master_transmit(d,bytes,n,RTC_TIMEOUT)==ESP_OK;
}
static int rtc_unbcd(unsigned x,int lo,int hi)
{
    unsigned a=x>>4,b=x&15u;
    int v=(int)(a*10u+b);
    return a<=9&&b<=9&&v>=lo&&v<=hi?v:-1;
}
static uint8_t rtc_bcd(unsigned v) { return (uint8_t)(((v/10)<<4)|(v%10)); }
static bool rtc_leap(unsigned y) { return y%4==0; } /* 2000–2099 only */
static unsigned rtc_month_days(unsigned y,unsigned m)
{
    static const uint8_t days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return days[m-1]+(m==2&&rtc_leap(y));
}

static bool rtc_decode(const uint8_t *b,uint8_t control,int64_t *utc)
{
    if((control&RTC_STOP)||(b[0]&RTC_OS))return false;
    const int ss=rtc_unbcd(b[0]&0x7f,0,59),mm=rtc_unbcd(b[1]&0x7f,0,59);
    const int dd=rtc_unbcd(b[3]&0x3f,1,31),month=rtc_unbcd(b[5]&0x1f,1,12);
    const int yy=rtc_unbcd(b[6],0,99);
    int hh;
    if(control&RTC_12H){
        hh=rtc_unbcd(b[2]&0x1f,1,12);
        if(hh>=1)hh=(hh%12)+((b[2]&0x20)?12:0);
    }else hh=rtc_unbcd(b[2]&0x3f,0,23);
    if(ss<0||mm<0||hh<0||dd<1||month<1||yy<0)return false;
    if((unsigned)dd>rtc_month_days((unsigned)yy,(unsigned)month))return false;
    unsigned days=0;
    for(unsigned y=0;y<(unsigned)yy;y++)days+=365u+rtc_leap(y);
    for(unsigned m=1;m<(unsigned)month;m++)days+=rtc_month_days((unsigned)yy,m);
    days+=(unsigned)dd-1;
    if((b[4]&7u)!=(6u+days)%7u)return false; /* Sunday's 0; 2000-01-01 Saturday. */
    *utc=INT64_C(946684800)+INT64_C(86400)*days+3600*hh+60*mm+ss;
    return rtc_epoch_ok(*utc);
}

bool don_clock_rtc_restore(void)
{
    if(rtc_epoch_ok((int64_t)time(NULL)))return false;
    i2c_master_dev_handle_t dev;
    uint8_t control,bytes[8];
    int64_t saved;
    if(!rtc_device(&dev)||!rtc_read(dev,RTC_CONTROL1,&control,1)||
       !rtc_read(dev,RTC_RAM,bytes,sizeof(bytes))||bytes[0]!=RTC_DON_UTC||
       !rtc_decode(bytes+1,control,&saved))return false;
    const time_t seconds=(time_t)saved;
    if((int64_t)seconds!=saved||rtc_epoch_ok((int64_t)time(NULL)))return false;
    struct timeval tv={.tv_sec=seconds,.tv_usec=0};
    return settimeofday(&tv,NULL)==0;
}

bool don_clock_rtc_save(void)
{
    i2c_master_dev_handle_t dev;
    uint8_t control;
    if(!rtc_device(&dev)||!rtc_read(dev,RTC_CONTROL1,&control,1)||(control&RTC_STOP))return false;
    const time_t now=time(NULL);
    struct tm tm;
    if(!rtc_epoch_ok((int64_t)now)||!gmtime_r(&now,&tm)||
       tm.tm_year<100||tm.tm_year>199)return false;

    uint8_t hours=rtc_bcd((unsigned)tm.tm_hour);
    if(control&RTC_12H){
        unsigned h=(unsigned)tm.tm_hour%12;
        hours=(uint8_t)(rtc_bcd(h?h:12)|(tm.tm_hour>=12?0x20:0));
    }
    /* Invalidate before updating, so a bus failure mid-write can't make
     * the next boot accept a partly updated RTC. A fresh RTC starts unmarked. */
    const uint8_t clear[]={RTC_RAM,0};
    const uint8_t set[]={RTC_SECONDS,rtc_bcd((unsigned)tm.tm_sec),rtc_bcd((unsigned)tm.tm_min),
        hours,rtc_bcd((unsigned)tm.tm_mday),(uint8_t)tm.tm_wday,rtc_bcd((unsigned)tm.tm_mon+1),
        rtc_bcd((unsigned)tm.tm_year-100)};
    if(!rtc_write(dev,clear,sizeof(clear))||!rtc_write(dev,set,sizeof(set)))return false;
    uint8_t recorded[7];
    int64_t checked;
    if(!rtc_read(dev,RTC_SECONDS,recorded,sizeof(recorded))||
       !rtc_decode(recorded,control,&checked)||checked<(int64_t)now||checked>(int64_t)now+2)return false;
    const uint8_t mark[]={RTC_RAM,RTC_DON_UTC};
    return rtc_write(dev,mark,sizeof(mark));
}
