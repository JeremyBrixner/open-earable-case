#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "power_telemetry.h"

#define NPM1300_ADDR        0x6b
#define MAINEVENTS          0x0002
#define MAINEVENTSCLR       0x0003
#define VBUSINSTATUS        0x0207
#define BCHGENABLESET       0x0304
#define BCHGISETDISCHARGEMSB 0x030a
#define BCHGISETDISCHARGELSB 0x030b
#define ADCIBATMEASSTATUS   0x0510
#define ADCIBATRESULTMSB    0x0518
#define ADCGP1RESULTLSBS   0x051a
#define ADCIBATMEASEN       0x0524
#define ADCIBATRDY          0x40
#define ADCCONFIG           0x0509
#define ADCNTCRSEL          0x050a
#define GPIOMODE2           0x0602
#define GPIOSTATUS          0x061e

#define BATTERY_NTC_R25_OHMS 10000U
#define BATTERY_NTC_B25_50_K 3950.0

struct adc_channel {
	uint16_t task;
	uint8_t ready;
	uint16_t msb;
	uint16_t lsb;
	uint8_t shift;
};

enum channel_index {
	CHANNEL_DIE_TEMP,
	CHANNEL_VSYS,
	CHANNEL_VBUS,
	CHANNEL_NTC,
	CHANNEL_VBAT,
};

static const struct adc_channel channels[] = {
	[CHANNEL_DIE_TEMP] = {0x0502, 0x04, 0x0513, 0x0515, 4},
	[CHANNEL_VSYS]     = {0x0503, 0x08, 0x0514, 0x0515, 6},
	[CHANNEL_VBUS]     = {0x0507, 0x80, 0x0519, 0x051a, 6},
	[CHANNEL_NTC]      = {0x0501, 0x02, 0x0512, 0x0515, 2},
	[CHANNEL_VBAT]     = {0x0500, 0x01, 0x0511, 0x0515, 0},
};

static int read_reg(const struct device *i2c, uint16_t reg, uint8_t *value,
		    size_t length)
{
	const uint8_t address[] = {reg >> 8, reg & 0xff};

	return i2c_write_read(i2c, NPM1300_ADDR, address, sizeof(address),
			      value, length);
}

static int adc_write(const struct device *i2c, uint16_t reg, uint8_t value)
{
	bool allowed_event = reg == MAINEVENTSCLR &&
		(value == 0x01 || value == 0x02 || value == 0x04 ||
		 value == 0x08 || value == ADCIBATRDY || value == 0x80);
	bool allowed_task = (reg == 0x0500 || reg == 0x0501 || reg == 0x0502 ||
			     reg == 0x0503 || reg == 0x0507) && value == 0x01;

	if (!allowed_event && !allowed_task) {
		return -EPERM;
	}

	const uint8_t data[] = {reg >> 8, reg & 0xff, value};

	return i2c_write(i2c, data, sizeof(data), NPM1300_ADDR);
}

static int sample_channel(const struct device *i2c,
			  const struct adc_channel *channel, uint16_t *code)
{
	uint8_t events;
	int rc = adc_write(i2c, MAINEVENTSCLR, channel->ready);

	if (rc) {
		return rc;
	}
	/* Refuse to use a stale completion event. */
	rc = read_reg(i2c, MAINEVENTS, &events, 1);
	if (rc) {
		return rc;
	}
	if (events & channel->ready) {
		return -EBUSY;
	}

	rc = adc_write(i2c, channel->task, 0x01);
	if (rc) {
		return rc;
	}

	for (unsigned int attempt = 0; attempt < 20; ++attempt) {
		k_sleep(K_MSEC(1));
		rc = read_reg(i2c, MAINEVENTS, &events, 1);
		if (rc) {
			return rc;
		}
		if (events & channel->ready) {
			uint8_t data[5];
			size_t length = channel->lsb - channel->msb + 1;

			if (length > sizeof(data)) {
				return -EINVAL;
			}
			rc = read_reg(i2c, channel->msb, data, length);
			if (!rc) {
				*code = ((uint16_t)data[0] << 2) |
					((data[length - 1] >> channel->shift) & 0x03);
			}
			return rc;
		}
	}

	return -ETIMEDOUT;
}

