#include <errno.h>
#include <stdint.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>

#include "status_led.h"
#include "usb_led_policy.h"
#include "battery_led_policy.h"

#define NPM1300_ADDR 0x6b
#define LED_BASE 0x0a00
#define LED_HOST_MODE 2

/* Schematic U3: LED0->RGB_R, LED1->RGB_G, LED2->RGB_B. */
#define RED 0x01
#define GREEN 0x02
#define BLUE 0x04

static uint8_t applied_mask;
static bool initialized;
static const struct device *led_device;
static enum case_status_led current_state;
static int64_t state_started_ms;
static struct case_usb_led_event usb_event;
static struct case_battery_led_event battery_event;
K_MUTEX_DEFINE(led_lock);
static void status_led_tick(struct k_work *work);
K_WORK_DELAYABLE_DEFINE(status_led_work, status_led_tick);

static int led_write(const struct device *i2c, uint16_t reg, uint8_t value)
{
	const uint8_t data[] = {reg >> 8, reg & 0xff, value};
	return i2c_write(i2c, data, sizeof(data), NPM1300_ADDR);
}

int case_status_led_init(const struct device *i2c)
{
	if (!i2c) return -EINVAL;
	k_mutex_lock(&led_lock, K_FOREVER);
	initialized = false;
	/* The local SDK's nPM13xx LED driver uses host mode 2 and the
	 * per-channel SET/CLEAR registers at 0x0a03/04, 05/06, 07/08. */
	for (unsigned int channel = 0; channel < 3; ++channel) {
		int rc = led_write(i2c, LED_BASE + channel, LED_HOST_MODE);
		if (rc) { k_mutex_unlock(&led_lock); return rc; }
		rc = led_write(i2c, LED_BASE + 4 + 2 * channel, 1);
		if (rc) { k_mutex_unlock(&led_lock); return rc; }
	}
	applied_mask = 0;
	initialized = true;
	led_device = i2c;
	k_mutex_unlock(&led_lock);
	return 0;
}

static int update_locked(const struct device *i2c,
			   enum case_status_led state, int64_t uptime_ms)
{
	if (!initialized || !i2c) return -ENODEV;
	uint8_t wanted = 0;
	switch (state) {
	case CASE_LED_FAULT:
		if ((uptime_ms / 1000) % 2 == 0) wanted = RED;
		break;
	case CASE_LED_CASE_CHARGING:
		/* PMIC LED pins have no PWM brightness in host mode: use a
		 * deliberately slow on/off cadence instead of claiming a fade. */
		if ((uptime_ms / 1000) % 4 < 3) wanted = RED | GREEN;
		break;
	case CASE_LED_CASE_FULL:
		wanted = GREEN;
		break;
	case CASE_LED_BATTERY_LOAD:
		/* Start visibly ON when the supply becomes active, independent of
		 * global uptime. No dependency on delayed load-window confirmation. */
		if (((uptime_ms - state_started_ms) / 1000) % 2 == 0) wanted = RED | GREEN;
		break;
	case CASE_LED_OFF:
	default:
		break;
	}
	bool green;
	bool usb_overlay = case_usb_led_overlay(&usb_event,
		state == CASE_LED_FAULT, uptime_ms, &green);
	bool battery_lit;
	enum case_battery_led_level battery_level;
	bool battery_overlay = case_battery_led_overlay(&battery_event,
		state == CASE_LED_FAULT, usb_overlay, uptime_ms,
		&battery_lit, &battery_level);
	if (usb_overlay) wanted = green ? GREEN : 0;
	else if (battery_overlay) {
		wanted = !battery_lit ? 0 :
			battery_level == CASE_BATTERY_LED_LOW ? RED :
			battery_level == CASE_BATTERY_LED_MID ? RED | GREEN : GREEN;
	}
	for (unsigned int channel = 0; channel < 3; ++channel) {
		uint8_t bit = 1U << channel;
		if (!!(applied_mask & bit) == !!(wanted & bit)) continue;
		int rc = led_write(i2c, LED_BASE + 3 + 2 * channel +
				     ((wanted & bit) ? 0 : 1), 1);
		if (rc) return rc;
		if (wanted & bit) applied_mask |= bit;
		else applied_mask &= ~bit;
	}
	return 0;
}

int case_status_led_update(const struct device *i2c,
                          enum case_status_led state, int64_t uptime_ms)
{
    k_mutex_lock(&led_lock, K_FOREVER);
    if (state != current_state || uptime_ms < state_started_ms)
        state_started_ms = uptime_ms;
    current_state = state;
    int rc = update_locked(i2c, state, uptime_ms);
    k_mutex_unlock(&led_lock);
    return rc;
}

void case_status_led_usb(bool present, int64_t uptime_ms)
{
    k_mutex_lock(&led_lock, K_FOREVER);
    case_usb_led_observe(&usb_event, present, uptime_ms);
    bool active = usb_event.active;
    k_mutex_unlock(&led_lock);
    if (active) (void)k_work_reschedule(&status_led_work, K_MSEC(25));
}

void case_status_led_lid(int hall_level, bool soc_valid,
			 uint16_t soc_deci_percent, int64_t uptime_ms)
{
	k_mutex_lock(&led_lock, K_FOREVER);
	case_battery_led_observe(&battery_event, hall_level, soc_valid,
				 soc_deci_percent, uptime_ms);
	bool active = battery_event.pending || battery_event.active;
	k_mutex_unlock(&led_lock);
	if (active) (void)k_work_reschedule(&status_led_work, K_MSEC(25));
}

static void status_led_tick(struct k_work *work)
{
    (void)work;
    k_mutex_lock(&led_lock, K_FOREVER);
    /* Display-only work: no charger/Boost controls, no supervisor delays. */
    int rc = update_locked(led_device, current_state, k_uptime_get());
    if (rc) {
        usb_event.active = false;
        case_battery_led_cancel(&battery_event);
    }
    bool active = usb_event.active || battery_event.pending || battery_event.active;
    k_mutex_unlock(&led_lock);
    if (active) (void)k_work_reschedule(&status_led_work, K_MSEC(25));
}
