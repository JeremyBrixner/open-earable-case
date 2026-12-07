#ifndef CASE_STATUS_LED_H
#define CASE_STATUS_LED_H

#include <stdbool.h>
#include <stdint.h>

struct device;

enum case_status_led {
	CASE_LED_OFF,
	CASE_LED_FAULT,
	CASE_LED_CASE_CHARGING,
	CASE_LED_CASE_FULL,
	CASE_LED_BATTERY_LOAD, /* Historical name: battery Boost supply ON, not proof of load. */
};

/* Display only. A failed LED write must never change a power decision. */
int case_status_led_init(const struct device *i2c);
/* Observe physical VBUS, independent of charger state. Boot with USB counts. */
void case_status_led_usb(bool present, int64_t uptime_ms);
/* Debounced Hall only: 0 closed, 1 open, -1 invalid. SoC in tenths of a
 * percent is an indication, never a new charge/Boost/safety input. */
void case_status_led_lid(int hall_level, bool soc_valid,
			 uint16_t soc_deci_percent, int64_t uptime_ms);
int case_status_led_update(const struct device *i2c,
			   enum case_status_led state, int64_t uptime_ms);

#endif
