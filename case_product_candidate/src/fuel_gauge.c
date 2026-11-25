#include <math.h>
#include <string.h>
#include <errno.h>
#include <nrf_fuel_gauge.h>

#include "fuel_gauge.h"
#include "product_policy.h"

static uint8_t restore_state[CASE_GAUGE_STATE_MAX] __attribute__((aligned(8)));
static bool restore_pending;
static uint16_t restore_reference_mv;

bool case_fuel_gauge_restore(struct case_fuel_gauge *gauge, const void *state,
			     unsigned int size, uint16_t anchor, uint16_t vbat_mv)
{
	if (!gauge || gauge->initialized || !state ||
	    size != nrf_fuel_gauge_state_size || size > sizeof(restore_state) ||
	    vbat_mv < 3000 || vbat_mv > 4250 ||
	    (anchor && (anchor < 800 || anchor > 1000))) return false;
	memcpy(restore_state, state, size);
	restore_reference_mv = vbat_mv;
	restore_pending = true;
	gauge->full_anchor_valid = anchor != 0;
	gauge->full_anchor_raw_soc_deci_percent = anchor;
	return true;
}
int case_fuel_gauge_save(void *state, unsigned int capacity)
{
	if (nrf_fuel_gauge_state_size > capacity) return -ENOMEM;
	int rc = nrf_fuel_gauge_state_get(state, capacity);
	return rc ? rc : (int)nrf_fuel_gauge_state_size;
}

/* PowerUP 2.2.8, Jauch LP523450JU (article 246513), measured at 25 C.
 * The profiling EK used a fixed 10 kohm NTC equivalent. The Case supplies
 * its actual external battery NTC at runtime. This model is not yet validated
 * for accuracy across temperature or battery aging. */
static const struct battery_model battery_model = {
#include "LP523450JUNEU_25C.inc"
};

/* Display-only upper-end calibration. Until a measured empty endpoint exists,
 * the model's 0% remains the provisional lower endpoint. Never use this value
 * for charge, Boost, Ship, or other safety decisions. */
static uint16_t display_soc_deci_percent(const struct case_fuel_gauge *gauge)
{
	if (!gauge->full_anchor_valid) return gauge->raw_soc_deci_percent;
	uint32_t scaled =
		((uint32_t)gauge->raw_soc_deci_percent * 1000U +
		 gauge->full_anchor_raw_soc_deci_percent / 2U) /
		gauge->full_anchor_raw_soc_deci_percent;
	return scaled > 1000U ? 1000U : (uint16_t)scaled;
}

void case_fuel_gauge_invalidate(struct case_fuel_gauge *gauge)
{
	gauge->valid = false;
}

void case_fuel_gauge_observe(struct case_fuel_gauge *gauge,
			     bool vbus_present, bool charging, bool charge_full,
			     uint8_t charger_status, uint16_t charge_limit_ma)
{
	if (!gauge->initialized) return;

	/* nPM1300 BCHGCHARGESTATUS: complete, trickle, CC, CV.  A
	 * finished charge is retained by the charge manager after it disables
	 * the charger, so report it even without another IBAT conversion. */
	enum nrf_fuel_gauge_charge_state state = NRF_FUEL_GAUGE_CHARGE_STATE_IDLE;
	if (charge_full || (charging && (charger_status & (1U << 1))))
		state = NRF_FUEL_GAUGE_CHARGE_STATE_COMPLETE;
	else if (charging && (charger_status & (1U << 2)))
		state = NRF_FUEL_GAUGE_CHARGE_STATE_TRICKLE;
	else if (charging && (charger_status & (1U << 3)))
		state = NRF_FUEL_GAUGE_CHARGE_STATE_CC;
	else if (charging && (charger_status & (1U << 4)))
		state = NRF_FUEL_GAUGE_CHARGE_STATE_CV;
	else if (charging)
		state = NRF_FUEL_GAUGE_CHARGE_STATE_CC;

	if (!gauge->external_state_valid ||
	    vbus_present != gauge->last_vbus_present) {
		if (nrf_fuel_gauge_ext_state_update(
			vbus_present ? NRF_FUEL_GAUGE_EXT_STATE_INFO_VBUS_CONNECTED :
				NRF_FUEL_GAUGE_EXT_STATE_INFO_VBUS_DISCONNECTED,
			NULL) != 0) {
			case_fuel_gauge_invalidate(gauge);
			return;
		}
		gauge->last_vbus_present = vbus_present;
	}
	if (charge_limit_ma >= 32 && charge_limit_ma <= 800 &&
	    (!gauge->external_state_valid ||
	     charge_limit_ma != gauge->last_charge_limit_ma)) {
		union nrf_fuel_gauge_ext_state_info_data info = {
			.charge_current_limit = (float)charge_limit_ma / 1000.0f,
		};
		if (nrf_fuel_gauge_ext_state_update(
			NRF_FUEL_GAUGE_EXT_STATE_INFO_CHARGE_CURRENT_LIMIT,
			&info) != 0) {
			case_fuel_gauge_invalidate(gauge);
			return;
		}
		/* The nPM1300 charger uses 10% termination current. */
		info.charge_term_current = (float)charge_limit_ma / 10000.0f;
		if (nrf_fuel_gauge_ext_state_update(
			NRF_FUEL_GAUGE_EXT_STATE_INFO_TERM_CURRENT,
			&info) != 0) {
			case_fuel_gauge_invalidate(gauge);
			return;
		}
		gauge->last_charge_limit_ma = charge_limit_ma;
	}
	if (!gauge->external_state_valid || state != gauge->last_charge_state) {
		union nrf_fuel_gauge_ext_state_info_data info = {
			.charge_state = state,
		};
		if (nrf_fuel_gauge_ext_state_update(
			NRF_FUEL_GAUGE_EXT_STATE_INFO_CHARGE_STATE_CHANGE,
			&info) != 0) {
			case_fuel_gauge_invalidate(gauge);
			return;
		}
		gauge->last_charge_state = state;
	}
	gauge->external_state_valid = true;
	if (charge_full && gauge->valid && !gauge->full_anchor_valid &&
	    gauge->raw_soc_deci_percent >= 800U &&
	    gauge->raw_soc_deci_percent <= 1000U) {
		/* Capture the first PMIC-confirmed full point of this boot, not an
		 * arbitrary 92.2% constant from one charging experiment. */
		gauge->full_anchor_raw_soc_deci_percent =
			gauge->raw_soc_deci_percent;
		gauge->full_anchor_valid = true;
	}
	if (gauge->valid)
		gauge->soc_deci_percent = display_soc_deci_percent(gauge);
}

