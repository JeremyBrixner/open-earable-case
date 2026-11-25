#ifndef CASE_USB_LED_POLICY_H
#define CASE_USB_LED_POLICY_H
#include <stdbool.h>
#include <stdint.h>

struct case_usb_led_event { bool present; bool active; int64_t started; };
static inline void case_usb_led_observe(struct case_usb_led_event *e,
                                       bool present, int64_t now)
{
    if (present && !e->present) { e->active = true; e->started = now; }
    if (!present) e->active = false;
    e->present = present;
}
/* Initial/final dark gaps make both pulses visible even over solid green.
 * 0..150 off, 150..300 green, 300..450 off, 450..600 green, 600..750 off. */
static inline bool case_usb_led_overlay(struct case_usb_led_event *e,
                                       bool fault, int64_t now, bool *green)
{
    if (fault || now < e->started || now - e->started >= 750) e->active = false;
    if (!e->active) return false;
    int64_t t = now - e->started;
    *green = (t >= 150 && t < 300) || (t >= 450 && t < 600);
    return true;
}
#endif
