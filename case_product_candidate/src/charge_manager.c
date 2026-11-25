#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/util.h>

#include "charge_manager.h"
#include "power_telemetry.h"
#include "product_policy.h"
#include "charge_limits.h"

#define NPM1300_ADDR       0x6b
#define VBUSINILIMUPDATE   0x0200
#define VBUSINILIM0        0x0201
#define USBCDETECTSTATUS   0x0205
#define MAINEVENTS         0x0002
#define MAINEVENTSCLR      0x0003
#define TASKVBUSMEASURE    0x0507
#define ADCVBUSMSB         0x0519
#define ADCGP1LSBS         0x051a
#define VBUSINSTATUS       0x0207
#define BCHGERRCLR         0x0300
#define BCHGENABLESET      0x0304
#define BCHGENABLECLR      0x0305
#define BCHGDISABLESET     0x0306
#define BCHGCHARGESTATUS   0x0334
#define BCHGERRREASON      0x0336
#define BCHGERRSENSOR      0x0337
#define ADCCONFIG          0x0509
#define ADCNTCRSEL         0x050a
#define ADCAUTOTIMCONF     0x050b
#define TASKAUTOTIMUPDATE  0x050c
#define ADCRESULTNTCMSB    0x0512
#define ADCRESULTTEMPMSB   0x0513
#define ADCRESULTVBATMSB   0x0511
#define ADCRESULTLSBS      0x0515
#define GPIOMODE2          0x0602
#define GPIOSTATUS         0x061e

#define CHARGE_FAILSAFE_MS (8LL * 60LL * 60LL * 1000LL)
#define RECOVERY_MIN_MV CASE_CHARGE_RECOVERY_MIN_MV
#define RECOVERY_EXIT_MV 3300U
#define RECOVERY_START_MA 50U
#define RECOVERY_PROGRESS_MS (10LL * 60LL * 1000LL)
#define RECOVERY_TIMEOUT_MS (30LL * 60LL * 1000LL)
#define RECOVERY_PROGRESS_MV 10U
#define RECOVERY_EXIT_SAMPLES 3U
#define REQUIRED_SAMPLES   3
#define AUTO_RAISE_SAMPLES 10
#define AUTO_SLOPE_GUARD_MC 300
#define AUTO_SLOPE_ZONE_MC  8000
#define AUTO_DIE_LIMIT_MC  65000
#define AUTO_200_UP_MAX_MC  45000
#define AUTO_200_DOWN_MC    48000
#define AUTO_200_MIN_REQUEST_MA 175
#define AUTO_200_FAST_RISE_SAMPLES 3
#define AUTO_200_SETTLE_MS 10000
#define AUTO_200_SETTLE_ESCAPE_MC 52000
#define CONTROL_TARGET_CHARGE_MC   50000
#define CONTROL_TARGET_COMBINED_MC 52000
#define CONTROL_PAUSE_MC           58000
#define CONTROL_RESUME_MC          52000
#define CONTROL_INTEGRAL_LIMIT     6000000
#define AUTO_400_PAUSE_MC          68000
#define AUTO_400_RESUME_MC         60000
#define AUTO_400_FAULT_MC          80000
#define AUTO_400_FLOOR_MC          66000
#define AUTO_400_SETTLE_MS         10000
#define AUTO_400_SETTLE_ESCAPE_MC  1000

/* BCHGISET uses index bits [8:1] in the MSB register and bit [0] in the LSB
 * register. With the nPM1300 32 mA + 2 mA/step range beginning at index 16,
 * 200 mA is index 100: MSB=50 and LSB=0. */
#define DEFAULT_CHARGE_CURRENT_MA 200U
#define DEFAULT_AUTO_LIMIT_MA     400U

static const uint16_t charge_currents_ma[] = {
	32, 50, 100, 150, 200, 250, 300, 400,
};

struct setting {
	uint16_t reg;
	uint8_t value;
};

/* Lab version 0.3.16 selects a reviewed fixed 32..400 mA current or an adaptive
 * thermal-control profile with
 * the attached Eaton NRBG104F3950B1F NTC. VTERM index 8 is 4.20 V. The NTC
 * comparator values preserve 10/15 C cold stop/resume and 40/35 C hot
 * stop/resume for its B25/50=3950 K curve. Software derates before the
 * independent nPM1300 70 C stop / 60 C resume die-temperature backstop. */
static const struct setting charge_profile[] = {
	{0x030c, 8}, {0x030d, 6},
	{0x030e, 0}, /* 2.9 V trickle threshold. */
	{0x030f, 0}, /* End charge below 10% of the selected ISET. */
	{0x0310, 171}, {0x0311, 1}, {0x0312, 157}, {0x0313, 0},
	{0x0314, 101}, {0x0315, 0}, {0x0316, 88}, {0x0317, 3},
	{0x0318, 102}, {0x0319, 2}, /* K=410: charger stop at about 70 C. */
	{0x031a, 105}, {0x031b, 2}, /* K=422: charger resume at about 60 C. */
	{0x033c, 0},
	{BCHGDISABLESET, 1}, /* NTC enabled, automatic recharge disabled. */
	{ADCCONFIG, 0}, {ADCNTCRSEL, 1}, {ADCAUTOTIMCONF, 0x0d},
	{0x0524, 1}, /* Enable diagnostic IBAT ADC; no control feedback. */
	{VBUSINILIM0, 5}, /* 500 mA VBUS limit for charging plus system load. */
};

static int read_reg(const struct device *i2c, uint16_t reg, uint8_t *value)
{
	const uint8_t address[] = {reg >> 8, reg & 0xff};

	return i2c_write_read(i2c, NPM1300_ADDR, address, sizeof(address), value, 1);
}

static bool current_supported(uint16_t current_ma)
{
	for (size_t i = 0; i < ARRAY_SIZE(charge_currents_ma); ++i) {
		if (charge_currents_ma[i] == current_ma) return true;
	}
	return false;
}

static bool write_allowed(uint16_t reg, uint8_t value)
{
	if (reg == VBUSINILIM0 && (value == 5 || value == 10)) return true;
	if (reg == MAINEVENTSCLR && value == 0x80) return true;
	if (reg == TASKVBUSMEASURE && value == 1) return true;
	if (reg == 0x0308 &&
	    (value == 8 || value == 12 || value == 25 || value == 37 ||
	     value == 50 || value == 62 || value == 75 || value == 100)) {
		return true;
	}
	if (reg == 0x0309 && (value == 0 || value == 1)) {
		return true;
	}
	if ((reg == ADCAUTOTIMCONF && value == 0) ||
	    (reg == GPIOMODE2 && value == 0x09)) {
		return true;
	}
	if ((reg == BCHGERRCLR || reg == BCHGENABLESET || reg == BCHGENABLECLR ||
	     reg == VBUSINILIMUPDATE || reg == TASKAUTOTIMUPDATE) && value == 1) {
		return true;
	}
	for (size_t i = 0; i < ARRAY_SIZE(charge_profile); ++i) {
		if (reg == charge_profile[i].reg && value == charge_profile[i].value) {
			return true;
		}
	}
	return false;
}

static int write_reg(const struct device *i2c, uint16_t reg, uint8_t value)
{
	if (!write_allowed(reg, value)) {
		return -EPERM;
	}
	const uint8_t data[] = {reg >> 8, reg & 0xff, value};

	return i2c_write(i2c, data, sizeof(data), NPM1300_ADDR);
}

static int expect(const struct device *i2c, uint16_t reg, uint8_t mask,
		  uint8_t expected)
{
	uint8_t value;
	int rc = read_reg(i2c, reg, &value);

	return rc ? rc : ((value & mask) == expected ? 0 : -EPERM);
}

static int force_off(const struct device *i2c)
{
	for (unsigned int attempt = 0; attempt < 3; ++attempt) {
		int rc = write_reg(i2c, BCHGENABLECLR, 1);
		rc |= write_reg(i2c, GPIOMODE2, 0x09);
		if (!rc && !expect(i2c, BCHGENABLESET, BIT(0), 0) &&
		    !expect(i2c, GPIOMODE2, 0xff, 0x09) &&
		    !expect(i2c, GPIOSTATUS, BIT(2), 0)) {
			return 0;
		}
	}
	return -EIO;
}

static int disable_charger_preserve_boost(
	const struct device *i2c, const struct case_charge_manager *manager)
{
	int rc = write_reg(i2c, BCHGENABLECLR, 1);

	if (!rc) rc = expect(i2c, BCHGENABLESET, BIT(0), 0);
	if (!rc) {
		rc = expect(i2c, GPIOMODE2, 0xff,
			    manager->boost_expected ? 0x08 : 0x09);
	}
	if (!rc) {
		rc = expect(i2c, GPIOSTATUS, BIT(2),
			    manager->boost_expected ? BIT(2) : 0);
	}
	return rc;
}

