#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <nrf_fuel_gauge.h>

#include "../src/fuel_gauge.c"

static int init_calls;
static bool resumed;
const size_t nrf_fuel_gauge_state_size = 64;
int nrf_fuel_gauge_state_get(void *state, size_t size)
{
	if (size < nrf_fuel_gauge_state_size) return -ENOMEM;
	memset(state, 0x55, nrf_fuel_gauge_state_size); return 0;
}
static int process_calls;
static float last_current;
static float last_delta;
static int ext_calls[7];
static float last_charge_limit;
static float last_term_current;
static enum nrf_fuel_gauge_charge_state last_charge_state;
static float mocked_soc = 42.5f;

int nrf_fuel_gauge_ext_state_update(enum nrf_fuel_gauge_ext_state_info_type type,
	union nrf_fuel_gauge_ext_state_info_data *data)
{
	assert(type >= 0 && type < 7);
	ext_calls[type]++;
	if (type == NRF_FUEL_GAUGE_EXT_STATE_INFO_CHARGE_CURRENT_LIMIT)
		last_charge_limit = data->charge_current_limit;
	if (type == NRF_FUEL_GAUGE_EXT_STATE_INFO_TERM_CURRENT)
		last_term_current = data->charge_term_current;
	if (type == NRF_FUEL_GAUGE_EXT_STATE_INFO_CHARGE_STATE_CHANGE)
		last_charge_state = data->charge_state;
	return 0;
}

int nrf_fuel_gauge_init(const struct nrf_fuel_gauge_init_parameters *p, float *v0)
{
	(void)v0;
	assert(p->model != NULL);
	resumed = p->state != NULL;
	assert(p->v0 > 3.0f);
	init_calls++;
	return 0;
}

float nrf_fuel_gauge_process(float v, float i, float t, float delta,
			     struct nrf_fuel_gauge_state_info *state)
{
	(void)v;
	(void)t;
	(void)state;
	last_current = i;
	last_delta = delta;
	process_calls++;
	return mocked_soc;
}

int main(void)
{
	struct case_fuel_gauge gauge = {0};
	case_fuel_gauge_update(&gauge, 1000, 3800, 100, 25000, false);
	assert(gauge.valid && gauge.soc_deci_percent == 425);
	assert(init_calls == 1 && process_calls == 1);
	assert(fabsf(last_current - 0.1f) < 0.0001f);
	case_fuel_gauge_observe(&gauge, false, false, false, 0, 200);
	assert(ext_calls[NRF_FUEL_GAUGE_EXT_STATE_INFO_VBUS_DISCONNECTED] == 1);
	assert(ext_calls[NRF_FUEL_GAUGE_EXT_STATE_INFO_CHARGE_STATE_CHANGE] == 1);
	assert(fabsf(last_charge_limit - 0.2f) < 0.0001f);
	assert(fabsf(last_term_current - 0.02f) < 0.0001f);
	case_fuel_gauge_observe(&gauge, false, false, false, 0, 200);
	assert(ext_calls[NRF_FUEL_GAUGE_EXT_STATE_INFO_VBUS_DISCONNECTED] == 1);
	case_fuel_gauge_update(&gauge, 2000, 3810, 200, 25000, true);
	assert(fabsf(last_current + 0.2f) < 0.0001f);
	assert(fabsf(last_delta - 1.0f) < 0.0001f);
	case_fuel_gauge_observe(&gauge, true, true, false, 1U << 3, 200);
	assert(ext_calls[NRF_FUEL_GAUGE_EXT_STATE_INFO_VBUS_CONNECTED] == 1);
	assert(last_charge_state == NRF_FUEL_GAUGE_CHARGE_STATE_CC);
	case_fuel_gauge_observe(&gauge, true, false, true, 1U << 1, 200);
	assert(last_charge_state == NRF_FUEL_GAUGE_CHARGE_STATE_COMPLETE);
	case_fuel_gauge_update(&gauge, 2500, 4200, 0, 25000, false);
	assert(gauge.valid && fabsf(last_current) < 0.0001f);
	case_fuel_gauge_invalidate(&gauge);
	assert(!gauge.valid);
	case_fuel_gauge_update(&gauge, 3000, 0, 0, 25000, false);
	assert(!gauge.valid && process_calls == 3);
	case_fuel_gauge_update(&gauge, 20000, 3810, 100, 25000, false);
	assert(gauge.valid && init_calls == 1 && last_delta == 0.0f);
	/* A real PMIC completion anchors the public display at 100%, while
	 * subsequent discharge continues smoothly from that upper anchor. */
	mocked_soc = 92.2f;
	case_fuel_gauge_update(&gauge, 21000, 4200, 0, 25000, false);
	assert(gauge.soc_deci_percent == 922 && !gauge.full_anchor_valid);
	case_fuel_gauge_observe(&gauge, true, false, true, 1U << 1, 200);
	assert(gauge.full_anchor_valid &&
	       gauge.full_anchor_raw_soc_deci_percent == 922 &&
	       gauge.soc_deci_percent == 1000);
	mocked_soc = 46.1f;
	case_fuel_gauge_update(&gauge, 22000, 3800, 100, 25000, false);
	assert(gauge.soc_deci_percent == 500);
	case_fuel_gauge_invalidate(&gauge);
	assert(gauge.full_anchor_valid && !gauge.valid);
	uint8_t blob[64];
	assert(case_fuel_gauge_save(blob, sizeof(blob)) == 64);
	assert(case_fuel_gauge_save(blob, 10) == -ENOMEM);
	struct case_fuel_gauge warm = {0};
	assert(!case_fuel_gauge_restore(&warm, blob, 63, 922, 3800));
	assert(!case_fuel_gauge_restore(&warm, blob, 64, 500, 3800));
	assert(case_fuel_gauge_restore(&warm, blob, 64, 922, 3800));
	case_fuel_gauge_update(&warm, 100, 3810, 10, 25000, false);
	assert(resumed && warm.full_anchor_valid && last_delta == 0);
	struct case_fuel_gauge replaced = {0};
	assert(case_fuel_gauge_restore(&replaced, blob, 64, 922, 3800));
	case_fuel_gauge_update(&replaced, 100, 4200, 10, 25000, false);
	assert(!resumed && !replaced.full_anchor_valid);
	puts("PASS: fuel gauge sign, elapsed time, invalid sample, bounded warm restore and changed battery");
	return 0;
}
