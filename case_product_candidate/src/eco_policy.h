#ifndef CASE_ECO_POLICY_H
#define CASE_ECO_POLICY_H
#include <stdbool.h>
#include <stdint.h>

/* Idle is never a replacement for charge/boost/low-battery supervision.
 * Below 3.55 V keep the original one-second safety cadence, including the
 * 60 independent low-voltage samples required for Ship. */
static inline bool case_eco_idle_allowed(bool eco, bool closed, bool debug,
	bool sensors, bool usb, bool boost, bool charging, bool pending,
	bool valid, bool fault, bool wake_ready, bool sensor_sleep_ok)
{
	return eco && closed && !debug && !sensors && !usb && !boost &&
		!charging && !pending && valid && !fault && wake_ready && sensor_sleep_ok;
}

static inline uint32_t case_eco_wait_ms(bool idle, uint32_t vbat, uint32_t vsys,
	int64_t now, int64_t deadline)
{
	uint32_t delay = idle && vbat > 3550 && vsys > 3550 ? 5000U : 1000U;
	if (idle && deadline > 0) {
		if (deadline <= now) return 0;
		if (deadline - now < delay) delay = (uint32_t)(deadline - now);
	}
	return delay;
}

static inline bool case_eco_low_sample_due(int64_t now, int64_t next,
	bool valid, bool usb, bool charger_blocks)
{
	return !valid || usb || charger_blocks || now >= next;
}
#endif
