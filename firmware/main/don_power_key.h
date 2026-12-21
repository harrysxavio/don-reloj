#pragma once
#include <stdbool.h>
#include <stdint.h>

/* X-Powers AXP2101 register reference, REG 41 and REG 49, bit 3.
 * The status latch is write-one-to-clear. Don't touch other IRQ flags. */
enum { DON_PWR_ENABLE=0x41, DON_PWR_STATUS=0x49, DON_PWR_SHORT=0x08 };
typedef bool (*don_pmu_read)(void *,uint8_t,uint8_t *);
typedef bool (*don_pmu_write)(void *,uint8_t,uint8_t);

static inline bool don_power_arm(void *ctx,don_pmu_read read,don_pmu_write write)
{
    uint8_t mask;
    if(!read(ctx,DON_PWR_ENABLE,&mask))return false;
    if(!(mask&DON_PWR_SHORT)&&!write(ctx,DON_PWR_ENABLE,mask|DON_PWR_SHORT))return false;
    return write(ctx,DON_PWR_STATUS,DON_PWR_SHORT); /* discard the boot press */
}

static inline bool don_power_short_press(void *ctx,don_pmu_read read,don_pmu_write write)
{
    uint8_t events;
    return read(ctx,DON_PWR_STATUS,&events)&&(events&DON_PWR_SHORT)&&
           write(ctx,DON_PWR_STATUS,DON_PWR_SHORT);
}
