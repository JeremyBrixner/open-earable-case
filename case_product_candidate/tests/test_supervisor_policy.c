#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "supervisor_policy.h"
#include "command_reply.h"
#include "auto_charge_policy.h"

int main(void)
{
    /* USB is a source, not a repeated request to stop an existing rail. */
    enum case_boost_source source = CASE_BOOST_BATTERY;
    assert(case_boost_needs_usb_handoff(true,true,source,true,true));
    source = CASE_BOOST_USB;
    for (int i=0;i<100;i++)
        assert(!case_boost_needs_usb_handoff(true,true,source,true,true));
    assert(!case_boost_needs_usb_handoff(false,true,CASE_BOOST_BATTERY,true,true));
    assert(!case_boost_needs_usb_handoff(true,false,CASE_BOOST_BATTERY,true,true));
    assert(!case_boost_needs_usb_handoff(true,true,CASE_BOOST_BATTERY,false,true));
    assert(!case_boost_needs_usb_handoff(true,true,CASE_BOOST_BATTERY,true,false));
    /* Bad ADC/VBAT are deliberately not inputs to the Ship decision. */
    assert(case_recovery_ship_due(false,0,0));
    assert(!case_recovery_ship_due(true,60000,0));
    assert(!case_recovery_ship_due(false,59999,60000));
    assert(case_recovery_ship_due(false,60000,60000));
    /* Mode changes can request advertising without ending the active link. */
    assert(!case_radio_can_advertise(false,false,true));
    assert(case_radio_can_advertise(false,false,false));
    assert(!case_radio_can_advertise(false,true,false));
    assert(!case_radio_can_advertise(true,false,false));
    unsigned int failures = 0;
    assert(!case_radio_failed(&failures,false));
    assert(!case_radio_failed(&failures,false));
    assert(case_radio_failed(&failures,false));
    assert(case_radio_failed(&failures,false));
    assert(!case_radio_failed(&failures,true) && failures == 0);
    char reply[96] = "BOOT";
    case_reply_write(reply,sizeof(reply),"QUEUED:STATUS",true,true);
    case_reply_write(reply,sizeof(reply),"AUTO EVENT",true,false);
    assert(!strcmp(reply,"QUEUED:STATUS"));
    case_reply_write(reply,sizeof(reply),"OK:READ CASE STATUS",true,true);
    for (int i=0;i<100;i++) case_reply_write(reply,sizeof(reply),"AUTO EVENT",true,false);
    assert(!strcmp(reply,"OK:READ CASE STATUS"));
    case_reply_write(reply,sizeof(reply),"QUEUED:DEBUG ON",true,true);
    assert(!strcmp(reply,"QUEUED:DEBUG ON"));
    assert(case_auto_charge_environment_ok(17000,25000,5120));
    assert(case_auto_charge_environment_ok(22999,25000,5120));
    assert(!case_auto_charge_environment_ok(16999,25000,5120));
    assert(!case_auto_charge_environment_ok(30001,25000,5120));
    assert(!case_auto_charge_environment_ok(25000,60001,5120));
    assert(!case_auto_charge_environment_ok(25000,25000,4699));
    /* Transient veto leaves attempt available; a real session consumes it. */
    bool attempted = false;
    if (case_auto_charge_environment_ok(16999,25000,5120)) attempted=true;
    assert(!attempted);
    if (case_auto_charge_environment_ok(17000,25000,5120)) attempted=true;
    assert(attempted);
    puts("PASS: USB source handoff, stable USB, recovery retries, radio failure bound, reply latch, preflight");
}
