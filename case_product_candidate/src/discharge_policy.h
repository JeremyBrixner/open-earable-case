#ifndef CASE_DISCHARGE_POLICY_H
#define CASE_DISCHARGE_POLICY_H

#include <stdbool.h>

/* A START request waiting for absent VBUS is not an active charger. Permit
 * battery-current diagnostics only with fresh proof of battery-only power.
 * The PMIC readout also verifies charger OFF and a valid discharge status. */
static inline bool case_discharge_sample_allowed(bool charge_active,
	bool start_requested, bool waiting_vbus, bool combined_requested,
	bool boost_on, bool power_valid, bool vbus_present)
{
	if (charge_active || combined_requested) return false;
	if (start_requested &&
	    !(waiting_vbus && power_valid && !vbus_present)) return false;
	return boost_on || (power_valid && !vbus_present);
}

#endif
