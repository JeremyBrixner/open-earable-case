#include <assert.h>
#include <stdio.h>
#include "usb_led_policy.h"
int main(void)
{
    struct case_usb_led_event e = {0};
    bool green = false;
    case_usb_led_observe(&e, false, 0);
    assert(!case_usb_led_overlay(&e, false, 0, &green));
    case_usb_led_observe(&e, true, 1000);
    for (int i = 0; i < 750; ++i) {
        case_usb_led_observe(&e, true, 1000+i); /* no retrigger */
        assert(e.started == 1000);
        assert(case_usb_led_overlay(&e, false, 1000+i, &green));
        assert(green == ((i>=150 && i<300) || (i>=450 && i<600)));
    }
    assert(!case_usb_led_overlay(&e, false, 1750, &green));
    case_usb_led_observe(&e, true, 2000);
    assert(!e.active); /* full/charging status cannot repeat event */
    case_usb_led_observe(&e, false, 2100);
    case_usb_led_observe(&e, true, 2200);
    assert(e.active && e.started == 2200);
    assert(!case_usb_led_overlay(&e, true, 2400, &green)); /* fault wins */
    case_usb_led_observe(&e, false, 2500);
    case_usb_led_observe(&e, true, 2600);
    case_usb_led_observe(&e, false, 2700);
    assert(!e.active);
    puts("PASS: USB LED edge, two pulses, full-green gaps, fault priority, unplug/replug");
}