/* CC1/CC2 each encode 0=absent, 1=default, 2=1.5 A, 3=3 A.
 * Require exactly one connected CC and three spaced confirmations before
 * raising our board ceiling to 1 A. Ambiguous/absent/default CC falls back
 * immediately to the existing 500 mA policy, never inferred from voltage. */
static uint16_t usb_source_ceiling(uint8_t cc)
{
	uint8_t a = cc & 3U, b = (cc >> 2) & 3U;
	return !(cc & 0xf0U) && ((a >= 2 && !b) || (b >= 2 && !a)) ?
		1000U : 500U;
}

static int program_charge_current(const struct device *i2c, uint16_t current_ma);

static bool input_voltage_fresh(const struct case_charge_manager *manager,
	int64_t now_ms)
{
	return manager->input_voltage_valid && now_ms >= manager->input_voltage_ms &&
		now_ms - manager->input_voltage_ms <= 2000;
}

/* Nonblocking, single-shot VBUS conversion. Clear/check only its own ready
 * bit; never alter charger auto-ADC timing, IBAT events or shared ADC mode.
 * A result across a long probe gap is discarded rather than reused. */
static int sample_input_voltage(const struct device *i2c,
	struct case_charge_manager *manager, int64_t now_ms, bool present)
{
	uint8_t events = 0, msb = 0, lsb = 0;
	int rc = 0;
	manager->input_voltage_valid = false;
	if (present && manager->input_adc_pending &&
	    now_ms - manager->input_adc_started_ms <= 2000) {
		rc = read_reg(i2c, MAINEVENTS, &events);
		if (!rc && (events & 0x80)) {
			rc = read_reg(i2c, ADCVBUSMSB, &msb);
			if (!rc) rc = read_reg(i2c, ADCGP1LSBS, &lsb);
			uint16_t raw = ((uint16_t)msb << 2) | (lsb >> 6);
			if (!rc && raw > 0 && raw < 1023) {
				manager->input_vbus_mv = (7500U * raw + 512U) / 1024U;
				manager->input_voltage_ms = now_ms;
				manager->input_voltage_valid = true;
			}
		}
	}
	manager->input_adc_pending = false;
	if (rc || !present) return rc;
	rc = write_reg(i2c, MAINEVENTSCLR, 0x80);
	if (!rc) rc = read_reg(i2c, MAINEVENTS, &events);
	if (!rc && !(events & 0x80)) {
		rc = write_reg(i2c, TASKVBUSMEASURE, 1);
		if (!rc) {
			manager->input_adc_pending = true;
			manager->input_adc_started_ms = now_ms;
		}
	}
	return rc;
}

int case_charge_update_usb(const struct device *i2c,
	struct case_charge_manager *manager, int64_t now_ms)
{
	uint8_t cc = 0, vbus = 0, configured = 0;
	if (!i2c || !manager) return -EINVAL;
	if (manager->probe_paused) return -EBUSY;
	if (now_ms < manager->next_usb_poll_ms) return 0;
	manager->next_usb_poll_ms = now_ms + 1000;
	int rc = read_reg(i2c, VBUSINSTATUS, &vbus);
	if (!rc) rc = read_reg(i2c, USBCDETECTSTATUS, &cc);
	if (rc) {
		/* Never leave a previously increased limit on an unreadable source. */
		manager->usb_high_samples = 0;
		manager->input_voltage_valid = false;
		manager->input_adc_pending = false;
		int fallback_rc = write_reg(i2c, VBUSINILIM0, 5);
		if (!fallback_rc) fallback_rc = expect(i2c, VBUSINILIM0, 0xff, 5);
		if (!fallback_rc) fallback_rc = write_reg(i2c, VBUSINILIMUPDATE, 1);
		manager->usb_input_limit_ma = fallback_rc ? 0 : 500;
		return rc;
	}
	if (cc != manager->usb_cc_status || !(vbus & BIT(0)))
		manager->usb_high_samples = 0;
	manager->usb_cc_status = cc;
	uint16_t limit = 500;
	if ((vbus & BIT(0)) && usb_source_ceiling(cc) == 1000) {
		if (manager->usb_high_samples < 3) ++manager->usb_high_samples;
		if (manager->usb_high_samples == 3) limit = 1000;
	} else {
		manager->usb_high_samples = 0;
	}
	rc = read_reg(i2c, VBUSINILIM0, &configured);
	if (!rc && configured > limit / 100U && manager->boost_expected &&
	    manager->state == CASE_CHARGE_ACTIVE && manager->current_ma > 32 &&
	    now_ms < manager->deadline_ms) {
		/* Source permission was withdrawn: free headphone headroom BEFORE
		 * lowering the common input ceiling. Subsequent recovery ramps slowly. */
		/* Do not re-enable here before the normal fault/temperature guards
		 * have run. Enter a guarded input pause and lower ISET while off. */
		rc = disable_charger_preserve_boost(i2c, manager);
		if (!rc) rc = program_charge_current(i2c, 32);
		if (!rc) {
			manager->current_ma = 32;
			manager->input_paused = true;
			manager->input_good_samples = 0;
			manager->next_input_resume_ms = now_ms + 1000;
			manager->state = CASE_CHARGE_THERMAL_PAUSE;
		}
		manager->auto_raise_samples = 0;
		manager->thermal_integral = 0;
	}
	if (!rc && configured != limit / 100U) {
		rc = write_reg(i2c, VBUSINILIM0, limit / 100U);
		if (!rc) rc = expect(i2c, VBUSINILIM0, 0xff, limit / 100U);
	}
	/* Removal restores the PMIC startup selector, even if ILIM0 retained its
	 * old value. Re-select it while VBUS is present, not just after a write. */
	if (!rc && (vbus & BIT(0))) rc = write_reg(i2c, VBUSINILIMUPDATE, 1);
	if (!rc) manager->usb_input_limit_ma = limit;
	if (!rc) rc = sample_input_voltage(i2c, manager, now_ms, vbus & BIT(0));
	return rc;
}

static bool preflight_valid(const struct case_charge_manager *manager,
			    const struct case_power_telemetry *power)
{
	uint16_t minimum_mv = manager->automatic_current &&
		!manager->combined_mode ? RECOVERY_MIN_MV : 3300U;

	return power && power->vbus_present && power->vbus_mv >= 4700 &&
		power->vbus_mv <= 5250 && power->vbat_mv >= minimum_mv &&
		power->vbat_mv <= 4150 && power->ntc_millicelsius >= CASE_CHARGE_MIN_NTC_MC &&
		power->ntc_millicelsius <= CASE_CHARGE_START_MAX_NTC_MC &&
		power->die_millicelsius >= 0 && power->die_millicelsius <= 60000;
}

static int program_charge_current(const struct device *i2c,
				  uint16_t current_ma)
{
	uint16_t index = current_ma / 2U;
	int rc;

	if (!current_supported(current_ma)) return -EINVAL;
	rc = write_reg(i2c, 0x0308, index / 2U);
	if (!rc) rc = write_reg(i2c, 0x0309, index & 0x01U);
	if (!rc) rc = expect(i2c, 0x0308, 0xff, index / 2U);
	if (!rc) rc = expect(i2c, 0x0309, 0xff, index & 0x01U);
	return rc;
}

static int configure_and_enable(const struct device *i2c,
				uint16_t current_ma)
{
	int rc = force_off(i2c);

	if (!rc) rc = program_charge_current(i2c, current_ma);

	for (size_t i = 0; !rc && i < ARRAY_SIZE(charge_profile); ++i) {
		rc = write_reg(i2c, charge_profile[i].reg, charge_profile[i].value);
		if (!rc) {
			rc = expect(i2c, charge_profile[i].reg, 0xff,
				    charge_profile[i].value);
		}
	}
	if (!rc) rc = write_reg(i2c, VBUSINILIMUPDATE, 1);
	if (!rc) rc = write_reg(i2c, TASKAUTOTIMUPDATE, 1);
	if (!rc) rc = write_reg(i2c, BCHGERRCLR, 1);
	if (!rc) rc = expect(i2c, VBUSINSTATUS, 0x3f, 0x21);
	if (!rc) rc = write_reg(i2c, BCHGENABLESET, 1);
	if (!rc) rc = expect(i2c, BCHGENABLESET, BIT(0), BIT(0));

	if (rc) {
		(void)force_off(i2c);
	}
	return rc;
}

