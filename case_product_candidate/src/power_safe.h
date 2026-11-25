#ifndef CASE_POWER_SAFE_H
#define CASE_POWER_SAFE_H

#include <stdbool.h>

struct device;

int case_power_force_safe(const struct device *i2c);
int case_power_verify_safe(const struct device *i2c);
int case_power_set_boost(const struct device *i2c, bool enabled);
int case_power_verify_boost(const struct device *i2c, bool enabled);
/* Cuts VSYS only after charger/boost OFF and two VBUS-absent checks. USB-C wakes it. */
int case_power_enter_ship(const struct device *i2c);

#endif
