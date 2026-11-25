#ifndef CASE_PRODUCT_POLICY_H
#define CASE_PRODUCT_POLICY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CASE_EVENT_CAPACITY 256U

/* Independent upper limit: a positive load/probe result NEVER extends it. */
#define CASE_PRODUCT_WINDOW_MS (90LL * 60LL * 1000LL)
static inline bool case_product_window_expired(bool window, int64_t now,
	int64_t deadline)
{
	return window && now >= deadline;
}
#define CASE_GAUGE_STATE_MAX 2048U
#define CASE_RETAIN_VERSION 0x05000001U
#define CASE_RETAIN_MAGIC 0x43535235U
enum case_event_kind {
	CASE_EVENT_BOOT = 1, CASE_EVENT_MOTION, CASE_EVENT_LID,
	CASE_EVENT_POWER, CASE_EVENT_FAULT, CASE_EVENT_SENSOR_ERROR, CASE_EVENT_USB_PROBE,
};
struct case_event { uint32_t sequence, uptime_s; int32_t value; uint16_t kind; };
struct case_event_queue {
	struct case_event data[CASE_EVENT_CAPACITY];
	uint32_t next_sequence, lost;
	uint16_t head, count;
};
struct case_retained_state {
	uint32_t magic, version, failures, last_fault, reset_cause;
	uint16_t anchor, vbat_mv, gauge_size;
	uint8_t always, reserved;
	uint8_t gauge[CASE_GAUGE_STATE_MAX] __attribute__((aligned(8)));
	uint32_t checksum;
};
void case_event_add(struct case_event_queue *, uint32_t, uint16_t, int32_t);
bool case_event_peek(const struct case_event_queue *, struct case_event *);
bool case_event_ack(struct case_event_queue *, uint32_t);
uint32_t case_state_checksum(const struct case_retained_state *);
bool case_state_valid(const struct case_retained_state *);
void case_state_commit(struct case_retained_state *);
bool case_state_boot(struct case_retained_state *, bool permit_restore, uint32_t cause);
uint32_t case_boot_failure_count(uint32_t previous, bool valid);
bool case_power_sample_failed(uint8_t *misses, bool supervised_by_charger, bool valid);
static inline bool case_power_voltage_valid(bool valid, uint32_t vbat, uint32_t vsys)
{
	/* Out-of-range ADC values must take the missing-power fault path, not
	 * silently reset both that path and the normal low-voltage counter. */
	return valid && vbat >= 2500 && vbat <= 4250 && vsys >= 2500 && vsys <= 5250;
}
/* Fixed 500 mA input limit is preserved in the PMIC. Reserve input headroom
 * for the unknown headphone/system load; this is not per-earbud metering. */
uint16_t case_charge_budget_ma(bool headphone_requested);
#endif
