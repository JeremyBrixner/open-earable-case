#include <errno.h>
#include <stdint.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "power_safe.h"

#define NPM1300_ADDR 0x6b
#define BCHGENABLECLR 0x0305
#define BCHGENABLESET 0x0304
#define GPIOMODE2     0x0602
#define GPIOPUEN2     0x060c
#define GPIOPDEN2     0x0611
#define GPIOOD2       0x0616
#define GPIOSTATUS    0x061e
#define VBUSINSTATUS  0x0207
#define SHPHLDSTATUS  0x0b05
#define SHPHLDCONFIG  0x0b04
#define SHPHLDCFGSTROBE 0x0b01
#define TASKENTERSHIPMODE 0x0b02

static int write_reg(const struct device *i2c, uint16_t reg, uint8_t value)
{
	const uint8_t data[] = {reg >> 8, reg & 0xff, value};
	return i2c_write(i2c, data, sizeof(data), NPM1300_ADDR);
}

static int read_reg(const struct device *i2c, uint16_t reg, uint8_t *value)
{
	const uint8_t address[] = {reg >> 8, reg & 0xff};
	return i2c_write_read(i2c, NPM1300_ADDR, address, sizeof(address), value, 1);
}

int case_power_verify_safe(const struct device *i2c)
{
	uint8_t mode;
	uint8_t pins;
	uint8_t charger;

	if (read_reg(i2c, GPIOMODE2, &mode) || read_reg(i2c, GPIOSTATUS, &pins) ||
	    read_reg(i2c, BCHGENABLESET, &charger)) {
		return -EIO;
	}

	/* GPIO2 drives TPS61023 EN. Mode 9 is output-low; status bit 2 must be low. */
	return (mode == 0x09 && !(pins & BIT(2)) && !(charger & BIT(0))) ? 0 : -EPERM;
}

int case_power_verify_boost(const struct device *i2c, bool enabled)
{
	uint8_t mode;
	uint8_t pins;
	uint8_t expected_mode = enabled ? 0x08 : 0x09;

	if (read_reg(i2c, GPIOMODE2, &mode) || read_reg(i2c, GPIOSTATUS, &pins)) {
		return -EIO;
	}
	return (mode == expected_mode && !!(pins & BIT(2)) == enabled) ? 0 : -EPERM;
}

int case_power_set_boost(const struct device *i2c, bool enabled)
{
	if (!i2c) return -EINVAL;
	for (unsigned int attempt = 0; attempt < 3; ++attempt) {
		int rc = write_reg(i2c, GPIOMODE2, enabled ? 0x08 : 0x09);
		if (!rc && !case_power_verify_boost(i2c, enabled)) return 0;
		k_sleep(K_MSEC(10));
	}
	return -EIO;
}

int case_power_force_safe(const struct device *i2c)
{
	for (unsigned int attempt = 0; attempt < 3; ++attempt) {
		int rc = write_reg(i2c, BCHGENABLECLR, 0x01);
		rc |= write_reg(i2c, GPIOMODE2, 0x09);
		rc |= write_reg(i2c, GPIOPUEN2, 0x00);
		rc |= write_reg(i2c, GPIOPDEN2, 0x00);
		rc |= write_reg(i2c, GPIOOD2, 0x00);
		/* A CPU reset does not reset the PMIC. Release any interrupted USB
		 * measurement lease only AFTER charger/Boost have been disabled. */
		rc |= write_reg(i2c, 0x0203, 0);
		uint8_t suspend = 1;
		if (!rc) rc = read_reg(i2c, 0x0203, &suspend);
		if (!rc && suspend) rc = -EIO;
		if (!rc && !case_power_verify_safe(i2c)) {
			return 0;
		}
		k_sleep(K_MSEC(10));
	}

	return -EIO;
}

int case_power_enter_ship(const struct device *i2c)
{
	uint8_t vbus, shphld;
	int rc;

	if (!i2c) return -EINVAL;
	/* Never use ship as a way to turn off an active charger or boost. */
	rc = case_power_force_safe(i2c);
	if (rc) return rc;
	for (unsigned int check = 0; check < 2; ++check) {
		rc = read_reg(i2c, VBUSINSTATUS, &vbus);
		if (rc) return rc;
		if (vbus & BIT(0)) return -EBUSY;
		if (!check) k_sleep(K_MSEC(100));
	}
	rc = read_reg(i2c, SHPHLDSTATUS, &shphld);
	if (rc) return rc;
	/* A held-low SHPHLD could cause an immediate wake-up loop. */
	if (!(shphld & BIT(0))) return -EPERM;
	rc = write_reg(i2c, SHPHLDCONFIG, 0x03); /* 96 ms default. */
	if (!rc) rc = write_reg(i2c, SHPHLDCFGSTROBE, 0x01);
	if (!rc) rc = write_reg(i2c, TASKENTERSHIPMODE, 0x01);
	return rc;
}
