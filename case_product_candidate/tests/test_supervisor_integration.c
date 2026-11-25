#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/device.h>
#include "charge_manager.h"
#include "power_telemetry.h"
#include "power_safe.h"
#include "supervisor_policy.h"

/* Link the real charge manager, output driver and telemetry together.
 * Only I2C/elapsed waits are simulated; no hardware access. */
static uint8_t regs[65536];
static unsigned int boost_writes;
void k_sleep(int ms) { assert(ms >= 0); }
int i2c_write_read(const struct device *d,uint16_t addr,const void *w,size_t nw,void *r,size_t nr)
{
    (void)d; assert(addr==0x6b && nw==2);
    const uint8_t *p=w; unsigned int reg=((unsigned int)p[0]<<8)|p[1];
    assert(reg+nr<=sizeof(regs)); memcpy(r,&regs[reg],nr); return 0;
}
int i2c_write(const struct device *d,const uint8_t *p,uint32_t n,uint16_t addr)
{
    (void)d; assert(addr==0x6b && n==3);
    unsigned int reg=((unsigned int)p[0]<<8)|p[1];
    if(reg==3) regs[2]&=~p[2];
    else if(reg==0x500) regs[2]|=1;
    else if(reg==0x501) regs[2]|=2;
    else if(reg==0x502) regs[2]|=4;
    else if(reg==0x503) regs[2]|=8;
    else if(reg==0x507) regs[2]|=128;
    else if(reg==0x305) regs[0x304]=0;
    else if(reg==0x300) { regs[0x336]=0;regs[0x337]=0; }
    else regs[reg]=p[2];
    if(reg==0x602) {
        ++boost_writes;
        if(p[2]==8) regs[0x61e]|=4;
        if(p[2]==9) regs[0x61e]&=~4;
    }
    return 0;
}
static void adc(unsigned int msb,unsigned int lsb,unsigned int shift,unsigned int code)
{
    regs[msb]=code>>2;
    regs[lsb]=(regs[lsb]&~(3U<<shift))|((code&3)<<shift);
}
int main(void)
{
    const struct device dev={0};
    struct case_charge_manager c;
    struct case_power_telemetry p;
    regs[0x602]=9; regs[0x207]=0x21;
    adc(0x512,0x515,2,512); adc(0x513,0x515,4,465);
    adc(0x511,0x515,0,780); adc(0x514,0x515,6,820);
    adc(0x519,0x51a,6,699);
    assert(case_charge_init(&dev,&c)==0);
    assert(case_power_output_telemetry_sample(&dev,&p,false)==0);
    assert(case_charge_command(&dev,&c,CASE_CHARGE_COMMAND_START)==0);
    for(int i=0;i<3;i++) assert(case_charge_step(&dev,&c,&p,i*1000)==0);
    assert(case_charge_is_active(&c));
    assert(case_charge_prepare_boost(&dev,&c)==0 && c.current_ma<=100);
    assert(case_power_set_boost(&dev,true)==0);
    assert(case_charge_step(&dev,&c,NULL,4000)==0);
    regs[0x334]=2; /* real PMIC complete event */
    assert(case_charge_step(&dev,&c,NULL,5000)==0);
    assert(c.state==CASE_CHARGE_FULL && regs[0x304]==0 && regs[0x602]==8);
    unsigned int before=boost_writes;
    for(int i=0;i<100;i++) {
        assert(case_power_output_telemetry_sample(&dev,&p,true)==0);
        assert(p.vbus_present && p.vbus_mv>=4700);
        assert(!case_boost_needs_usb_handoff(true,true,CASE_BOOST_USB,true,true));
    }
    assert(boost_writes==before); /* no off/on loop at FULL on USB */
    regs[0x207]=0; adc(0x519,0x51a,6,0); adc(0x514,0x515,6,610);
    assert(case_power_output_telemetry_sample(&dev,&p,true)==0);
    assert(!p.vbus_present && p.vbat_mv>=3450);
    assert(!case_boost_needs_usb_handoff(true,true,CASE_BOOST_BATTERY,true,false));
    regs[0x207]=0x21; adc(0x519,0x51a,6,699); adc(0x514,0x515,6,820);
    assert(case_power_output_telemetry_sample(&dev,&p,true)==0);
    assert(case_boost_needs_usb_handoff(true,true,CASE_BOOST_BATTERY,true,p.vbus_present));
    assert(case_power_set_boost(&dev,false)==0);
    assert(case_power_verify_safe(&dev)==0);
    /* Safe recovery request is independent of the battery ADC's value. */
    regs[0x207]=0; regs[0xb05]=1; adc(0x511,0x515,0,0);
    assert(case_power_enter_ship(&dev)==0 && regs[0xb02]==1);
    puts("PASS: linked charge->100mA budget->Boost->FULL, stable USB, unplug/replug and ADC-independent Ship");
}