static int change_active_current(const struct device *i2c,
				 struct case_charge_manager *manager,
				 uint16_t current_ma)
{
	int rc = disable_charger_preserve_boost(i2c, manager);

	if (!rc) rc = program_charge_current(i2c, current_ma);
	if (!rc) rc = write_reg(i2c, BCHGENABLESET, 1);
	if (!rc) rc = expect(i2c, BCHGENABLESET, BIT(0), BIT(0));
	if (rc) {
		(void)force_off(i2c);
		manager->boost_expected = false;
		return rc;
	}
	manager->current_ma = current_ma;
	return 0;
}

static int resume_charger_preserve_boost(
	const struct device *i2c, struct case_charge_manager *manager)
{
	uint8_t expected_mode = manager->boost_expected ? 0x08 : 0x09;
	uint8_t expected_level = manager->boost_expected ? BIT(2) : 0;
	int rc = expect(i2c, GPIOMODE2, 0xff, expected_mode);

	if (!rc) rc = expect(i2c, GPIOSTATUS, BIT(2), expected_level);
	if (!rc) rc = program_charge_current(i2c, manager->current_ma);
	if (!rc) rc = write_reg(i2c, BCHGERRCLR, 1);
	if (!rc) rc = write_reg(i2c, BCHGENABLESET, 1);
	if (!rc) rc = expect(i2c, BCHGENABLESET, BIT(0), BIT(0));
	if (rc) {
		(void)force_off(i2c);
		manager->boost_expected = false;
		return rc;
	}
	manager->state = CASE_CHARGE_ACTIVE;
	return 0;
}

static uint16_t current_at_or_below(int32_t requested_ma, uint16_t limit_ma)
{
	uint16_t selected = charge_currents_ma[0];

	for (size_t i = 0; i < ARRAY_SIZE(charge_currents_ma); ++i) {
		if (charge_currents_ma[i] > limit_ma ||
		    charge_currents_ma[i] > requested_ma) break;
		selected = charge_currents_ma[i];
	}
	return selected;
}

static uint16_t next_current_towards(uint16_t current_ma, uint16_t target_ma)
{
	for (size_t i = 0; i < ARRAY_SIZE(charge_currents_ma); ++i) {
		if (charge_currents_ma[i] > current_ma) {
			return charge_currents_ma[i] < target_ma ?
				charge_currents_ma[i] : target_ma;
		}
	}
	return current_ma;
}

static bool standalone_auto_400(const struct case_charge_manager *manager)
{
	return manager->automatic_current && !manager->combined_mode &&
		!manager->boost_expected &&
		manager->auto_limit_ma == 400;
}

/* Discrete downshift bands leave headroom below the 68 C software pause and
 * the independent 70 C PMIC charger stop. Neither is an operating setpoint. */
static uint16_t auto_400_temperature_limit(int32_t die_mc)
{
	if (die_mc >= AUTO_400_FLOOR_MC) return 32;
	if (die_mc >= 65000) return 50;
	if (die_mc >= 64000) return 100;
	if (die_mc >= 62000) return 150;
	if (die_mc >= 59000) return 200;
	if (die_mc >= 56000) return 250;
	if (die_mc >= 52000) return 300;
	return 400;
}

/* Upward thresholds are lower than the matching downshift thresholds, so one
 * coarse ADC count cannot repeatedly toggle a current step. */
static int32_t auto_400_raise_below_mc(uint16_t current_ma)
{
	switch (current_ma) {
	case 32: return 63000;
	case 50: return 61000;
	case 100: return 59000;
	case 150: return 57000;
	case 200: return 54000;
	case 250: return 51000;
	case 300: return 48000;
	default: return -1;
	}
}

static uint16_t next_lower_current(uint16_t current_ma)
{
	uint16_t previous = charge_currents_ma[0];
	for (size_t i = 1; i < ARRAY_SIZE(charge_currents_ma); ++i) {
		if (charge_currents_ma[i] >= current_ma) return previous;
		previous = charge_currents_ma[i];
	}
	return previous;
}

static uint16_t automatic_400_current_target(
	struct case_charge_manager *manager, int64_t now_ms)
{
	uint16_t allowed = auto_400_temperature_limit(manager->die_millicelsius);
	bool hot_ntc = manager->ntc_millicelsius >= 30000;
	bool rapid_rise = manager->current_ma >= 300 &&
		manager->die_millicelsius >= 48000 &&
		manager->die_slope_millicelsius > AUTO_SLOPE_GUARD_MC;
	bool confirmed_fast_rise;

	manager->thermal_integral = 0;
	if (rapid_rise) {
		if (manager->auto_fast_rise_samples < AUTO_200_FAST_RISE_SAMPLES)
			manager->auto_fast_rise_samples++;
	} else {
		manager->auto_fast_rise_samples = 0;
	}
	confirmed_fast_rise =
		manager->auto_fast_rise_samples >= AUTO_200_FAST_RISE_SAMPLES;
	if (hot_ntc || manager->die_millicelsius >= AUTO_400_FLOOR_MC)
		allowed = 32;
	else if (confirmed_fast_rise &&
		 allowed >= manager->current_ma)
		allowed = next_lower_current(manager->current_ma);

	manager->auto_requested_ma = allowed;
	manager->auto_target_ma = allowed;
	if (allowed < manager->current_ma) {
		bool settle = now_ms < manager->auto_settle_until_ms &&
			manager->die_millicelsius <
			manager->auto_settle_die_millicelsius +
			AUTO_400_SETTLE_ESCAPE_MC;
		if (settle && !confirmed_fast_rise && !hot_ntc &&
		    manager->die_millicelsius < AUTO_400_FLOOR_MC) {
			manager->auto_target_ma = manager->current_ma;
			manager->auto_gate = 'O';
			return manager->current_ma;
		}
		/* A rapidly hotter die or an NTC limit bypasses the observation.
		 * Otherwise take one step, then watch the response for ten seconds. */
		uint16_t next = (hot_ntc ||
			manager->die_millicelsius >= AUTO_400_FLOOR_MC) ?
			32 : next_lower_current(manager->current_ma);
		manager->auto_target_ma = next;
		manager->auto_raise_samples = 0;
		manager->auto_fast_rise_samples = 0;
		manager->auto_settle_die_millicelsius = manager->die_millicelsius;
		manager->auto_settle_until_ms = now_ms + AUTO_400_SETTLE_MS;
		manager->auto_gate = 'B';
		return next;
	}
	if (manager->auto_settle_until_ms > now_ms) {
		manager->auto_raise_samples = 0;
		manager->auto_target_ma = manager->current_ma;
		manager->auto_gate = 'O';
		return manager->current_ma;
	}
	int32_t raise_below_mc = auto_400_raise_below_mc(manager->current_ma);
	if (raise_below_mc >= 0 &&
	    manager->die_millicelsius <= raise_below_mc && !hot_ntc &&
	    manager->die_slope_millicelsius < AUTO_SLOPE_GUARD_MC) {
		manager->auto_target_ma = next_current_towards(
			manager->current_ma, 400);
		if (++manager->auto_raise_samples >= AUTO_RAISE_SAMPLES) {
			manager->auto_raise_samples = 0;
			manager->auto_gate = 'U';
			return next_current_towards(manager->current_ma, 400);
		}
		manager->auto_gate = 'W';
	} else {
		manager->auto_raise_samples = 0;
		manager->auto_target_ma = manager->current_ma;
		manager->auto_gate = 'K';
	}
	return manager->current_ma;
}

static uint16_t automatic_start_current(const struct case_charge_manager *manager)
{
	uint16_t start;

	if (manager->combined_mode) {
		start = 50;
	} else if (manager->vbat_mv < RECOVERY_EXIT_MV) {
		start = RECOVERY_START_MA;
	} else if (manager->vbat_mv < 3400) {
		start = 100;
	} else if (manager->vbat_mv < 3900) {
		start = 150;
	} else {
		start = 200;
	}
	return start < manager->auto_limit_ma ? start : manager->auto_limit_ma;
}

/* A bounded PI controller supplies the target, while the surrounding slew and
 * slope limits make increases deliberately slow and reductions immediate.
 * Temperatures are sampled approximately once per second by the main loop. */
