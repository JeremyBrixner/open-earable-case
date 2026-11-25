#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/power_telemetry.c"

static uint8_t registers[65536];
static unsigned int write_count;
static unsigned int sleep_count;
static bool conversion_timeout;

void k_sleep(int duration)
{
	assert(duration == 1);
	++sleep_count;
}

int i2c_write_read(const struct device *dev, uint16_t addr,
		   const void *write_buf, size_t num_write,
		   void *read_buf, size_t num_read)
{
	const uint8_t *pointer = write_buf;
	unsigned int reg = ((unsigned int)pointer[0] << 8) | pointer[1];

	(void)dev;
	assert(addr == NPM1300_ADDR);
	assert(num_write == 2);
	assert(reg + num_read <= sizeof(registers));
	memcpy(read_buf, &registers[reg], num_read);
	return 0;
}

int i2c_write(const struct device *dev, const uint8_t *data,
	      uint32_t length, uint16_t addr)
{
	unsigned int reg = ((unsigned int)data[0] << 8) | data[1];

	(void)dev;
	assert(addr == NPM1300_ADDR);
	assert(length == 3);
	++write_count;

	if (reg == MAINEVENTSCLR) {
		assert(data[2] == 0x01 || data[2] == 0x02 || data[2] == 0x04 ||
		       data[2] == 0x08 || data[2] == ADCIBATRDY ||
		       data[2] == 0x80);
		registers[MAINEVENTS] &= ~data[2];
		return 0;
	}
	if (reg == ADCIBATMEASEN) {
		assert(data[2] == 1);
		registers[reg] = data[2];
		return 0;
	}

	assert(data[2] == 0x01);
	for (size_t i = 0; i < ARRAY_SIZE(channels); ++i) {
		if (reg == channels[i].task) {
			if (!conversion_timeout) {
				registers[MAINEVENTS] |= channels[i].ready;
				if (i == CHANNEL_VBAT &&
				    registers[ADCIBATMEASEN] == 1)
					registers[MAINEVENTS] |= ADCIBATRDY;
			}
			return 0;
		}
	}

	assert(!"power telemetry attempted an unapproved register write");
	return -EPERM;
}

static void put_sample(enum channel_index index, uint16_t code)
{
	const struct adc_channel *channel = &channels[index];
	size_t length = channel->lsb - channel->msb + 1;

	registers[channel->msb] = code >> 2;
	registers[channel->lsb] =
		(registers[channel->lsb] & ~(0x03U << channel->shift)) |
		((code & 0x03U) << channel->shift);
	assert(length <= 5);
}

static void reset_fixture(void)
{
	memset(registers, 0, sizeof(registers));
	registers[GPIOMODE2] = 0x09;
	registers[ADCNTCRSEL] = 0x01;
	write_count = 0;
	sleep_count = 0;
	conversion_timeout = false;

	put_sample(CHANNEL_DIE_TEMP, 465);
	put_sample(CHANNEL_VSYS, 610);
	put_sample(CHANNEL_VBUS, 0);
	put_sample(CHANNEL_NTC, 512);
	put_sample(CHANNEL_VBAT, 780);
}

