#include <assert.h>
#include <stdio.h>

#include "../src/auto_charge_policy.h"

int main(void)
{
	bool attempted = false;
	/* VBUS removal re-arms one automatic attempt. A still-armed charger
	 * resumes on reconnect and must claim that attempt before completion. */
	assert(!case_auto_charge_session_owns_vbus(true, false, true, false));
	assert(case_auto_charge_session_owns_vbus(true, true, true, false));
	if (case_auto_charge_session_owns_vbus(true, true, true, false))
		attempted = true;
	assert(attempted);
	assert(!case_auto_charge_session_owns_vbus(false, true, true, false));
	assert(case_auto_charge_session_owns_vbus(true, true, false, true));
	puts("PASS: resumed charge claims VBUS attempt");
	return 0;
}