static uint16_t automatic_current_target(struct case_charge_manager *manager,
					 int64_t now_ms)
{
	bool auto_200 = !manager->combined_mode && manager->auto_limit_ma == 200;
	int32_t target_mc = manager->combined_mode ?
		CONTROL_TARGET_COMBINED_MC : CONTROL_TARGET_CHARGE_MC;
	int32_t error_mc = target_mc - manager->die_millicelsius;
	int32_t desired_ma;
	int32_t delta_mc = 0;
	bool near_target;
	bool hold_200 = false;
	bool observe_150 = false;
	bool band_downshift = false;

	if (manager->previous_die_millicelsius > 0) {
		delta_mc = manager->die_millicelsius -
			manager->previous_die_millicelsius;
		manager->die_slope_millicelsius =
			(3 * manager->die_slope_millicelsius + delta_mc) / 4;
	}
	manager->previous_die_millicelsius = manager->die_millicelsius;
	if (standalone_auto_400(manager)) {
		return automatic_400_current_target(manager, now_ms);
	}
	near_target = manager->die_millicelsius > target_mc - AUTO_SLOPE_ZONE_MC;

	manager->thermal_integral += error_mc;
	if (manager->thermal_integral > CONTROL_INTEGRAL_LIMIT) {
		manager->thermal_integral = CONTROL_INTEGRAL_LIMIT;
	} else if (manager->thermal_integral < -CONTROL_INTEGRAL_LIMIT) {
		manager->thermal_integral = -CONTROL_INTEGRAL_LIMIT;
	}

	/* 50/100 mA feed-forward plus 10 mA/K proportional and a deliberately
	 * slow integral term. A rising die-temperature slope is predictive and
	 * removes current before the absolute threshold is reached. */
	desired_ma = (manager->combined_mode ? 50 : 100) +
		error_mc / 100 + manager->thermal_integral / 100000;
	/* One nPM1300 die-temperature ADC count is coarse enough to look like a
	 * short rise of roughly 0.2 C/s after filtering. Ignore that quantization
	 * step; retain predictive derating for a sustained rise above 0.3 C/s. */
	if (!auto_200 && near_target &&
	    manager->die_slope_millicelsius > AUTO_SLOPE_GUARD_MC) {
		desired_ma -= manager->die_slope_millicelsius / 2;
	}
	if (manager->die_millicelsius >= 56000 ||
	    manager->ntc_millicelsius >= 30000) {
		desired_ma = 32;
	}
	if (desired_ma < 32) desired_ma = 32;
	if (desired_ma > manager->auto_limit_ma) {
		desired_ma = manager->auto_limit_ma;
	}
	uint16_t target_ma = current_at_or_below(desired_ma,
		manager->auto_limit_ma);
	/* Standalone AUTO LIMIT 200 has one bounded 150/200 mA temperature band.
	 * A single coarse die-ADC step must not subtract hundreds of mA. Three
	 * consecutive fast-rise samples may preempt the 48 C downshift. After a
	 * normal 200 -> 150 reduction, wait 10 s before another normal step;
	 * >=52 C, >=30 C NTC, PMIC faults, and the 56/58/65 C guards bypass it. */
	if (auto_200) {
		if (manager->current_ma == 200 &&
		    manager->die_millicelsius >= 44000 &&
		    manager->die_slope_millicelsius > AUTO_SLOPE_GUARD_MC) {
			if (manager->auto_fast_rise_samples < AUTO_200_FAST_RISE_SAMPLES) {
				manager->auto_fast_rise_samples++;
			}
		} else {
			manager->auto_fast_rise_samples = 0;
		}
		if (manager->ntc_millicelsius < 30000 &&
		    manager->die_millicelsius < 56000) {
			if (manager->current_ma == 200) {
				if (manager->die_millicelsius >= AUTO_200_DOWN_MC ||
				    manager->auto_fast_rise_samples >=
				    AUTO_200_FAST_RISE_SAMPLES) {
					target_ma = 150;
					band_downshift = true;
				} else {
					target_ma = 200;
					hold_200 = true;
				}
			} else if (manager->current_ma == 150 &&
				   now_ms < manager->auto_settle_until_ms &&
				   manager->die_millicelsius <
				   AUTO_200_SETTLE_ESCAPE_MC) {
				target_ma = 150;
				observe_150 = true;
			} else if (manager->current_ma == 150 &&
				   manager->die_millicelsius <= AUTO_200_UP_MAX_MC &&
				   desired_ma >= AUTO_200_MIN_REQUEST_MA &&
				   target_ma == 150) {
				target_ma = 200;
			}
		}
	} else {
		manager->auto_fast_rise_samples = 0;
		manager->auto_settle_until_ms = 0;
	}
	manager->auto_requested_ma = (uint16_t)desired_ma;
	manager->auto_target_ma = target_ma;

	if (target_ma < manager->current_ma) {
		manager->auto_raise_samples = 0;
		manager->auto_gate = band_downshift ? 'B' : 'D';
		return target_ma;
	}
	if (target_ma > manager->current_ma) {
		bool die_headroom = manager->die_millicelsius <= target_mc - 2000;
		bool slope_headroom = !near_target ||
			manager->die_slope_millicelsius < AUTO_SLOPE_GUARD_MC;
		/* At 30 C the existing immediate 32 mA derating applies.
		 * Do not block the preceding 29..30 C band from ramping. */
		bool ntc_headroom = manager->ntc_millicelsius < 30000;
		bool stable_headroom = die_headroom && slope_headroom && ntc_headroom;

		if (!stable_headroom) {
			manager->auto_raise_samples = 0;
			manager->auto_gate = !die_headroom ? 'H' :
				!slope_headroom ? 'S' : 'N';
		} else if (++manager->auto_raise_samples >= AUTO_RAISE_SAMPLES) {
			manager->auto_raise_samples = 0;
			manager->auto_gate = 'U';
			return next_current_towards(manager->current_ma, target_ma);
		} else {
			manager->auto_gate = 'W';
		}
	} else {
		manager->auto_raise_samples = 0;
		manager->auto_gate = hold_200 ? 'K' : observe_150 ? 'O' : 'E';
	}
	return manager->current_ma;
}

static int active_guard(const struct device *i2c,
			struct case_charge_manager *manager, int64_t now_ms)
{
	uint8_t vbus = 0, reason = 0, sensor = 0;
	uint8_t ntc_msb = 0, temp_msb = 0, vbat_msb = 0, lsb = 0;
	int rc = expect(i2c, BCHGENABLESET, BIT(0), BIT(0));

