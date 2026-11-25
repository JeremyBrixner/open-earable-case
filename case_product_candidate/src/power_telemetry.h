#ifndef CASE_POWER_TELEMETRY_H
#define CASE_POWER_TELEMETRY_H

#include <stdbool.h>
#include <stdint.h>

struct device;

struct case_power_telemetry {
	uint32_t vbat_mv;
	uint32_t vsys_mv;
	uint32_t vbus_mv;
	uint32_t ntc_ohms;
	int32_t ntc_millicelsius;
	int32_t die_millicelsius;
	uint16_t ntc_raw;
	uint16_t die_raw;
	bool vbus_present;
};

struct case_battery_current_sample {
	uint32_t vbat_mv;
	uint16_t ibat_raw;
	uint8_t ibat_status;
	uint16_t ibat_ma;
};

/* Performs read-only register access plus single-shot ADC task/event writes.
 * Charging and BOOST_EN must already be confirmed OFF. */
int case_power_telemetry_sample(const struct device *i2c,
				struct case_power_telemetry *result);
/* Same single-shot measurements while the external TPS61023 boost is ON.
 * Requires the charger and PMIC automatic ADC to be OFF and GPIO2 confirmed
 * HIGH. Used by supervised and experimental automatic standalone boost. */
int case_power_boost_telemetry_sample(const struct device *i2c,
				      struct case_power_telemetry *result);
/* Supervisor after charge completion: choose guards for the actual output. */
int case_power_output_telemetry_sample(const struct device *i2c,
	struct case_power_telemetry *result, bool boost_on);
/* Measurement configuration only; does not alter charger or discharge limit. */
int case_power_enable_battery_current_monitor(const struct device *i2c);
/* Battery-only current from the nPM1300, not an individual earbud current.
 * Returns an invalid sample rather than guessing a range or current mode. */
int case_power_battery_discharge_sample(const struct device *i2c,
					struct case_battery_current_sample *result);
int case_power_decode_ntc(uint16_t code, uint32_t *ohms,
			  int32_t *millicelsius);
int32_t case_power_decode_die(uint16_t code);
/* Diagnostic only: trigger a fresh VBAT+IBAT pair while charging. The caller
 * must not use a failed or invalid reading to change the charge safety state. */
int case_power_battery_current_sample(const struct device *i2c,
				      uint16_t programmed_current_ma,
				      struct case_battery_current_sample *result);

#endif
