#include <assert.h>
#include <stdio.h>
#include "battery_led_policy.h"

int main(void)
{
	const unsigned values[] = {0, 199, 200, 201, 210, 799, 800, 801, 1000, 1001, 65535};
	const enum case_battery_led_level expected[] = {
		CASE_BATTERY_LED_LOW, CASE_BATTERY_LED_LOW, CASE_BATTERY_LED_LOW,
		CASE_BATTERY_LED_MID, CASE_BATTERY_LED_MID, CASE_BATTERY_LED_MID,
		CASE_BATTERY_LED_MID, CASE_BATTERY_LED_HIGH, CASE_BATTERY_LED_HIGH,
		CASE_BATTERY_LED_UNKNOWN, CASE_BATTERY_LED_UNKNOWN,
	};
	for (unsigned i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
		assert(case_battery_led_level(values[i]) == expected[i]);
	struct case_battery_led_event e = {0};
	bool lit = false;
	enum case_battery_led_level level = CASE_BATTERY_LED_UNKNOWN;
	case_battery_led_observe(&e, 1, true, 500, 0);
	assert(!case_battery_led_overlay(&e, false, false, 0, &lit, &level));
	case_battery_led_observe(&e, 0, true, 500, 100);
	case_battery_led_observe(&e, 1, true, 200, 200);
	for (int t = 0; t < CASE_BATTERY_LED_PULSE_MS; ++t) {
		/* Continuous open lid/new SoC must not retrigger or recolor. */
		case_battery_led_observe(&e, 1, true, 900, 200 + t);
		assert(case_battery_led_overlay(&e, false, false, 200 + t, &lit, &level));
		assert(level == CASE_BATTERY_LED_LOW);
		assert(lit == (t >= 150 && t < 650));
	}
	assert(!case_battery_led_overlay(&e, false, false, 1000, &lit, &level));
	case_battery_led_observe(&e, 1, true, 900, 1100);
	assert(!e.pending && !e.active);
	/* Invalid/unknown values never manufacture a green indication. */
	case_battery_led_observe(&e, 0, false, 0, 1200);
	case_battery_led_observe(&e, 1, true, 1001, 1300);
	assert(!case_battery_led_overlay(&e, false, false, 1300, &lit, &level));
	case_battery_led_observe(&e, 1, false, 900, 1400);
	assert(!e.ready);
	case_battery_led_observe(&e, 1, true, 800, 1500);
	assert(case_battery_led_overlay(&e, false, false, 1500, &lit, &level));
	assert(level == CASE_BATTERY_LED_MID);
	case_battery_led_observe(&e, 0, true, 900, 1600);
	assert(!e.active && !e.pending);
	case_battery_led_observe(&e, 1, false, 900, 1700);
	assert(!case_battery_led_overlay(&e, false, false, 6700, &lit, &level));
	case_battery_led_observe(&e, 1, true, 900, 6701);
	assert(!e.active && !e.pending);
	/* USB is shown first; the battery color follows without being lost. */
	case_battery_led_observe(&e, 0, true, 801, 7000);
	case_battery_led_observe(&e, 1, true, 801, 7100);
	assert(!case_battery_led_overlay(&e, false, true, 7100, &lit, &level));
	assert(e.pending);
	assert(case_battery_led_overlay(&e, false, false, 7850, &lit, &level));
	assert(level == CASE_BATTERY_LED_HIGH && !lit);
	assert(case_battery_led_overlay(&e, false, false, 8000, &lit, &level) && lit);
	assert(!case_battery_led_overlay(&e, true, false, 8001, &lit, &level));
	assert(!e.pending && !e.active);
	case_battery_led_observe(&e, 1, true, 900, 8002);
	assert(!e.pending && !e.active);
	/* Sensor failures and USB events cancel, rather than replaying later. */
	case_battery_led_observe(&e, 0, true, 900, 9000);
	case_battery_led_observe(&e, -1, true, 900, 9100);
	case_battery_led_observe(&e, 1, true, 900, 9200);
	assert(!e.pending && !e.active);
	case_battery_led_observe(&e, 0, true, 900, 9300);
	case_battery_led_observe(&e, 1, true, 900, 9400);
	assert(case_battery_led_overlay(&e, false, false, 9400, &lit, &level));
	assert(!case_battery_led_overlay(&e, false, true, 9600, &lit, &level));
	assert(!case_battery_led_overlay(&e, false, false, 10350, &lit, &level));
	puts("PASS: battery LED thresholds, single lid edge, pulse, missing gauge, USB and fault priority");
}
