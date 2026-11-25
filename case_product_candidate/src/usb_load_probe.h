#ifndef CASE_USB_LOAD_PROBE_H
#define CASE_USB_LOAD_PROBE_H
#include <stdbool.h>
#include <stdint.h>
#include "power_telemetry.h"
struct device;
struct case_charge_manager;

#define CASE_USB_PROBE_FIRST_MS 60000LL
#define CASE_USB_PROBE_INTERVAL_MS 300000LL
#define CASE_USB_PROBE_WINDOW_MS 15000LL
#define CASE_USB_PROBE_MIN_SAMPLES 10U
#define CASE_USB_PROBE_CONFIRM_MS 45000LL
#define CASE_USB_PROBE_CONFIRM_MIN_SAMPLES 30U
#define CASE_USB_PROBE_MAX_MS 70000LL
#define CASE_USB_PROBE_RESTORE_MS 5000LL
#define CASE_USB_PROBE_SETTLE_MS 2000LL
enum case_usb_probe_state { CASE_PROBE_IDLE, CASE_PROBE_SETTLE,
	CASE_PROBE_WINDOW, CASE_PROBE_RESTORE };
struct case_usb_probe {
	enum case_usb_probe_state state;
	bool rail_seen, blocked, enabled, stop_boost, fatal, current_valid, power_valid;
	bool lost_usb, boost_off;
	int error;
	int64_t due_ms, began_ms, window_ms, last_sample_ms, restore_ms;
	uint16_t valid, load, mean, peak, current_ma;
	uint32_t sum;
	uint8_t low_windows, invalid_streak;
	/* Preserve the original failure before RESTORE overwrites live readings.
	 * phase: P=preflight, S=settle, M=measurement, R=restore. */
	char phase, fault_phase;
	bool fault_saved;
	uint8_t vbus_status, fault_vbus, last_value, fault_value;
	uint16_t last_reg, fault_reg;
	uint32_t fault_vbat_mv, fault_vsys_mv;
	struct case_power_telemetry power;
	char event[96];
};
void case_usb_probe_init(struct case_usb_probe *p);
bool case_usb_probe_active(const struct case_usb_probe *p);
/* Scheduler only; physical cable absence resets a session's invalid-data latch. */
bool case_usb_probe_due(struct case_usb_probe *p, int64_t now,
	bool rail_eligible, bool physical_usb);
/* Caller owns exclusivity before begin and retains it until restore completes. */
int case_usb_probe_begin(const struct device *dev, struct case_usb_probe *p,
	struct case_charge_manager *charge, int64_t now);
void case_usb_probe_step(const struct device *dev, struct case_usb_probe *p,
	struct case_charge_manager *charge, int64_t now, bool boost_on,
	bool physical_usb, bool cancel);
/* Immediate abort performs source restoration BEFORE caller changes outputs. */
int case_usb_probe_abort(const struct device *dev, struct case_usb_probe *p,
	struct case_charge_manager *charge, int64_t now, bool boost_on);
#endif