	manager->fault_cause = CASE_CHARGE_FAULT_NONE;
	if (rc) manager->fault_cause = CASE_CHARGE_FAULT_ENABLE;
	if (!rc) {
		rc = expect(i2c, GPIOMODE2, 0xff,
			    manager->boost_expected ? 0x08 : 0x09);
		if (rc) manager->fault_cause = CASE_CHARGE_FAULT_BOOST_SAFETY;
	}
	if (!rc) {
		rc = expect(i2c, GPIOSTATUS, BIT(2),
			    manager->boost_expected ? BIT(2) : 0);
		if (rc) manager->fault_cause = CASE_CHARGE_FAULT_BOOST_SAFETY;
	}
	if (!rc) rc = read_reg(i2c, VBUSINSTATUS, &vbus);
	if (!rc) manager->vbus_status = vbus;
	if (!rc) rc = read_reg(i2c, BCHGERRREASON, &reason);
	if (!rc) rc = read_reg(i2c, BCHGERRSENSOR, &sensor);
	if (!rc) rc = read_reg(i2c, 0x0333, &manager->die_status);
	if (!rc) rc = read_reg(i2c, 0x0332, &manager->ntc_status);
	if (!rc) rc = read_reg(i2c, BCHGCHARGESTATUS, &manager->charger_status);
	if (!rc) rc = read_reg(i2c, ADCRESULTNTCMSB, &ntc_msb);
	if (!rc) rc = read_reg(i2c, ADCRESULTTEMPMSB, &temp_msb);
	if (!rc) rc = read_reg(i2c, ADCRESULTVBATMSB, &vbat_msb);
	if (!rc) rc = read_reg(i2c, ADCRESULTLSBS, &lsb);
	if (!rc) {
		manager->ntc_raw = ((uint16_t)ntc_msb << 2) | ((lsb >> 2) & 3);
		manager->die_raw = ((uint16_t)temp_msb << 2) | ((lsb >> 4) & 3);
		manager->vbat_raw = ((uint16_t)vbat_msb << 2) | (lsb & 3);
		manager->vbat_mv = (5000U * manager->vbat_raw + 512U) / 1024U;
		manager->die_millicelsius = case_power_decode_die(manager->die_raw);
		uint32_t ntc_ohms;
		if (manager->vbat_raw == 0 || manager->vbat_raw >= 1023 ||
		    manager->die_raw == 0 || manager->die_raw >= 1023) {
			rc = -ERANGE;
		} else {
			rc = case_power_decode_ntc(manager->ntc_raw, &ntc_ohms,
						   &manager->ntc_millicelsius);
		}
	}
	/* Capture both live ADC values before evaluating comparator faults. This
	 * preserves the actual die temperature at the instant charging is stopped. */
	/* VBUSINSTATUS bit 1 means the configured input-current limiter is active.
	 * That is expected during a combined charger + boost transient and does not
	 * mean that VBUS was removed. Keep accepting it while VBUS is present,
	 * VBUSOUT is active, and no overvoltage/undervoltage/suspend bit is set. */
	if (!rc && (!(vbus & BIT(0)) || !(vbus & BIT(5)) ||
		    (vbus & (BIT(2) | BIT(3) | BIT(4))))) {
		rc = -ENOLINK;
	}
	if (!rc && (reason || sensor)) {
		manager->fault_cause = CASE_CHARGE_FAULT_PMIC;
		rc = -EIO;
	}
	/* DIETEMPSTATUS reports the PMIC's temporary charger stop. In the
	 * standalone AUTO 400 lab profile, handle it as a cooling pause rather
	 * than a latched fault. Other profiles retain their existing behavior. */
	if (!rc && (manager->die_status & BIT(0)) &&
	    !standalone_auto_400(manager)) {
		manager->fault_cause = CASE_CHARGE_FAULT_DIE_TEMP;
		rc = -ERANGE;
	}
	if (!rc && manager->die_millicelsius >=
	    (standalone_auto_400(manager) ? AUTO_400_FAULT_MC :
	     AUTO_DIE_LIMIT_MC)) {
		manager->fault_cause = CASE_CHARGE_FAULT_DIE_TEMP;
		rc = -ERANGE;
	}
	/* This narrower software window (17..32 C) is in addition to the
	 * programmed hardware NTC and die-temperature stops. Compare decoded
	 * temperature so the policy follows the selected thermistor curve. */
	if (!rc && (manager->vbat_mv < RECOVERY_MIN_MV || manager->vbat_mv > 4250)) {
		manager->fault_cause = CASE_CHARGE_FAULT_VBAT;
		rc = -ERANGE;
	}
	if (!rc && (manager->ntc_status & 0x0f)) {
		manager->fault_cause = CASE_CHARGE_FAULT_NTC_STATUS;
		rc = -ERANGE;
	}
	if (!rc && (manager->ntc_millicelsius < CASE_CHARGE_MIN_NTC_MC ||
		    manager->ntc_millicelsius > CASE_CHARGE_RUN_MAX_NTC_MC)) {
		manager->fault_cause = CASE_CHARGE_FAULT_NTC_RAW;
		rc = -ERANGE;
	}
	/* Bit 6 is a recoverable die-temperature pause in standalone AUTO400;
	 * bit 7 (supplement) remains a fault. Other profiles retain their guards. */
	if (!rc && ((manager->charger_status & BIT(7)) ||
	    ((manager->charger_status & BIT(6)) && !standalone_auto_400(manager)))) {
		manager->fault_cause = CASE_CHARGE_FAULT_CHARGER_STATUS;
		rc = -EIO;
	}
	/* Safety guards above still win, but a valid COMPLETED sample must reach
	 * case_charge_step before thermal derating can re-enable the charger. */
	if (!rc && (manager->charger_status & BIT(1))) return 0;
	if (!rc && (manager->die_millicelsius >=
	    (standalone_auto_400(manager) ? AUTO_400_PAUSE_MC :
	     CONTROL_PAUSE_MC) ||
	    (standalone_auto_400(manager) && ((manager->die_status & BIT(0)) ||
	                                    (manager->charger_status & BIT(6)))))) {
		rc = disable_charger_preserve_boost(i2c, manager);
		if (!rc && manager->automatic_current) {
			manager->current_ma = 32;
			rc = program_charge_current(i2c, manager->current_ma);
		}
		if (!rc) {
			manager->state = CASE_CHARGE_THERMAL_PAUSE;
			manager->auto_raise_samples = 0;
			manager->thermal_integral = 0;
		}
	}
	if (!rc && manager->state == CASE_CHARGE_ACTIVE &&
	    manager->automatic_current && !manager->recovery_active) {
		uint16_t previous_current = manager->current_ma;
		uint16_t target = automatic_current_target(manager, now_ms);
		/* The headphone rail gets priority over Case charging. Input limiting
		 * immediately backs off one step, irrespective of a thermal up-request.
		 * At the lowest current pause only the charger, not the rail. */
		bool voltage_fresh = input_voltage_fresh(manager, now_ms);
		bool weak_input = (vbus & BIT(1)) ||
			(voltage_fresh && manager->input_vbus_mv < 4700);
		if (manager->boost_expected && weak_input) {
			manager->auto_raise_samples = 0;
			manager->thermal_integral = 0;
			manager->auto_gate = 'I';
			if (manager->current_ma <= 32) {
				rc = disable_charger_preserve_boost(i2c, manager);
				if (!rc) {
					manager->input_paused = true;
					manager->input_good_samples = 0;
					manager->next_input_resume_ms = now_ms + 1000;
					manager->state = CASE_CHARGE_THERMAL_PAUSE;
				}
				return rc;
			}
			uint16_t lower = next_lower_current(manager->current_ma);
			/* Supply pressure may tighten, never weaken, thermal derating. */
			if (target > lower) target = lower;
			manager->auto_target_ma = target;
		}
		uint16_t budget = manager->auto_limit_ma;
		if (manager->boost_expected &&
		    (!voltage_fresh || manager->input_vbus_mv < 4800)) {
			/* Missing/uncertain headroom must never justify an increase. */
			manager->auto_raise_samples = 0;
			if (!weak_input && target > manager->current_ma) {
				target = manager->current_ma;
				manager->auto_gate = 'V';
				manager->auto_target_ma = target;
			}
			if (!voltage_fresh && budget > 100) budget = 100;
		}
		if (target > budget) target = budget;
		if (manager->auto_target_ma > budget) manager->auto_target_ma = budget;

		if (target != manager->current_ma) {
			rc = change_active_current(i2c, manager, target);
			if (!rc && !manager->combined_mode &&
			    manager->auto_limit_ma == 200 &&
			    previous_current == 200 && target == 150) {
				manager->auto_settle_until_ms =
					now_ms + AUTO_200_SETTLE_MS;
				manager->auto_fast_rise_samples = 0;
			}
		}
	}
	if (rc && rc != -ENOLINK && manager->fault_cause == CASE_CHARGE_FAULT_NONE) {
		manager->fault_cause = CASE_CHARGE_FAULT_IO;
	}
	return rc;
}

static int thermal_pause_guard(const struct device *i2c,
			       struct case_charge_manager *manager, int64_t now_ms)
{
	uint8_t vbus = 0, reason = 0, sensor = 0;
	uint8_t ntc_msb = 0, temp_msb = 0, vbat_msb = 0, lsb = 0;
	uint8_t expected_mode = manager->boost_expected ? 0x08 : 0x09;
	uint8_t expected_level = manager->boost_expected ? BIT(2) : 0;
	int rc = expect(i2c, BCHGENABLESET, BIT(0), 0);

