#include <assert.h>
#include <stdio.h>

#include "../src/low_battery.c"

int main(void)
{
	struct case_low_battery state;
	assert(!case_low_battery_charger_blocks(false, true, true));
	assert(case_low_battery_charger_blocks(true, true, true));
	assert(case_low_battery_charger_blocks(false, true, false));
	assert(!case_low_battery_charger_blocks(false, false, false));
	case_low_battery_reset(&state);
	/* An auto-charge request paused for unplugged USB must not mask the
	 * running boost cutoff or the subsequent off-load Ship timer. */
	for (unsigned int n = 0; n < CASE_LOW_BATTERY_BOOST_SAMPLES - 1; ++n)
		assert(case_low_battery_sample(&state, true, false, true,
			case_low_battery_charger_blocks(false, true, true),
			3350, 3350) == CASE_LOW_BATTERY_NONE);
	assert(case_low_battery_sample(&state, true, false, true,
		case_low_battery_charger_blocks(false, true, true),
		3350, 3350) == CASE_LOW_BATTERY_STOP_BOOST);
	case_low_battery_reset(&state);
	for (unsigned int n = 0; n < CASE_LOW_BATTERY_SHIP_SAMPLES - 1; ++n)
		assert(case_low_battery_sample(&state, true, false, false,
			case_low_battery_charger_blocks(false, true, true),
			3400, 3400) == CASE_LOW_BATTERY_NONE);
	assert(case_low_battery_sample(&state, true, false, false,
		case_low_battery_charger_blocks(false, true, true),
		3400, 3400) == CASE_LOW_BATTERY_ENTER_SHIP);
	case_low_battery_reset(&state);
	for (unsigned int n = 0; n < CASE_LOW_BATTERY_BOOST_SAMPLES - 1; ++n)
		assert(case_low_battery_sample(&state, true, false, true, false,
			3350, 3350) == CASE_LOW_BATTERY_NONE);
	assert(case_low_battery_sample(&state, true, false, true, false,
		3350, 3350) == CASE_LOW_BATTERY_STOP_BOOST);
	case_low_battery_reset(&state);
	for (unsigned int n = 0; n < CASE_LOW_BATTERY_SHIP_SAMPLES - 1; ++n)
		assert(case_low_battery_sample(&state, true, false, false, false,
			3400, 3400) == CASE_LOW_BATTERY_NONE);
	assert(case_low_battery_sample(&state, true, false, false, false,
		3400, 3400) == CASE_LOW_BATTERY_ENTER_SHIP);
	/* A refused Ship request must remain eligible for bounded retries.
	 * The counter must not wrap after several minutes. */
	for (unsigned int n = 0; n < 300; ++n)
		assert(case_low_battery_sample(&state, true, false, false, false,
			3400, 3400) == CASE_LOW_BATTERY_ENTER_SHIP);
	assert(state.idle_low_samples == CASE_LOW_BATTERY_SHIP_SAMPLES);
	case_low_battery_reset(&state);
	for (unsigned int n = 0; n < CASE_LOW_BATTERY_SHIP_SAMPLES; ++n)
		assert(case_low_battery_sample(&state, true, true, false, false,
			3400, 3400) == CASE_LOW_BATTERY_NONE);
	assert(state.idle_low_samples == 0);
	assert(case_low_battery_sample(&state, false, false, false, false,
		0, 0) == CASE_LOW_BATTERY_NONE);
	assert(case_low_battery_sample(&state, true, false, false, true,
		3400, 3400) == CASE_LOW_BATTERY_NONE);
	puts("PASS: low battery boost stop, ship delay, VBUS and charger veto");
	return 0;
}
