#ifndef CASE_SUPERVISOR_POLICY_H
#define CASE_SUPERVISOR_POLICY_H
#include <stdbool.h>
#include <stdint.h>

enum case_boost_source { CASE_BOOST_NONE, CASE_BOOST_BATTERY, CASE_BOOST_USB };
static inline bool case_boost_needs_usb_handoff(bool owned, bool on,
	enum case_boost_source source, bool valid, bool usb)
{
	return owned && on && source == CASE_BOOST_BATTERY && valid && usb;
}

static inline bool case_recovery_ship_due(bool usb, int64_t now, int64_t next)
{
	/* Recovery is fail-closed regardless of VBAT/ADC availability. The PMIC
	 * Ship helper independently checks USB and verifies output shutdown. */
	return !usb && now >= next;
}

static inline bool case_radio_can_advertise(bool sleeping, bool closed, bool connected)
{
	return !sleeping && !closed && !connected;
}

static inline bool case_radio_failed(unsigned int *failures, bool success)
{
	if (success) { *failures = 0; return false; }
	if (*failures < 3) ++*failures;
	return *failures >= 3;
}
#endif
