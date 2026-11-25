#ifndef CASE_CHARGE_MANAGER_H
#define CASE_CHARGE_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

struct device;
struct case_power_telemetry;

enum case_charge_state {
	CASE_CHARGE_WAIT_COMMAND,
	CASE_CHARGE_WAIT_VBUS,
	CASE_CHARGE_QUALIFYING,
	CASE_CHARGE_ACTIVE,
	CASE_CHARGE_THERMAL_PAUSE,
	CASE_CHARGE_STOPPED,
	CASE_CHARGE_FULL,
	CASE_CHARGE_BLOCKED_HIGH_VBAT,
	CASE_CHARGE_BLOCKED_LOW_VBAT,
	CASE_CHARGE_FAULT,
};

enum case_charge_command {
	CASE_CHARGE_COMMAND_NONE,
	CASE_CHARGE_COMMAND_START,
	CASE_CHARGE_COMMAND_STOP,
};

enum case_charge_fault_cause {
	CASE_CHARGE_FAULT_NONE,
	CASE_CHARGE_FAULT_IO,
	CASE_CHARGE_FAULT_ENABLE,
	CASE_CHARGE_FAULT_BOOST_SAFETY,
	CASE_CHARGE_FAULT_PMIC,
	CASE_CHARGE_FAULT_DIE_TEMP,
	CASE_CHARGE_FAULT_NTC_STATUS,
	CASE_CHARGE_FAULT_NTC_RAW,
	CASE_CHARGE_FAULT_CHARGER_STATUS,
	CASE_CHARGE_FAULT_TIMEOUT,
	CASE_CHARGE_FAULT_RECOVERY,
	CASE_CHARGE_FAULT_VBAT,
};

struct case_charge_manager {
	enum case_charge_state state;
	uint8_t valid_samples;
	uint8_t absent_samples;
	uint8_t charger_status;
	uint8_t vbus_status;
	uint8_t ntc_status;
	uint16_t ntc_raw;
	uint8_t die_status;
	uint16_t die_raw;
	uint16_t vbat_raw;
	uint16_t vbat_mv;
	int32_t ntc_millicelsius;
	int32_t die_millicelsius;
	enum case_charge_fault_cause fault_cause;
	int error;
	uint16_t current_ma;
	uint16_t auto_limit_ma;
	bool automatic_current;
	uint8_t auto_raise_samples;
	uint8_t auto_fast_rise_samples;
	uint16_t auto_requested_ma;
	uint16_t auto_target_ma;
	char auto_gate;
	int64_t auto_settle_until_ms;
	int32_t auto_settle_die_millicelsius;
	int32_t previous_die_millicelsius;
	int32_t die_slope_millicelsius;
	int32_t thermal_integral;
	bool combined_mode;
	bool boost_expected;
	bool start_requested;
	bool recovery_active;
	bool probe_paused;
	bool input_paused;
	uint8_t usb_cc_status;
	uint8_t usb_high_samples;
	uint8_t input_good_samples;
	uint16_t usb_input_limit_ma;
	int64_t next_usb_poll_ms;
	int64_t next_input_resume_ms;
	bool input_adc_pending;
	bool input_voltage_valid;
	uint16_t input_vbus_mv;
	int64_t input_adc_started_ms;
	int64_t input_voltage_ms;
	uint8_t recovery_good_samples;
	uint16_t recovery_start_mv;
	int64_t recovery_started_ms;
	int64_t started_ms;
	int64_t deadline_ms;
};

/* Lab version 0.3.16 starts and stops a guarded fixed 32..400 mA or adaptive
 * temperature-controlled 32..400 mA / 4.20 V charger
 * on BLE commands. Normal VBUS removal pauses and safely resumes an armed session;
 * actual sensor/PMIC/timeout faults require STOP acknowledgement before START.
 * Hardware end-of-charge and an eight-hour failsafe remain active. BOOST_EN is
 * never enabled here. */
int case_charge_init(const struct device *i2c, struct case_charge_manager *manager);
int case_charge_command(const struct device *i2c,
			struct case_charge_manager *manager,
			enum case_charge_command command);
int case_charge_set_current(struct case_charge_manager *manager,
			    uint16_t current_ma);
int case_charge_set_automatic(struct case_charge_manager *manager, bool enabled);
int case_charge_set_auto_limit(struct case_charge_manager *manager,
			       uint16_t limit_ma);
uint16_t case_charge_get_auto_limit(const struct case_charge_manager *manager);
int case_charge_set_combined_mode(struct case_charge_manager *manager,
				  bool enabled);
uint16_t case_charge_get_current(const struct case_charge_manager *manager);
bool case_charge_is_automatic(const struct case_charge_manager *manager);
int case_charge_set_boost_expected(struct case_charge_manager *manager,
				   bool expected);
/* Reduce the live charge current BEFORE connecting an unknown USB load. */
int case_charge_prepare_boost(const struct device *i2c,
			     struct case_charge_manager *manager);
int case_charge_step(const struct device *i2c, struct case_charge_manager *manager,
		     const struct case_power_telemetry *power, int64_t now_ms);
/* Poll CC outside the exclusive probe, including FULL/headphone-only states. */
int case_charge_update_usb(const struct device *i2c,
	struct case_charge_manager *manager, int64_t now_ms);
/* Exclusive USB load probe: pause without replacing the session/deadline.
 * Caller restores USB first; normal supervisor must not run during this lease. */
int case_charge_probe_pause(const struct device *i2c,
	struct case_charge_manager *manager, int64_t now_ms);
int case_charge_probe_resume(const struct device *i2c,
	struct case_charge_manager *manager, int64_t now_ms, bool boost_on,
	bool usb_present, bool resume_allowed);
bool case_charge_is_active(const struct case_charge_manager *manager);
void case_charge_format_status(const struct case_charge_manager *manager,
			       int64_t now_ms, char *text, unsigned int size);

#endif