	manager->fault_cause = CASE_CHARGE_FAULT_NONE;
	if (!rc) rc = expect(i2c, GPIOMODE2, 0xff, expected_mode);
	if (!rc) rc = expect(i2c, GPIOSTATUS, BIT(2), expected_level);
	if (!rc) rc = read_reg(i2c, VBUSINSTATUS, &vbus);
	if (!rc) manager->vbus_status = vbus;
	if (!rc) rc = read_reg(i2c, BCHGERRREASON, &reason);
	if (!rc) rc = read_reg(i2c, BCHGERRSENSOR, &sensor);
	if (!rc) rc = read_reg(i2c, 0x0333, &manager->die_status);
	if (!rc) rc = read_reg(i2c, 0x0332, &manager->ntc_status);
	if (!rc) rc = read_reg(i2c, ADCRESULTNTCMSB, &ntc_msb);
	if (!rc) rc = read_reg(i2c, ADCRESULTTEMPMSB, &temp_msb);
	if (!rc) rc = read_reg(i2c, ADCRESULTVBATMSB, &vbat_msb);
	if (!rc) rc = read_reg(i2c, ADCRESULTLSBS, &lsb);
	if (!rc) {
		manager->ntc_raw = ((uint16_t)ntc_msb << 2) | ((lsb >> 2) & 3);
		manager->die_raw = ((uint16_t)temp_msb << 2) | ((lsb >> 4) & 3);
		manager->vbat_raw = ((uint16_t)vbat_msb << 2) | (lsb & 3);
		manager->vbat_mv = (5000U * manager->vbat_raw + 512U) / 1024U;
		manager->die_millicelsius = case_power_decode_die(manager->die_raw);
		uint32_t ntc_ohms;
		if (manager->vbat_raw == 0 || manager->vbat_raw >= 1023 ||
		    manager->die_raw == 0 || manager->die_raw >= 1023) {
			rc = -ERANGE;
		} else {
			rc = case_power_decode_ntc(manager->ntc_raw, &ntc_ohms,
					   &manager->ntc_millicelsius);
		}
	}
	if (!rc && (!(vbus & BIT(0)) || !(vbus & BIT(5)) ||
		    (vbus & (BIT(2) | BIT(3) | BIT(4))))) {
		rc = -ENOLINK;
	}
	if (!rc && (reason || sensor)) {
		manager->fault_cause = CASE_CHARGE_FAULT_PMIC;
		rc = -EIO;
	}
	if (!rc && (((manager->die_status & BIT(0)) &&
		    !standalone_auto_400(manager)) ||
		    manager->die_millicelsius >=
		    (standalone_auto_400(manager) ? AUTO_400_FAULT_MC :
		     AUTO_DIE_LIMIT_MC))) {
		manager->fault_cause = CASE_CHARGE_FAULT_DIE_TEMP;
		rc = -ERANGE;
	}
	if (!rc && (manager->ntc_status & 0x0f)) {
		manager->fault_cause = CASE_CHARGE_FAULT_NTC_STATUS;
		rc = -ERANGE;
	}
	if (!rc && (manager->ntc_millicelsius < CASE_CHARGE_MIN_NTC_MC ||
		    manager->ntc_millicelsius > CASE_CHARGE_RUN_MAX_NTC_MC)) {
		manager->fault_cause = CASE_CHARGE_FAULT_NTC_RAW;
		rc = -ERANGE;
	}
	if (!rc && (manager->vbat_mv < RECOVERY_MIN_MV || manager->vbat_mv > 4250)) {
		manager->fault_cause = CASE_CHARGE_FAULT_VBAT;
		rc = -ERANGE;
	}
	bool input_ready = !manager->input_paused;
	if (!rc && manager->input_paused && now_ms >= manager->next_input_resume_ms) {
		manager->next_input_resume_ms = now_ms + 1000;
		if ((vbus & BIT(1)) || !input_voltage_fresh(manager, now_ms) ||
		    manager->input_vbus_mv < 4800) manager->input_good_samples = 0;
		else if (manager->input_good_samples < 10) ++manager->input_good_samples;
		input_ready = manager->input_good_samples >= 10;
	}
	if (!rc && input_ready && manager->die_millicelsius <=
	    (standalone_auto_400(manager) ? AUTO_400_RESUME_MC :
	     CONTROL_RESUME_MC) &&
	    (!(manager->die_status & BIT(0)) ||
	     !standalone_auto_400(manager)) &&
	    manager->ntc_millicelsius >= CASE_CHARGE_MIN_NTC_MC &&
	    manager->ntc_millicelsius <= CASE_CHARGE_START_MAX_NTC_MC) {
		manager->previous_die_millicelsius = manager->die_millicelsius;
		manager->die_slope_millicelsius = 0;
		manager->thermal_integral = 0;
		if (manager->input_paused) manager->current_ma = 32;
		rc = resume_charger_preserve_boost(i2c, manager);
		if (!rc) manager->input_paused = false;
	}
	if (rc && rc != -ENOLINK && manager->fault_cause == CASE_CHARGE_FAULT_NONE) {
		manager->fault_cause = CASE_CHARGE_FAULT_IO;
	}
	return rc;
}

static void set_fault(const struct device *i2c,
		      struct case_charge_manager *manager, int error)
{
	int off_rc = force_off(i2c);

	manager->state = CASE_CHARGE_FAULT;
	manager->error = off_rc ? off_rc : error;
	if (off_rc || manager->fault_cause == CASE_CHARGE_FAULT_NONE) {
		manager->fault_cause = CASE_CHARGE_FAULT_IO;
	}
	manager->start_requested = false;
	manager->boost_expected = false;
	manager->combined_mode = false;
	manager->valid_samples = 0;
	manager->recovery_active = false;
	manager->probe_paused = false;
	manager->input_paused = false;
}

int case_charge_init(const struct device *i2c, struct case_charge_manager *manager)
{
	if (!i2c || !manager) return -EINVAL;
	memset(manager, 0, sizeof(*manager));
	manager->current_ma = DEFAULT_CHARGE_CURRENT_MA;
	manager->auto_limit_ma = DEFAULT_AUTO_LIMIT_MA;
	manager->automatic_current = true;
	manager->state = CASE_CHARGE_WAIT_COMMAND;
	int rc = force_off(i2c);
	/* Establish the ADC prerequisites before main's first measurement.
	 * Never depend on an earlier firmware/charge session having set NTC R. */
	if (!rc) rc = write_reg(i2c, ADCCONFIG, 0);
	if (!rc) rc = write_reg(i2c, ADCNTCRSEL, 1);
	if (!rc) rc = expect(i2c, ADCCONFIG, 0x03, 0);
	if (!rc) rc = expect(i2c, ADCNTCRSEL, 0x03, 1);
	if (rc) set_fault(i2c, manager, rc);
	return rc;
}

int case_charge_set_current(struct case_charge_manager *manager,
			    uint16_t current_ma)
{
	if (!manager) return -EINVAL;
	if (manager->state == CASE_CHARGE_ACTIVE ||
	    manager->state == CASE_CHARGE_THERMAL_PAUSE ||
	    manager->start_requested) {
		return -EBUSY;
	}
	if (!current_supported(current_ma)) return -EINVAL;
	manager->current_ma = current_ma;
	manager->automatic_current = false;
	return 0;
}

int case_charge_set_automatic(struct case_charge_manager *manager, bool enabled)
{
	if (!manager) return -EINVAL;
	if (manager->state == CASE_CHARGE_ACTIVE ||
	    manager->state == CASE_CHARGE_THERMAL_PAUSE ||
	    manager->start_requested) {
		return -EBUSY;
	}
	manager->automatic_current = enabled;
	if (enabled) {
		manager->current_ma = DEFAULT_CHARGE_CURRENT_MA <
			manager->auto_limit_ma ? DEFAULT_CHARGE_CURRENT_MA :
			manager->auto_limit_ma;
	}
	manager->auto_raise_samples = 0;
	manager->auto_fast_rise_samples = 0;
	manager->auto_settle_until_ms = 0;
	manager->auto_settle_die_millicelsius = 0;
	manager->auto_requested_ma = 0;
	manager->auto_target_ma = 0;
	manager->auto_gate = '-';
	return 0;
}

int case_charge_set_auto_limit(struct case_charge_manager *manager,
			       uint16_t limit_ma)
{
	if (!manager) return -EINVAL;
	if (manager->state == CASE_CHARGE_ACTIVE ||
	    manager->state == CASE_CHARGE_THERMAL_PAUSE ||
	    manager->start_requested) return -EBUSY;
	if (!current_supported(limit_ma) || limit_ma < 100) return -EINVAL;
	manager->auto_limit_ma = limit_ma;
	if (manager->automatic_current && manager->current_ma > limit_ma) {
		manager->current_ma = limit_ma;
	}
	return 0;
}

uint16_t case_charge_get_auto_limit(const struct case_charge_manager *manager)
{
	return manager ? manager->auto_limit_ma : 0;
}

int case_charge_set_combined_mode(struct case_charge_manager *manager,
				  bool enabled)
{
	if (!manager) return -EINVAL;
	if (manager->state == CASE_CHARGE_ACTIVE ||
	    manager->state == CASE_CHARGE_THERMAL_PAUSE ||
	    manager->start_requested) return -EBUSY;
	manager->combined_mode = enabled;
	return 0;
}

uint16_t case_charge_get_current(const struct case_charge_manager *manager)
{
	return manager ? manager->current_ma : 0;
}

bool case_charge_is_automatic(const struct case_charge_manager *manager)
{
	return manager && manager->automatic_current;
}

int case_charge_set_boost_expected(struct case_charge_manager *manager,
				   bool expected)
{
	if (!manager) return -EINVAL;
	if (expected && manager->state != CASE_CHARGE_ACTIVE) return -EBUSY;
	manager->boost_expected = expected;
	/* Once the rail is switched, its expectation is authoritative. A stale
	 * combined request must not retain the 100 mA budget after Boost is off
	 * (notably DEBUG ON). prepare_boost reserves the budget before enabling
	 * the rail; disabling it releases the budget without bypassing ramping. */
	manager->combined_mode = expected;
	return 0;
}

