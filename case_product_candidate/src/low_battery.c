#include <stddef.h>
#include <string.h>

#include "low_battery.h"

bool case_low_battery_charger_blocks(bool charger_active,
	bool start_requested, bool waiting_vbus)
{
	return charger_active || (start_requested && !waiting_vbus);
}

void case_low_battery_reset(struct case_low_battery *state)
{
	if (state) memset(state, 0, sizeof(*state));
}

enum case_low_battery_action case_low_battery_sample(
	struct case_low_battery *state, bool valid, bool vbus_present,
	bool boost_on, bool charger_active, uint32_t vbat_mv,
	uint32_t vsys_mv)
{
	if (!state) return CASE_LOW_BATTERY_NONE;
	if (!valid || vbus_present || charger_active || vbat_mv < 2500U ||
	    vbat_mv > 4250U || vsys_mv < 2500U || vsys_mv > 5250U) {
		case_low_battery_reset(state);
		return CASE_LOW_BATTERY_NONE;
	}
	if (boost_on) {
		state->idle_low_samples = 0;
		if (vbat_mv < CASE_LOW_BATTERY_BOOST_STOP_MV ||
		    vsys_mv < CASE_LOW_BATTERY_BOOST_STOP_MV) {
			if (++state->boost_low_samples >=
			    CASE_LOW_BATTERY_BOOST_SAMPLES)
				return CASE_LOW_BATTERY_STOP_BOOST;
		} else {
			state->boost_low_samples = 0;
		}
		return CASE_LOW_BATTERY_NONE;
	}
	state->boost_low_samples = 0;
	if (vbat_mv < CASE_LOW_BATTERY_SHIP_MV &&
	    vsys_mv < CASE_LOW_BATTERY_SHIP_MV) {
		if (state->idle_low_samples < CASE_LOW_BATTERY_SHIP_SAMPLES)
			++state->idle_low_samples;
		if (state->idle_low_samples >= CASE_LOW_BATTERY_SHIP_SAMPLES)
			return CASE_LOW_BATTERY_ENTER_SHIP;
	} else {
		state->idle_low_samples = 0;
	}
	return CASE_LOW_BATTERY_NONE;
}