int32_t case_power_decode_die(uint16_t code)
{
	/* Same transfer function as Nordic's npm13xx Zephyr sensor driver. */
	return 394670 - (int32_t)(((int64_t)code * 3963000) / 5000);
}

int case_power_decode_ntc(uint16_t code, uint32_t *ohms, int32_t *millicelsius)
{
	/* Eaton Bussmann NRBG104F3950B1F fitted to the battery:
	 * R25=10 kohm, B25/50=3950 K, both tolerances +/-1%. The beta equation
	 * follows the specified curve; final pack-level accuracy still depends on
	 * thermal attachment, ADC and divider tolerances. */
	if (code == 0 || code >= 1023) {
		return -ERANGE;
	}

	double ratio = (double)code / (1024.0 - code);
	double kelvin = 1.0 / (1.0 / 298.15 +
			       log(ratio) / BATTERY_NTC_B25_50_K);
	double celsius = kelvin - 273.15;

	if (!isfinite(celsius) || celsius < -40.0 || celsius > 125.0) {
		return -ERANGE;
	}

	*ohms = (BATTERY_NTC_R25_OHMS * code) / (1024U - code);
	*millicelsius = (int32_t)(celsius * 1000.0 +
				    (celsius >= 0.0 ? 0.5 : -0.5));
	return 0;
}

static int telemetry_sample(const struct device *i2c,
			    struct case_power_telemetry *result, bool boost_on)
{
	uint8_t charger, mode, gpio, adc_config, ntc_reference, vbus_status;
	uint16_t raw[ARRAY_SIZE(channels)];

	if (!i2c || !result) {
		return -EINVAL;
	}
	*result = (struct case_power_telemetry){0};

	if (read_reg(i2c, BCHGENABLESET, &charger, 1) ||
	    read_reg(i2c, GPIOMODE2, &mode, 1) ||
	    read_reg(i2c, GPIOSTATUS, &gpio, 1) ||
	    read_reg(i2c, ADCCONFIG, &adc_config, 1) ||
	    read_reg(i2c, ADCNTCRSEL, &ntc_reference, 1) ||
	    read_reg(i2c, VBUSINSTATUS, &vbus_status, 1)) {
		return -EIO;
	}

	/* The charger and its automatic ADC must be OFF. The separate TPS61023
	 * boost is allowed only when explicitly expected, with GPIO2 readback. */
	if ((charger & BIT(0)) || mode != (boost_on ? 0x08 : 0x09) ||
	    !!(gpio & BIT(2)) != boost_on ||
	    (adc_config & 0x03) || (ntc_reference & 0x03) != 0x01) {
		return -EPERM;
	}

	for (size_t i = 0; i < ARRAY_SIZE(channels); ++i) {
		int rc = sample_channel(i2c, &channels[i], &raw[i]);

		if (rc) {
			return rc;
		}
	}

	if (raw[CHANNEL_DIE_TEMP] == 0 || raw[CHANNEL_DIE_TEMP] >= 1023 ||
	    raw[CHANNEL_VSYS] == 0 || raw[CHANNEL_VSYS] >= 1023 ||
	    raw[CHANNEL_VBAT] == 0 || raw[CHANNEL_VBAT] >= 1023 ||
	    ((vbus_status & BIT(0)) &&
	     (raw[CHANNEL_VBUS] == 0 || raw[CHANNEL_VBUS] >= 1023))) {
		return -ERANGE;
	}