int case_charge_prepare_boost(const struct device *i2c,
			     struct case_charge_manager *manager)
{
	if (!manager || manager->recovery_active) return -EBUSY;
	uint16_t budget = case_charge_budget_ma(true);
	if (case_charge_is_active(manager) && manager->current_ma > budget) {
		int rc = change_active_current(i2c, manager, budget);
		if (rc) return rc;
	}
	return case_charge_set_boost_expected(manager, true);
}

int case_charge_command(const struct device *i2c,
			struct case_charge_manager *manager,
			enum case_charge_command command)
{
	if (!i2c || !manager) return -EINVAL;
	if (command == CASE_CHARGE_COMMAND_NONE) return 0;

	if (command == CASE_CHARGE_COMMAND_STOP) {
		int rc = force_off(i2c);
		manager->boost_expected = false;
		manager->combined_mode = false;
		manager->start_requested = false;
		manager->valid_samples = 0;
		manager->recovery_active = false;
		manager->probe_paused = false;
		manager->input_paused = false;
		manager->state = rc ? CASE_CHARGE_FAULT : CASE_CHARGE_STOPPED;
		manager->error = rc;
		return rc;
	}
	if (command != CASE_CHARGE_COMMAND_START) return -EINVAL;
	if (manager->state == CASE_CHARGE_ACTIVE) return 0;
	/* A fault must be explicitly acknowledged with STOP before another START.
	 * This prevents VBUS reconnection from silently restarting a failed test. */
	if (manager->state == CASE_CHARGE_FAULT) return -EPERM;

	int rc = force_off(i2c);
	if (rc) {
		set_fault(i2c, manager, rc);
		return rc;
	}
	manager->start_requested = true;
	manager->input_paused = false;
	manager->valid_samples = 0;
	manager->absent_samples = 0;
	manager->charger_status = 0;
	manager->vbus_status = 0;
	manager->ntc_status = 0;
	manager->die_status = 0;
	manager->auto_raise_samples = 0;
	manager->auto_fast_rise_samples = 0;
	manager->auto_settle_until_ms = 0;
	manager->auto_settle_die_millicelsius = 0;
	manager->auto_requested_ma = 0;
	manager->auto_target_ma = 0;
	manager->auto_gate = '-';
	manager->recovery_active = false;
	manager->recovery_good_samples = 0;
	manager->previous_die_millicelsius = 0;
	manager->die_slope_millicelsius = 0;
	manager->thermal_integral = 0;
	manager->fault_cause = CASE_CHARGE_FAULT_NONE;
	manager->error = 0;
	manager->state = CASE_CHARGE_WAIT_VBUS;
	return 0;
}

int case_charge_step(const struct device *i2c, struct case_charge_manager *manager,
		     const struct case_power_telemetry *power, int64_t now_ms)
{
	if (!i2c || !manager) return -EINVAL;
	if (manager->probe_paused) return -EBUSY;
	if (manager->recovery_active &&
	    (manager->state == CASE_CHARGE_ACTIVE ||
	     manager->state == CASE_CHARGE_THERMAL_PAUSE) &&
	    now_ms - manager->recovery_started_ms >= RECOVERY_TIMEOUT_MS) {
		manager->fault_cause = CASE_CHARGE_FAULT_RECOVERY;
		set_fault(i2c, manager, -ETIMEDOUT);
		return manager->error;
	}

	/* Bound the complete active/thermal-pause session. Never resume the
	 * charger after its deadline, even briefly for one supervisor iteration. */
	if ((manager->state == CASE_CHARGE_ACTIVE ||
	     manager->state == CASE_CHARGE_THERMAL_PAUSE) &&
	    now_ms >= manager->deadline_ms) {
		manager->fault_cause = CASE_CHARGE_FAULT_TIMEOUT;
		set_fault(i2c, manager, -ETIMEDOUT);
		return manager->error;
	}

	int source_rc = case_charge_update_usb(i2c, manager, now_ms);
	if (source_rc) {
		set_fault(i2c, manager, source_rc);
		return manager->error;
	}
	if (manager->state == CASE_CHARGE_THERMAL_PAUSE) {
		int rc = thermal_pause_guard(i2c, manager, now_ms);
		if (rc == -ENOLINK) {
			int off_rc = force_off(i2c);
			manager->boost_expected = false;
			manager->state = CASE_CHARGE_WAIT_VBUS;
			manager->valid_samples = 0;
			manager->input_paused = false;
			manager->error = off_rc;
			return off_rc;
		}
		if (rc) {
			set_fault(i2c, manager, rc);
			return rc;
		}
		return 0;
	}

	if (manager->state == CASE_CHARGE_ACTIVE) {
		int rc = active_guard(i2c, manager, now_ms);
		/* Removing a healthy VBUS source is an expected pause, not a latched
		 * hardware fault. Keep the user's START request and qualify all safety
		 * inputs again before automatically resuming on reconnection. */
		if (rc == -ENOLINK) {
			int off_rc = force_off(i2c);
			manager->boost_expected = false;
			if (off_rc) {
				set_fault(i2c, manager, off_rc);
				return off_rc;
			}
			manager->state = CASE_CHARGE_WAIT_VBUS;
			manager->error = 0;
			manager->valid_samples = 0;
			return 0;
		}
		if (rc) {
			set_fault(i2c, manager, rc);
			return rc;
		}
		if (manager->state == CASE_CHARGE_THERMAL_PAUSE) return 0;
		if (manager->charger_status & BIT(1)) {
			if (manager->recovery_active) {
				manager->fault_cause = CASE_CHARGE_FAULT_RECOVERY;
				set_fault(i2c, manager, -EIO);
				return manager->error;
			}
			/* Complete only Case charging; keep a supervised combined rail. */
			rc = manager->boost_expected ?
				disable_charger_preserve_boost(i2c, manager) : force_off(i2c);
			manager->boost_expected = false;
			manager->start_requested = false;
			manager->state = rc ? CASE_CHARGE_FAULT : CASE_CHARGE_FULL;
			manager->error = rc;
			return rc;
		}
		if (manager->recovery_active) {
			if (manager->vbat_mv < RECOVERY_MIN_MV ||
			    (now_ms - manager->recovery_started_ms >= RECOVERY_PROGRESS_MS &&
			     manager->vbat_mv < manager->recovery_start_mv +
				RECOVERY_PROGRESS_MV)) {
				manager->fault_cause = CASE_CHARGE_FAULT_RECOVERY;
				set_fault(i2c, manager, -ERANGE);
				return manager->error;
			}
			if (manager->vbat_mv >= RECOVERY_EXIT_MV) {
				if (++manager->recovery_good_samples >=
				    RECOVERY_EXIT_SAMPLES) {
					uint16_t next_ma = automatic_start_current(manager);
					rc = change_active_current(i2c, manager, next_ma);
					if (rc) {
						set_fault(i2c, manager, rc);
						return rc;
					}
					manager->recovery_active = false;
					manager->auto_gate = '-';
				}
			} else {
				manager->recovery_good_samples = 0;
			}
		}
		return 0;
	}
	if (!manager->start_requested) return 0;

	uint8_t vbus = 0;
	int read_rc = read_reg(i2c, VBUSINSTATUS, &vbus);
	bool present = !read_rc && (vbus & BIT(0));
	if (read_rc || !present) {
		manager->valid_samples = 0;
		manager->state = CASE_CHARGE_WAIT_VBUS;
		return read_rc;
	}
	if (power && power->vbat_mv > 4150) {
		manager->start_requested = false;
		/* A high voltage before charging is not a PMIC charge-complete event. */
		manager->state = CASE_CHARGE_BLOCKED_HIGH_VBAT;
		return 0;
	}
	if (power && power->vbat_mv <
	    (manager->automatic_current && !manager->combined_mode ?
	     RECOVERY_MIN_MV : 3300U)) {
		manager->start_requested = false;
		manager->state = CASE_CHARGE_BLOCKED_LOW_VBAT;
		return 0;
	}

	if (!preflight_valid(manager, power)) {
		manager->valid_samples = 0;
		manager->state = CASE_CHARGE_QUALIFYING;
		return 0;
	}
	manager->state = CASE_CHARGE_QUALIFYING;
	if (++manager->valid_samples < REQUIRED_SAMPLES) return 0;

	if (manager->automatic_current) {
		manager->vbat_mv = power->vbat_mv;
		manager->ntc_millicelsius = power->ntc_millicelsius;
		manager->die_millicelsius = power->die_millicelsius;
		manager->current_ma = automatic_start_current(manager);
		manager->previous_die_millicelsius = power->die_millicelsius;
		manager->die_slope_millicelsius = 0;
		manager->thermal_integral = 0;
		manager->auto_fast_rise_samples = 0;
		manager->auto_settle_until_ms = 0;
		manager->auto_settle_die_millicelsius = 0;
		manager->auto_requested_ma = 0;
		manager->auto_target_ma = 0;
		manager->auto_gate = '-';
	}
	uint16_t budget = case_charge_budget_ma(manager->combined_mode ||
		manager->boost_expected);
	if (manager->current_ma > budget) manager->current_ma = budget;
	int rc = configure_and_enable(i2c, manager->current_ma);
	if (rc) {
		set_fault(i2c, manager, rc);
		return rc;
	}
	manager->state = CASE_CHARGE_ACTIVE;
	manager->started_ms = now_ms;
	manager->recovery_active = manager->automatic_current &&
		!manager->combined_mode && power->vbat_mv < RECOVERY_EXIT_MV;
	manager->recovery_good_samples = 0;
	manager->recovery_start_mv = power->vbat_mv;
	manager->recovery_started_ms = now_ms;
	if (manager->recovery_active) manager->auto_gate = 'L';
	manager->deadline_ms = now_ms + CHARGE_FAILSAFE_MS;
	manager->valid_samples = 0;
	return 0;
}

