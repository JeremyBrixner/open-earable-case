#ifndef CASE_LOW_BATTERY_H
#define CASE_LOW_BATTERY_H

#include <stdbool.h>
#include <stdint.h>

/* Conservative voltage guards, not a state-of-charge estimate. */
#define CASE_LOW_BATTERY_BOOST_STOP_MV 3400U
#define CASE_LOW_BATTERY_SHIP_MV 3450U
#define CASE_LOW_BATTERY_BOOST_SAMPLES 3U
#define CASE_LOW_BATTERY_SHIP_SAMPLES 60U

struct case_low_battery {
	uint8_t boost_low_samples;
	uint8_t idle_low_samples;
};

enum case_low_battery_action {
	CASE_LOW_BATTERY_NONE,
	CASE_LOW_BATTERY_STOP_BOOST,
	CASE_LOW_BATTERY_ENTER_SHIP,
};

/* An armed request waiting for absent VBUS is not an active charger. */
bool case_low_battery_charger_blocks(bool charger_active,
	bool start_requested, bool waiting_vbus);
void case_low_battery_reset(struct case_low_battery *state);
enum case_low_battery_action case_low_battery_sample(
	struct case_low_battery *state, bool valid, bool vbus_present,
	bool boost_on, bool charger_active, uint32_t vbat_mv,
	uint32_t vsys_mv);

#endif