	result->die_millicelsius = case_power_decode_die(raw[CHANNEL_DIE_TEMP]);
	result->vsys_mv = (6375U * raw[CHANNEL_VSYS] + 512U) / 1024U;
	result->vbus_mv = (7500U * raw[CHANNEL_VBUS] + 512U) / 1024U;
	result->vbat_mv = (5000U * raw[CHANNEL_VBAT] + 512U) / 1024U;
	result->vbus_present = (vbus_status & BIT(0)) != 0;

	result->ntc_raw = raw[CHANNEL_NTC];
	result->die_raw = raw[CHANNEL_DIE_TEMP];
	return case_power_decode_ntc(raw[CHANNEL_NTC], &result->ntc_ohms,
				     &result->ntc_millicelsius);
}

int case_power_telemetry_sample(const struct device *i2c,
				struct case_power_telemetry *result)
{
	return telemetry_sample(i2c, result, false);
}

int case_power_boost_telemetry_sample(const struct device *i2c,
				      struct case_power_telemetry *result)
{
	return telemetry_sample(i2c, result, true);
}

int case_power_output_telemetry_sample(const struct device *i2c,
	struct case_power_telemetry *result, bool boost_on)
{
	return telemetry_sample(i2c, result, boost_on);
}

int case_power_enable_battery_current_monitor(const struct device *i2c)
{
	uint8_t charger, config, enabled;
	int rc;

	if (!i2c) return -EINVAL;
	rc = read_reg(i2c, BCHGENABLESET, &charger, 1);
	if (!rc) rc = read_reg(i2c, ADCCONFIG, &config, 1);
	if (!rc) rc = read_reg(i2c, ADCIBATMEASEN, &enabled, 1);
	if (rc) return rc;
	if ((charger & BIT(0)) || (config & 0x03)) return -EPERM;
	if (enabled & BIT(0)) return 0;
	/* The single diagnostic ADC enable is not a power or charge setting. */
	const uint8_t data[] = {ADCIBATMEASEN >> 8, ADCIBATMEASEN & 0xff, 1};
	rc = i2c_write(i2c, data, sizeof(data), NPM1300_ADDR);
	if (!rc) rc = read_reg(i2c, ADCIBATMEASEN, &enabled, 1);
	return rc ? rc : ((enabled & BIT(0)) ? 0 : -EIO);
}

int case_power_battery_discharge_sample(const struct device *i2c,
					struct case_battery_current_sample *result)
{
	uint8_t charger, config, enabled, events, status, range[2], ibat_data[3];
	uint16_t vbat_raw, range_index, limit_ma, raw;
	int rc;

	if (!i2c || !result) return -EINVAL;
	*result = (struct case_battery_current_sample){0};
	rc = read_reg(i2c, BCHGENABLESET, &charger, 1);
	if (!rc) rc = read_reg(i2c, ADCCONFIG, &config, 1);
	if (!rc) rc = read_reg(i2c, ADCIBATMEASEN, &enabled, 1);
	if (!rc) rc = read_reg(i2c, BCHGISETDISCHARGEMSB, range, sizeof(range));
	if (rc) return rc;
	if ((charger & BIT(0)) || (config & 0x03) || !(enabled & BIT(0)))
		return -EAGAIN;
	if (range[1] > 1) return -ERANGE;
	range_index = ((uint16_t)range[0] << 1) | range[1];
	/* The two documented nPM1300 discharge scales. Do not change the PMIC
	 * current limit merely to obtain a reading. */
	if (range_index == 415) limit_ma = 1000;
	else if (range_index == 84) limit_ma = 200;
	else return -ERANGE;

