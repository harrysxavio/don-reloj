#include "don_power_key.h"
#include <assert.h>
#include <stdio.h>
typedef struct { uint8_t en,status; bool write_fail,read_fail; unsigned n; } Chip;
static bool read_reg(void *arg,uint8_t reg,uint8_t *v)
{
    Chip *c=arg;if(c->read_fail)return false;
    assert(reg==0x41||reg==0x49);
    *v=reg==0x41?c->en:c->status;return true;
}
static bool write_reg(void *arg,uint8_t reg,uint8_t v)
{
    Chip *c=arg;if(c->write_fail)return false;
    if(reg==0x41)c->en=v;
    else {assert(reg==0x49&&v==0x08);c->status&=(uint8_t)~v;}
    c->n++;return true;
}
int main(void)
{
    Chip chip={.en=0xC4,.status=0x4D};
    assert(don_power_arm(&chip,read_reg,write_reg));
    assert(chip.en==0xCC&&chip.status==0x45&&chip.n==2);
    assert(!don_power_short_press(&chip,read_reg,write_reg)&&chip.n==2); /* long, edges and USB ignored */
    chip.status|=0x08;
    chip.write_fail=true;
    assert(!don_power_short_press(&chip,read_reg,write_reg)&&chip.status==0x4D);
    chip.write_fail=false;
    chip.read_fail=true;
    assert(!don_power_short_press(&chip,read_reg,write_reg));
    chip.read_fail=false;
    assert(don_power_short_press(&chip,read_reg,write_reg)&&chip.status==0x45);
    assert(!don_power_short_press(&chip,read_reg,write_reg));
    chip.status|=0x08;
    assert(don_power_short_press(&chip,read_reg,write_reg));
    puts("AXP2101: short press only, startup, selective clear, no duplicate on failed I2C");
}