int main(void)
{
	const struct device device = {0};
	struct case_power_telemetry result;
	struct case_battery_current_sample current;
	/* FULL with headphone supply: same supervisor selector used by main. */
	reset_fixture();
	registers[GPIOMODE2] = 0x08; registers[GPIOSTATUS] = BIT(2);
	registers[VBUSINSTATUS] = 0x21;
	put_sample(CHANNEL_VBUS, 682);
	assert(case_power_output_telemetry_sample(&device,&result,true) == 0);
	assert(result.vbus_present);
	assert(case_power_output_telemetry_sample(&device,&result,false) == -EPERM);
	registers[VBUSINSTATUS] = 0; put_sample(CHANNEL_VBUS,0);
	assert(case_power_output_telemetry_sample(&device,&result,true) == 0);
	assert(!result.vbus_present);

	reset_fixture();
	assert(case_power_telemetry_sample(&device, &result) == 0);
	assert(result.vbat_mv == 3809);
	assert(result.vsys_mv == 3798);
	assert(result.vbus_mv == 0 && !result.vbus_present);
	assert(result.ntc_ohms == 10000);
	assert(result.ntc_millicelsius == 25000);
	assert(result.die_millicelsius == 26111);
	assert(result.ntc_raw == 512 && result.die_raw == 465);
	assert(write_count == 10 && sleep_count == 5);

	reset_fixture();
	registers[VBUSINSTATUS] = BIT(0);
	put_sample(CHANNEL_VBUS, 682);
	assert(case_power_telemetry_sample(&device, &result) == 0);
	assert(result.vbus_present && result.vbus_mv == 4995);

	reset_fixture();
	put_sample(CHANNEL_NTC, 505);
	assert(case_power_telemetry_sample(&device, &result) == 0);
	assert(result.ntc_ohms == 9730);
	assert(result.ntc_millicelsius >= 25600 &&
	       result.ntc_millicelsius <= 25630);

	/* Quantized ADC points across the charge-safety range for the Eaton
	 * NRBG104F3950B1F B25/50=3950 K curve. */
	assert(case_power_decode_ntc(685, &result.ntc_ohms,
				     &result.ntc_millicelsius) == 0);
	assert(result.ntc_millicelsius >= 9950 &&
	       result.ntc_millicelsius <= 9990);
	assert(case_power_decode_ntc(512, &result.ntc_ohms,
				     &result.ntc_millicelsius) == 0);
	assert(result.ntc_millicelsius == 25000);
	assert(case_power_decode_ntc(355, &result.ntc_ohms,
				     &result.ntc_millicelsius) == 0);
	assert(result.ntc_millicelsius >= 39950 &&
	       result.ntc_millicelsius <= 40000);

	reset_fixture();
	registers[BCHGENABLESET] = BIT(0);
	assert(case_power_telemetry_sample(&device, &result) == -EPERM);
	assert(write_count == 0);

	reset_fixture();
	registers[GPIOMODE2] = 0x08;
	registers[GPIOSTATUS] = BIT(2);
	assert(case_power_telemetry_sample(&device, &result) == -EPERM);
	assert(write_count == 0);
	assert(case_power_boost_telemetry_sample(&device, &result) == 0);
	assert(result.vbat_mv == 3809);
	assert(write_count == 10);

	reset_fixture();
	assert(case_power_boost_telemetry_sample(&device, &result) == -EPERM);
	assert(write_count == 0);

	reset_fixture();
	registers[GPIOMODE2] = 0x08;
	registers[GPIOSTATUS] = BIT(2);
	registers[BCHGENABLESET] = BIT(0);
	assert(case_power_boost_telemetry_sample(&device, &result) == -EPERM);
	assert(write_count == 0);

	reset_fixture();
	registers[ADCCONFIG] = 0x01;
	assert(case_power_telemetry_sample(&device, &result) == -EPERM);
	assert(write_count == 0);

	reset_fixture();
	conversion_timeout = true;
	assert(case_power_telemetry_sample(&device, &result) == -ETIMEDOUT);
	assert(write_count == 2 && sleep_count == 20);

	reset_fixture();
	assert(adc_write(&device, BCHGENABLESET, 1) == -EPERM);
	assert(adc_write(&device, GPIOMODE2, 8) == -EPERM);
	assert(write_count == 0);
	assert(case_power_telemetry_sample(NULL, &result) == -EINVAL);
	assert(case_power_telemetry_sample(&device, NULL) == -EINVAL);

	reset_fixture();
	registers[BCHGENABLESET] = 1;
	registers[ADCIBATMEASEN] = 1;
	registers[ADCIBATMEASSTATUS] = 0x0f;
	registers[ADCIBATRESULTMSB] = 409 >> 2;
	registers[ADCGP1RESULTLSBS] = (409 & 3) << 4;
	assert(case_power_battery_current_sample(&device, 200, &current) == 0);
	assert(current.vbat_mv == 3809);
	assert(current.ibat_raw == 409 && current.ibat_status == 0x0f);
	assert(current.ibat_ma == 100);
	assert(write_count == 2);

	registers[ADCIBATMEASSTATUS] = 0x10;
	assert(case_power_battery_current_sample(&device, 200, &current) == -EAGAIN);
	registers[ADCIBATMEASSTATUS] = 0x0f;
	registers[ADCIBATMEASEN] = 0;
	assert(case_power_battery_current_sample(&device, 200, &current) == -EAGAIN);
	registers[ADCIBATMEASEN] = 1;
	registers[BCHGENABLESET] = 0;
	assert(case_power_battery_current_sample(&device, 200, &current) == -EAGAIN);

	reset_fixture();
	registers[BCHGISETDISCHARGEMSB] = 207;
	registers[BCHGISETDISCHARGELSB] = 1; /* 415 -> 1 A range */
	registers[ADCIBATMEASSTATUS] = 0x04;
	registers[ADCIBATRESULTMSB] = 100 >> 2;
	registers[ADCGP1RESULTLSBS] = (100 & 3) << 4;
	assert(case_power_enable_battery_current_monitor(&device) == 0);
	assert(registers[ADCIBATMEASEN] == 1);
	assert(case_power_battery_discharge_sample(&device, &current) == 0);
	assert(current.ibat_status == 0x04 && current.ibat_raw == 100);
	assert(current.ibat_ma == 109 && current.vbat_mv == 3809);
	assert(write_count == 4); /* enable, clear IBAT, clear VBAT, task */

	registers[ADCIBATMEASSTATUS] = 0x08; /* powered from VBUS */
	assert(case_power_battery_discharge_sample(&device, &current) == -EAGAIN);
	registers[ADCIBATMEASSTATUS] = 0x14; /* invalid conversion */
	assert(case_power_battery_discharge_sample(&device, &current) == -EAGAIN);
	registers[ADCIBATMEASSTATUS] = 0x04;
	registers[BCHGISETDISCHARGEMSB] = 42;
	registers[BCHGISETDISCHARGELSB] = 0; /* 84 -> 200 mA range */
	assert(case_power_battery_discharge_sample(&device, &current) == 0);
	assert(current.ibat_ma == 22);
	registers[BCHGISETDISCHARGEMSB] = 1;
	assert(case_power_battery_discharge_sample(&device, &current) == -ERANGE);
	registers[BCHGISETDISCHARGEMSB] = 207;
	registers[BCHGISETDISCHARGELSB] = 1;
	registers[BCHGENABLESET] = 1;
	assert(case_power_battery_discharge_sample(&device, &current) == -EAGAIN);
	assert(case_power_enable_battery_current_monitor(&device) == -EPERM);

	puts("PASS: power telemetry, charge/discharge IBAT, guards and ADC whitelist");
	return 0;
}
