#ifndef CASE_BATTERY_LED_POLICY_H
#define CASE_BATTERY_LED_POLICY_H

#include <stdbool.h>
#include <stdint.h>

#define CASE_BATTERY_LED_WAIT_MS 5000
#define CASE_BATTERY_LED_PULSE_MS 800

enum case_battery_led_level {
	CASE_BATTERY_LED_UNKNOWN,
	CASE_BATTERY_LED_LOW,
	CASE_BATTERY_LED_MID,
	CASE_BATTERY_LED_HIGH,
};

/* Display only. The percentage must never participate in a power decision. */
struct case_battery_led_event {
	bool closed_seen;
	bool pending;
	bool ready;
	bool active;
	enum case_battery_led_level level;
	int64_t opened_ms;
	int64_t started_ms;
};

static inline enum case_battery_led_level case_battery_led_level(uint16_t soc)
{
	/* The gauge supplies tenths of a percent, not whole percentages. */
	if (soc > 1000U) return CASE_BATTERY_LED_UNKNOWN;
	if (soc <= 200U) return CASE_BATTERY_LED_LOW;
	if (soc <= 800U) return CASE_BATTERY_LED_MID;
	return CASE_BATTERY_LED_HIGH;
}

static inline void case_battery_led_cancel(struct case_battery_led_event *e)
{
	e->pending = false;
	e->ready = false;
	e->active = false;
}

/* Pass confirmed/debounced Hall states only: 0 closed, 1 open, -1 invalid.
 * Booting open or recovering from an invalid Hall input is not an opening.
 * An initially unavailable gauge has up to five seconds to supply a value. */
static inline void case_battery_led_observe(struct case_battery_led_event *e,
		int hall, bool soc_valid, uint16_t soc, int64_t now)
{
	if (hall != 0 && hall != 1) {
		e->closed_seen = false;
		case_battery_led_cancel(e);
		return;
	}
	if (hall == 0) {
		e->closed_seen = true;
		case_battery_led_cancel(e);
		return;
	}
	if (e->closed_seen) {
		e->closed_seen = false;
		case_battery_led_cancel(e);
		e->pending = true;
		e->opened_ms = now;
	}
	if (!e->pending) return;
	if (now < e->opened_ms || now - e->opened_ms >= CASE_BATTERY_LED_WAIT_MS) {
		case_battery_led_cancel(e);
		return;
	}
	if (!e->ready && soc_valid) {
		e->level = case_battery_led_level(soc);
		e->ready = e->level != CASE_BATTERY_LED_UNKNOWN;
	}
}

/* Faults cancel the indication. A pending pulse waits for the existing USB
 * indication; a USB event interrupting an active pulse cancels that pulse.
 * Dark gaps make a single 500-ms pulse visible over steady green/yellow. */
static inline bool case_battery_led_overlay(struct case_battery_led_event *e,
		bool fault, bool usb_busy, int64_t now, bool *lit,
		enum case_battery_led_level *level)
{
	if (fault || (e->pending && (now < e->opened_ms ||
	    now - e->opened_ms >= CASE_BATTERY_LED_WAIT_MS))) {
		case_battery_led_cancel(e);
		return false;
	}
	if (usb_busy) {
		e->active = false;
		return false;
	}
	if (e->pending && e->ready) {
		e->pending = false;
		e->active = true;
		e->started_ms = now;
	}
	if (!e->active) return false;
	int64_t elapsed = now - e->started_ms;
	if (elapsed < 0 || elapsed >= CASE_BATTERY_LED_PULSE_MS) {
		e->active = false;
		return false;
	}
	*lit = elapsed >= 150 && elapsed < 650;
	*level = e->level;
	return true;
}

#endif
