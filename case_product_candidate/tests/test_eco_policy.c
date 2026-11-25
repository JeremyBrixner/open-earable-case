#include <assert.h>
#include <stdio.h>
#include "eco_policy.h"
#include "low_battery.h"
#include "low_battery.c"

int main(void)
{
	assert(case_eco_idle_allowed(true,true,false,false,false,false,false,false,true,false,true,true));
	/* Every safety/activity veto must independently retain fast supervision. */
	assert(!case_eco_idle_allowed(false,true,false,false,false,false,false,false,true,false,true,true));
	assert(!case_eco_idle_allowed(true,false,false,false,false,false,false,false,true,false,true,true));
	assert(!case_eco_idle_allowed(true,true,true,false,false,false,false,false,true,false,true,true));
	assert(!case_eco_idle_allowed(true,true,false,true,false,false,false,false,true,false,true,true));
	assert(!case_eco_idle_allowed(true,true,false,false,true,false,false,false,true,false,true,true));
	assert(!case_eco_idle_allowed(true,true,false,false,false,true,false,false,true,false,true,true));
	assert(!case_eco_idle_allowed(true,true,false,false,false,false,true,false,true,false,true,true));
	assert(!case_eco_idle_allowed(true,true,false,false,false,false,false,true,true,false,true,true));
	assert(!case_eco_idle_allowed(true,true,false,false,false,false,false,false,false,false,true,true));
	assert(!case_eco_idle_allowed(true,true,false,false,false,false,false,false,true,true,true,true));
	assert(!case_eco_idle_allowed(true,true,false,false,false,false,false,false,true,false,false,true));
	assert(!case_eco_idle_allowed(true,true,false,false,false,false,false,false,true,false,true,false));
	assert(case_eco_wait_ms(true,3800,3800,1000,0) == 5000);
	assert(case_eco_wait_ms(false,3800,3800,1000,0) == 1000);
	assert(case_eco_wait_ms(true,3550,3800,1000,0) == 1000);
	assert(case_eco_wait_ms(true,3800,3550,1000,0) == 1000);
	assert(case_eco_wait_ms(true,3800,3800,1000,3500) == 2500);
	assert(case_eco_wait_ms(true,3800,3800,1000,1000) == 0);
	assert(case_eco_wait_ms(true,3800,3800,1000,999) == 0);
	assert(case_eco_wait_ms(true,3800,3800,86399000,86400000) == 1000);
	assert(!case_eco_low_sample_due(1999,2000,true,false,false));
	assert(case_eco_low_sample_due(2000,2000,true,false,false));
	assert(case_eco_low_sample_due(1000,2000,false,false,false));
	assert(case_eco_low_sample_due(1000,2000,true,true,false));
	assert(case_eco_low_sample_due(1000,2000,true,false,true));
	struct case_low_battery low = {0};
	for (int i = 0; i < 59; i++) {
		assert(case_eco_wait_ms(true,3440,3440,1000,0) == 1000);
		assert(case_low_battery_sample(&low,true,false,false,false,3440,3440) == CASE_LOW_BATTERY_NONE);
	}
	assert(case_low_battery_sample(&low,true,false,false,false,3440,3440) == CASE_LOW_BATTERY_ENTER_SHIP);
	assert(case_low_battery_sample(&low,true,true,false,false,3440,3440) == CASE_LOW_BATTERY_NONE);
	assert(low.idle_low_samples == 0);
	puts("PASS: ECO activity/fault vetoes, low-voltage cadence, 24h deadlines, unchanged Ship count");
}