	rc = adc_write(i2c, MAINEVENTSCLR, ADCIBATRDY);
	if (!rc) rc = read_reg(i2c, MAINEVENTS, &events, 1);
	if (rc) return rc;
	if (events & ADCIBATRDY) return -EBUSY;
	/* Enabled IBAT measurement follows a fresh VBAT conversion. */
	rc = sample_channel(i2c, &channels[CHANNEL_VBAT], &vbat_raw);
	if (rc) return rc;
	if (vbat_raw == 0 || vbat_raw >= 1023) return -ERANGE;
	for (unsigned int attempt = 0; attempt < 20; ++attempt) {
		k_sleep(K_MSEC(1));
		rc = read_reg(i2c, MAINEVENTS, &events, 1);
		if (rc) return rc;
		if (events & ADCIBATRDY) break;
		if (attempt == 19) return -ETIMEDOUT;
	}
	rc = read_reg(i2c, ADCIBATMEASSTATUS, &status, 1);
	if (!rc) rc = read_reg(i2c, ADCIBATRESULTMSB, ibat_data,
				 sizeof(ibat_data));
	if (rc) return rc;
	/* 0x04 = valid discharge. Reject invalid, VBUS-powered and charging
	 * modes, so a stale or differently scaled conversion cannot look like
	 * headphone consumption. */
	if (status != 0x04) return -EAGAIN;
	raw = ((uint16_t)ibat_data[0] << 2) |
		((ibat_data[ADCGP1RESULTLSBS - ADCIBATRESULTMSB] >> 4) & 3);
	if (raw >= 1023) return -ERANGE;
	result->ibat_ma = ((uint32_t)raw * limit_ma * 112U + 1023U * 50U) /
				  (1023U * 100U);
	result->vbat_mv = (5000U * vbat_raw + 512U) / 1024U;
	result->ibat_raw = raw;
	result->ibat_status = status;
	return 0;
}

int case_power_battery_current_sample(const struct device *i2c,
				      uint16_t programmed_current_ma,
				      struct case_battery_current_sample *result)
{
	uint8_t charger, config, enabled, status, ibat_data[3];
	uint16_t vbat_raw;
	int rc;

	if (!i2c || !result || programmed_current_ma < 32 ||
	    programmed_current_ma > 800) return -EINVAL;
	*result = (struct case_battery_current_sample){0};

	rc = read_reg(i2c, BCHGENABLESET, &charger, 1);
	if (!rc) rc = read_reg(i2c, ADCCONFIG, &config, 1);
	if (!rc) rc = read_reg(i2c, ADCIBATMEASEN, &enabled, 1);
	if (rc) return rc;
	if (!(charger & BIT(0)) || (config & 0x03) || !(enabled & BIT(0)))
		return -EAGAIN;

	/* A fresh VBAT conversion starts the associated IBAT conversion. Reuse
	 * the existing event handshake so an old VBAT completion is never taken
	 * as proof of a new current sample. */
	rc = sample_channel(i2c, &channels[CHANNEL_VBAT], &vbat_raw);
	if (rc) return rc;
	if (vbat_raw == 0 || vbat_raw >= 1023) return -ERANGE;
	k_sleep(K_MSEC(1)); /* IBAT follows VBAT; Nordic specifies 250 us/ADC. */

	rc = read_reg(i2c, ADCIBATMEASSTATUS, &status, 1);
	if (!rc) rc = read_reg(i2c, ADCIBATRESULTMSB, ibat_data,
				 sizeof(ibat_data));
	if (rc) return rc;
	/* Nordic's charger driver recognizes only these three charging statuses.
	 * Never label an idle/discharge/unknown result as charge current. */
	if (status != 0x0c && status != 0x0d && status != 0x0f)
		return -EAGAIN;

	uint16_t raw = ((uint16_t)ibat_data[0] << 2) |
			((ibat_data[ADCGP1RESULTLSBS - ADCIBATRESULTMSB] >> 4) & 3);
	/* Nordic's nPM1300 driver: charge full scale = ISET * 1.25, ADC 10 bit.
	 * This is IBAT into the battery, not VBUS/input current. */
	uint32_t scaled = (uint32_t)raw * programmed_current_ma * 125U;
	result->ibat_ma = (scaled + 1023U * 50U) / (1023U * 100U);
	result->vbat_mv = (5000U * vbat_raw + 512U) / 1024U;
	result->ibat_raw = raw;
	result->ibat_status = status;
	return 0;
}