void case_fuel_gauge_update(struct case_fuel_gauge *gauge, int64_t now_ms,
			    uint16_t vbat_mv, uint16_t current_ma,
			    int32_t ntc_millicelsius, bool charging)
{
	if (now_ms < 0 || vbat_mv < 3000 || vbat_mv > 4250 ||
	    current_ma > 1000 || ntc_millicelsius < -10000 ||
	    ntc_millicelsius > 60000) {
		case_fuel_gauge_invalidate(gauge);
		return;
	}

	float voltage = (float)vbat_mv / 1000.0f;
	float current = (charging ? -1.0f : 1.0f) * (float)current_ma / 1000.0f;
	float temperature = (float)ntc_millicelsius / 1000.0f;
	/* Keep the library's learned state across diagnostic ADC outages.  The
	 * energy during an unmeasured gap is unknown, so never integrate a new
	 * current sample across that entire interval. */
	if (gauge->initialized &&
	    (now_ms < gauge->last_sample_ms ||
	     now_ms - gauge->last_sample_ms > 10000)) {
		gauge->last_sample_ms = now_ms;
	}
	if (!gauge->initialized) {
		/* Never carry an old learned state across a large voltage jump.
		 * Cold boots/Ship never request restoration in the first place. */
		int32_t difference = (int32_t)vbat_mv - restore_reference_mv;
		bool resume = restore_pending && difference >= -100 && difference <= 100;
		if (restore_pending && !resume) gauge->full_anchor_valid = false;
		struct nrf_fuel_gauge_init_parameters parameters = {
			.v0 = voltage,
			.i0 = current,
			.t0 = temperature,
			.model = &battery_model,
			.opt_params = NULL,
			.state = resume ? restore_state : NULL,
		};
		if (nrf_fuel_gauge_init(&parameters, NULL) != 0) {
			if (restore_pending) gauge->full_anchor_valid = false;
			restore_pending = false;
			case_fuel_gauge_invalidate(gauge);
			return;
		}
		restore_pending = false;
		gauge->initialized = true;
		gauge->external_state_valid = false;
		gauge->last_sample_ms = now_ms;
	}
	float delta = (float)(now_ms - gauge->last_sample_ms) / 1000.0f;
	if (delta < 0.0f) {
		case_fuel_gauge_invalidate(gauge);
		return;
	}
	float soc = nrf_fuel_gauge_process(voltage, current, temperature, delta, NULL);
	gauge->last_sample_ms = now_ms;
	if (!isfinite(soc) || soc < 0.0f || soc > 100.0f) {
		case_fuel_gauge_invalidate(gauge);
		return;
	}
	gauge->raw_soc_deci_percent = (uint16_t)lroundf(soc * 10.0f);
	gauge->soc_deci_percent = display_soc_deci_percent(gauge);
	gauge->valid = true;
}
