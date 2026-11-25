#ifndef CASE_AUTO_CHARGE_POLICY_H
#define CASE_AUTO_CHARGE_POLICY_H

#include <stdbool.h>
#include <stdint.h>
#include "charge_limits.h"

/* A transient preflight veto does not consume the USB session. */
static inline bool case_auto_charge_environment_ok(int32_t ntc, int32_t die,
	uint16_t vbus)
{
	return ntc >= CASE_CHARGE_MIN_NTC_MC && ntc <= CASE_CHARGE_START_MAX_NTC_MC &&
		die >= 0 && die <= 60000 && vbus >= 4700 && vbus <= 5250;
}

/* A charger session can survive a normal VBUS unplug. On reconnect, that
 * already-armed session owns this VBUS attempt; do not start it again after
 * the PMIC reports completion. */
static inline bool case_auto_charge_session_owns_vbus(bool power_valid,
	bool vbus_present, bool start_requested, bool charge_active)
{
	return power_valid && vbus_present && (start_requested || charge_active);
}

#endif
