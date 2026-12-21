#define _DEFAULT_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

static time_t system_time;
static unsigned set_count;
static time_t fake_time(time_t *out)
{
    if(out)*out=system_time;
    return system_time;
}
static int fake_settimeofday(const struct timeval *tv,const struct timezone *zone)
{
    assert(tv&&!zone&&!tv->tv_usec);
    system_time=tv->tv_sec;
    set_count++;
    return 0;
}
#define time fake_time
#define settimeofday fake_settimeofday
#include "../firmware/main/don_clock_rtc.c"

static uint8_t registers[0x12];
static bool fail_save, bus_up=true, chip_up=true;
static unsigned reads,writes;
i2c_master_bus_handle_t bsp_i2c_get_handle(void) { return bus_up?(void *)&reads:NULL; }
int i2c_master_bus_add_device(i2c_master_bus_handle_t bus,const i2c_device_config_t *cfg,
                             i2c_master_dev_handle_t *out)
{
    assert(bus==&reads&&cfg->dev_addr_length==I2C_ADDR_BIT_LEN_7);
    assert(cfg->device_address==0x51&&cfg->scl_speed_hz==100000);
    *out=(void *)&writes;
    return 0;
}
int i2c_master_transmit_receive(i2c_master_dev_handle_t dev,const uint8_t *cmd,size_t cmdn,
                         uint8_t *out,size_t n,int timeout)
{
    assert(dev==&writes&&cmdn==1&&timeout>0);
    assert((*cmd==0&&n==1)||(*cmd==3&&n==8)||(*cmd==4&&n==7));
    reads++;
    if(!chip_up)return -1;
    memcpy(out,registers+*cmd,n);
    return 0;
}
int i2c_master_transmit(i2c_master_dev_handle_t dev,const uint8_t *cmd,size_t n,int timeout)
{
    assert(dev==&writes&&timeout>0&&((cmd[0]==3&&n==2)||(cmd[0]==4&&n==8)));
    writes++;
    if(!chip_up)return -1;
    memcpy(registers+cmd[0],cmd+1,fail_save&&cmd[0]==4?2:n-1);
    return fail_save&&cmd[0]==4?-1:0;
}
static void save_verify(time_t epoch,uint8_t h)
{
    system_time=epoch;
    assert(don_clock_rtc_save()&&registers[6]==h&&registers[3]==0xd6);
    unsigned earlier=reads;
    assert(!don_clock_rtc_restore()&&reads==earlier);
    system_time=0;
    assert(don_clock_rtc_restore()&&system_time==epoch);
}
int main(void)
{
    /* The fake offline clock must not invent a time when no board/RTC exists. */
    bus_up=false;
    assert(!don_clock_rtc_restore()&&!system_time&&!reads);
    bus_up=true;
    chip_up=false;
    assert(!don_clock_rtc_restore()&&!system_time);
    chip_up=true;
    uint8_t factory[]={0,0x47,0x19,0x13,6,0,0x12,0x26};
    memcpy(registers+3,factory,sizeof(factory));
    assert(!don_clock_rtc_restore()&&!set_count); /* demo-like date without synced marker */

    registers[1]=0xf4;registers[2]=0xf9;registers[0x0b]=0x7f;registers[0x11]=0x94;
    assert(setenv("TZ","<-04>4<-03>,M9.1.6/24,M4.1.6/24",1)==0);
    tzset();
    save_verify(INT64_C(1796563187),0x13); /* 2026-12-06 13:19:47 UTC; Santiago 10:19 */
    assert(registers[0]==0&&registers[1]==0xf4&&registers[2]==0xf9&&
           registers[0x0b]==0x7f&&registers[0x11]==0x94);
    assert(registers[4]==0x47&&registers[7]==6&&registers[8]==0&&registers[9]==0x12&&registers[10]==0x26);
    registers[4]|=0x80;system_time=0;
    assert(!don_clock_rtc_restore()&&!system_time); /* oscillator stopped */

    registers[0]=0x02;
    save_verify(INT64_C(1835395500),0x12); /* midnight 12 AM, leap day */
    assert(registers[7]==0x29&&registers[8]==2&&registers[9]==0x02);
    save_verify(INT64_C(1835438700),0x32); /* noon 12 PM */
    registers[0]=0x20;
    system_time=0;
    assert(!don_clock_rtc_restore());
    system_time=INT64_C(1835438700);
    unsigned prior_writes=writes;
    assert(!don_clock_rtc_save()&&writes==prior_writes);
    registers[0]=0;
    save_verify(INT64_C(4102444799),0x23);
    registers[7]=0x3a;system_time=0;
    assert(!don_clock_rtc_restore()); /* invalid BCD */
    save_verify(INT64_C(1835438700),0x12);
    registers[10]=0x27;system_time=0;
    assert(!don_clock_rtc_restore()); /* Feb 29 in a non-leap year */
    save_verify(INT64_C(1835438700),0x12);
    registers[8]=7;system_time=0;
    assert(!don_clock_rtc_restore()); /* invalid weekday */
    save_verify(INT64_C(1835438700),0x12);
    fail_save=true;
    assert(!don_clock_rtc_save()&&registers[3]==0);
    system_time=0;
    assert(!don_clock_rtc_restore());
    puts("Clock RTC: UTC round trip, 12h/24h, leap day, marker, oscillator and I2C failures validated");
}
