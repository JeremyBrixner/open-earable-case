#include <assert.h>
#include <stdio.h>

#include "../src/discharge_policy.h"

int main(void)
{
	/* Battery PRODUCT boost while auto charging waits for unplugged USB. */
	assert(case_discharge_sample_allowed(false, true, true, false,
					     true, true, false));
	/* No stale measurement may qualify an armed battery boost. */
	assert(!case_discharge_sample_allowed(false, true, true, false,
					      true, false, false));
	assert(!case_discharge_sample_allowed(false, true, true, false,
					      true, true, true));
	assert(!case_discharge_sample_allowed(false, true, false, false,
					      true, true, false));
	assert(!case_discharge_sample_allowed(true, true, true, false,
					      true, true, false));
	assert(!case_discharge_sample_allowed(false, true, true, true,
					      true, true, false));
	/* The existing unarmed battery-only diagnostic remains available. */
	assert(case_discharge_sample_allowed(false, false, false, false,
					     false, true, false));
	puts("PASS: discharge sampling policy for armed charger and battery boost");
	return 0;
}
