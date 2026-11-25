#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/product_policy.c"
int main(void)
{
	assert(CASE_PRODUCT_WINDOW_MS == 5400000);
	assert(!case_product_window_expired(true, CASE_PRODUCT_WINDOW_MS - 1, CASE_PRODUCT_WINDOW_MS));
	assert(case_product_window_expired(true, CASE_PRODUCT_WINDOW_MS, CASE_PRODUCT_WINDOW_MS));
	assert(case_product_window_expired(true, CASE_PRODUCT_WINDOW_MS + 1000, CASE_PRODUCT_WINDOW_MS));
	assert(!case_product_window_expired(false, CASE_PRODUCT_WINDOW_MS + 1000, CASE_PRODUCT_WINDOW_MS));
	struct case_event_queue q = {0}; struct case_event e;
	assert(!case_event_peek(&q, &e));
	for (unsigned int i = 0; i < 300; i++) case_event_add(&q, i, CASE_EVENT_MOTION, i);
	assert(q.count == 256 && q.lost == 44);
	assert(case_event_peek(&q, &e) && e.sequence == 45 && e.value == 44);
	assert(!case_event_ack(&q, e.sequence + 1));
	assert(case_event_ack(&q, 45));
	assert(!case_event_ack(&q, 45));
	q.next_sequence = UINT32_MAX;
	case_event_add(&q, 301, CASE_EVENT_BOOT, 1);
	assert(q.next_sequence == 1);
	struct case_retained_state r = {0};
	assert(!case_state_valid(&r));
	r.always = 1; r.anchor = 922; r.gauge_size = 64;
	case_state_commit(&r); assert(case_state_valid(&r));
	r.gauge[0] ^= 1; assert(!case_state_valid(&r));
	r.gauge[0] ^= 1; assert(case_state_valid(&r));
	r.magic = 0; assert(!case_state_valid(&r));
	case_state_commit(&r); r.version++; assert(!case_state_valid(&r));
	r.gauge_size = CASE_GAUGE_STATE_MAX + 1;
	case_state_commit(&r); assert(!case_state_valid(&r));
	r.gauge_size = 64; r.anchor = 700;
	case_state_commit(&r); assert(!case_state_valid(&r));
	assert(case_charge_budget_ma(false) == 400);
	assert(case_charge_budget_ma(true) == 100);
	memset(&r, 0, sizeof(r));
	assert(!case_state_boot(&r, true, 1));
	assert(r.failures == 1 && case_state_valid(&r));
	r.always = 1; case_state_commit(&r);
	assert(case_state_boot(&r, true, 2) && r.failures == 2 && r.always);
	assert(case_state_boot(&r, true, 2) && r.failures == 3);
	assert(!case_state_boot(&r, false, 4) && r.failures == 1 && !r.always);
	r.failures = UINT32_MAX; case_state_commit(&r);
	assert(case_state_boot(&r, true, 2) && r.failures == UINT32_MAX);
	r.checksum ^= 1;
	assert(!case_state_boot(&r, true, 2) && r.failures == 1);
	assert(case_boot_failure_count(0, false) == 1);
	assert(case_boot_failure_count(1, true) == 2);
	assert(case_boot_failure_count(2, true) == 3);
	assert(case_boot_failure_count(3, true) == 3);
	assert(case_boot_failure_count(UINT32_MAX, true) == 1);
	uint8_t misses = 0;
	assert(!case_power_voltage_valid(true,60,3300));
	assert(!case_power_voltage_valid(true,2499,3300));
	assert(!case_power_voltage_valid(true,3800,2499));
	assert(!case_power_voltage_valid(true,4251,3800));
	assert(!case_power_voltage_valid(true,3800,5251));
	assert(!case_power_voltage_valid(false,3800,3800));
	assert(case_power_voltage_valid(true,2500,2500));
	assert(case_power_voltage_valid(true,4250,5250));
	for (int i = 0; i < 9; i++) assert(!case_power_sample_failed(&misses, false, false));
	assert(case_power_sample_failed(&misses, false, false));
	assert(!case_power_sample_failed(&misses, true, false) && misses == 0);
	assert(!case_power_sample_failed(&misses, false, true) && misses == 0);
	puts("PASS: event overflow/ACK/wrap, retained integrity/version/ranges, USB charge budget");
}
