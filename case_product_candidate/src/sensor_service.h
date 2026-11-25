#ifndef CASE_SENSOR_SERVICE_H
#define CASE_SENSOR_SERVICE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct case_power_telemetry;
struct case_battery_current_sample;

int case_sensors_init(void);
int case_sensors_sample(void);
int case_sensors_set_live(bool live);
int case_sensors_set_sleep(bool sleep);
bool case_sensors_hall_wake_ready(void);
unsigned int case_sensors_take_motion(void);
int case_sensors_sample_hall(void);
int case_sensors_hall_level(void);
int case_sensors_extra_enable(void);
void case_sensors_extra_disable(void);
bool case_sensors_extra_is_enabled(void);
int case_sensors_sample_extra(void);
void case_sensor_service_set_power(const struct case_power_telemetry *power);
void case_sensor_service_set_charge_thermal(uint16_t ntc_raw, uint16_t die_raw,
					    uint8_t ntc_status,
					    uint8_t die_status);
void case_sensor_service_set_power_error(int error);
void case_sensor_service_set_battery_current(
	const struct case_battery_current_sample *sample, int error);
void case_sensor_service_set_fuel_gauge(bool valid, uint16_t soc_deci_percent);
void case_sensor_service_set_debug(bool enabled);
void case_sensor_service_set_sensor_mode(bool enabled);
void case_sensor_service_set_product_status(const char *status);
void case_sensor_service_set_charge_status(const char *status);
void case_sensor_service_set_control_status(const char *status);
void case_sensor_service_set_command_result(const char *status);
void case_sensor_service_set_command_reply(const char *status);
void case_sensor_service_set_history(const char *status);
void case_sensor_service_set_events(const char *status);
void case_sensor_service_set_diagnostics(const char *status);
bool case_sensor_service_take_command(char *command, size_t size);

#endif
