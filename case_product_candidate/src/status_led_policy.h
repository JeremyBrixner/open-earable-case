#ifndef CASE_STATUS_LED_POLICY_H
#define CASE_STATUS_LED_POLICY_H
#include "status_led.h"

/* Reports supply, not earbud SOC/presence. Display never controls power.
 * In battery operation a guarded, fresh Boost observation is sufficient;
 * do not wait for the automatic cutoff's 45/60-second load confirmation. */
static inline enum case_status_led case_status_led_select(bool fault,
	bool charging, bool full, bool power_valid, bool vbus_present, bool boost_on)
{
	if (fault) return CASE_LED_FAULT;
	if (charging) return CASE_LED_CASE_CHARGING;
	if (full && power_valid && vbus_present) return CASE_LED_CASE_FULL;
	if (boost_on && power_valid && !vbus_present) return CASE_LED_BATTERY_LOAD;
	return CASE_LED_OFF;
}
#endif