int case_charge_probe_pause(const struct device *i2c,
	struct case_charge_manager *manager, int64_t now_ms)
{
	if (!i2c || !manager || manager->probe_paused || manager->recovery_active)
		return -EBUSY;
	if (manager->state == CASE_CHARGE_ACTIVE) {
		/* Observe COMPLETE and all guards before disabling the charger. */
		int rc = case_charge_step(i2c, manager, NULL, now_ms);
		if (rc) return rc;
	}
	if (manager->state != CASE_CHARGE_ACTIVE &&
	    manager->state != CASE_CHARGE_FULL &&
	    manager->state != CASE_CHARGE_STOPPED &&
	    manager->state != CASE_CHARGE_BLOCKED_HIGH_VBAT) return -EBUSY;
	/* Physical GPIO is checked by the probe owner. FULL clears the manager's
	 * old boost expectation while the product may still own a powered rail. */
	int rc = write_reg(i2c, BCHGENABLECLR, 1);
	if (!rc) rc = expect(i2c, BCHGENABLESET, BIT(0), 0);
	if (!rc) rc = write_reg(i2c, ADCAUTOTIMCONF, 0);
	if (!rc) rc = write_reg(i2c, TASKAUTOTIMUPDATE, 1);
	if (!rc) rc = expect(i2c, ADCAUTOTIMCONF, 0xff, 0);
	if (rc) set_fault(i2c, manager, rc);
	else manager->probe_paused = true;
	return rc;
}

int case_charge_probe_resume(const struct device *i2c,
	struct case_charge_manager *manager, int64_t now_ms, bool boost_on,
	bool usb_present, bool resume_allowed)
{
	if (!i2c || !manager) return -EINVAL;
	if (!manager->probe_paused) return 0;
	manager->probe_paused = false;
	manager->boost_expected = boost_on;
	if (manager->state != CASE_CHARGE_ACTIVE) return 0; /* FULL stays FULL. */
	if (now_ms >= manager->deadline_ms) {
		manager->fault_cause = CASE_CHARGE_FAULT_TIMEOUT;
		set_fault(i2c, manager, -ETIMEDOUT);
		return manager->error;
	}
	if (!resume_allowed) {
		manager->state = CASE_CHARGE_STOPPED;
		manager->start_requested = false;
		return 0;
	}
	if (!usb_present) {
		manager->state = CASE_CHARGE_WAIT_VBUS;
		manager->valid_samples = 0;
		manager->input_paused = false;
		return 0;
	}
	/* A fresh, guarded thermal-resume path reads PMIC flags and ADC before
	 * any enable. Never restore a stale integrator or reset the deadline. */
	manager->combined_mode = boost_on;
	if (manager->automatic_current)
		manager->current_ma = boost_on ? 100 : 150;
	manager->state = CASE_CHARGE_THERMAL_PAUSE;
	manager->thermal_integral = 0;
	manager->auto_raise_samples = 0;
	int rc = write_reg(i2c, ADCAUTOTIMCONF, 0x0d);
	if (!rc) rc = write_reg(i2c, TASKAUTOTIMUPDATE, 1);
	if (!rc) rc = thermal_pause_guard(i2c, manager, now_ms);
	if (rc) set_fault(i2c, manager, rc);
	return rc;
}

bool case_charge_is_active(const struct case_charge_manager *manager)
{
	return manager && manager->state == CASE_CHARGE_ACTIVE && !manager->probe_paused;
}

void case_charge_format_status(const struct case_charge_manager *manager,
			       int64_t now_ms, char *text, unsigned int size)
{
	if (!manager || !text || !size) return;
	if (manager->probe_paused) {
		snprintf(text, size, "PAUSED:USB_LOAD_PROBE");
		return;
	}
	switch (manager->state) {
	case CASE_CHARGE_WAIT_COMMAND:
		snprintf(text, size, "READY:WRITE_START"); break;
	case CASE_CHARGE_WAIT_VBUS:
		snprintf(text, size, "ARMED:WAIT_VBUS"); break;
	case CASE_CHARGE_QUALIFYING:
		snprintf(text, size, "CHECK:%u/3", manager->valid_samples); break;
	case CASE_CHARGE_ACTIVE: {
		int64_t elapsed = now_ms > manager->started_ms ?
			(now_ms - manager->started_ms) / 1000 : 0;
		if (manager->automatic_current) {
			snprintf(text, size,
				 "CHARGING:%llds,I=A%u/%u,T=%ld,dT=%ld,R=%u,S=%02x,V=%02x,Q=%u/%u,G=%c,J=%ld",
				 (long long)elapsed, manager->current_ma, manager->auto_limit_ma,
				 (long)(manager->die_millicelsius / 1000),
				 (long)manager->die_slope_millicelsius,
				 manager->auto_raise_samples, manager->charger_status,
				 manager->vbus_status, manager->auto_requested_ma,
				 manager->auto_target_ma, manager->auto_gate,
				 (long)(manager->thermal_integral / 1000));
		} else {
			snprintf(text, size,
				 "CHARGING:%llds,I=%u/%u,T=%ld,dT=%ld,R=%u,S=%02x,V=%02x",
				 (long long)elapsed, manager->current_ma, manager->auto_limit_ma,
				 (long)(manager->die_millicelsius / 1000),
				 (long)manager->die_slope_millicelsius,
				 manager->auto_raise_samples, manager->charger_status,
				 manager->vbus_status);
		}
		break;
	}
	case CASE_CHARGE_THERMAL_PAUSE:
		if (manager->input_paused) {
			snprintf(text, size, "PAUSE:INPUT,I=%u,USB=%u,CC=%02x,GOOD=%u/10",
				manager->current_ma, manager->usb_input_limit_ma,
				manager->usb_cc_status, manager->input_good_samples);
			break;
		}
		snprintf(text, size, "PAUSED:THERMAL:%ldC,I=%u,V=%02x",
			 (long)(manager->die_millicelsius / 1000),
			 manager->current_ma, manager->vbus_status); break;
	case CASE_CHARGE_STOPPED:
		snprintf(text, size, "STOPPED:WRITE_START"); break;
	case CASE_CHARGE_FULL:
		snprintf(text, size, "FULL:AUTO_OFF"); break;
	case CASE_CHARGE_BLOCKED_HIGH_VBAT:
		snprintf(text, size, "BLOCKED:VBAT_HIGH"); break;
	case CASE_CHARGE_BLOCKED_LOW_VBAT:
		snprintf(text, size, "BLOCKED:VBAT_LOW"); break;
	default: {
		static const char *const cause[] = {
			"NONE", "IO", "ENABLE", "BOOST", "PMIC", "DIE_TEMP",
			"NTC_STATUS", "NTC_RAW", "CHG_STATUS", "TIMEOUT",
			"RECOVERY"
		};
		unsigned int index = manager->fault_cause < ARRAY_SIZE(cause) ?
			manager->fault_cause : CASE_CHARGE_FAULT_IO;
		snprintf(text, size, "FAULT:%s:%d:R%u,T%u,N%02x,D%02x,V%02x",
			 cause[index], manager->error, manager->ntc_raw,
			 manager->die_raw, manager->ntc_status, manager->die_status,
			 manager->vbus_status);
		break;
	}
	}
}
