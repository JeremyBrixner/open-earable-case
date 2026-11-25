#include <assert.h>
#include <stdio.h>
#include "status_led_policy.h"

int main(void)
{
	/* Confirmed supply must be visible immediately, even with zero load
	 * observations or after a lid opening reset the load confirmation. */
	assert(case_status_led_select(false, false, false, true, false, true) == CASE_LED_BATTERY_LOAD);
	assert(case_status_led_select(false, false, true, true, false, true) == CASE_LED_BATTERY_LOAD);
	assert(case_status_led_select(false, false, false, true, false, false) == CASE_LED_OFF);
	assert(case_status_led_select(false, false, false, false, false, true) == CASE_LED_OFF);
	/* Do not falsely indicate a headphone load under USB. */
	assert(case_status_led_select(false, false, false, true, true, true) == CASE_LED_OFF);
	assert(case_status_led_select(false, false, true, true, true, true) == CASE_LED_CASE_FULL);
	assert(case_status_led_select(false, true, false, true, true, true) == CASE_LED_CASE_CHARGING);
	assert(case_status_led_select(true, true, true, true, true, true) == CASE_LED_FAULT);
	assert(case_status_led_select(true, false, false, true, false, true) == CASE_LED_FAULT);
	puts("PASS: immediate battery-supply LED independent of load confirmation; fresh telemetry, USB and fault priorities");
}
