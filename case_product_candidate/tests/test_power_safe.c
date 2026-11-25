#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "../src/power_safe.c"

static uint8_t registers[65536];
static bool refuse_charger_stop;

int i2c_write_read(const struct device *dev, uint16_t addr,
		   const void *write_buf, size_t num_write,
		   void *read_buf, size_t num_read)
{
	const uint8_t *pointer = write_buf;
	unsigned int reg = ((unsigned int)pointer[0] << 8) | pointer[1];
	(void)dev;
	assert(addr == NPM1300_ADDR && num_write == 2 && num_read == 1);
	*(uint8_t *)read_buf = registers[reg];
	return 0;
}

int i2c_write(const struct device *dev, const uint8_t *data,
	      uint32_t length, uint16_t addr)
{
	unsigned int reg = ((unsigned int)data[0] << 8) | data[1];
	(void)dev;
	assert(addr == NPM1300_ADDR && length == 3);
	registers[reg] = data[2];
	if (reg == BCHGENABLECLR && !refuse_charger_stop)
		registers[BCHGENABLESET] = 0;
	if (reg == GPIOMODE2) {
		if (data[2] == 0x08) registers[GPIOSTATUS] |= BIT(2);
		if (data[2] == 0x09) registers[GPIOSTATUS] &= ~BIT(2);
	}
	return 0;
}

void k_sleep(int duration)
{
	(void)duration;
}

int main(void)
{
	const struct device device = {0};
	registers[GPIOMODE2] = 0x09;
	assert(case_power_verify_safe(&device) == 0);
	assert(case_power_set_boost(&device, true) == 0);
	assert(case_power_verify_boost(&device, true) == 0);
	assert(case_power_verify_safe(&device) == -EPERM);
	assert(case_power_set_boost(&device, false) == 0);
	assert(case_power_verify_boost(&device, false) == 0);
	registers[0x0203] = 1; /* PMIC survives a reset during a probe. */
	assert(case_power_force_safe(&device) == 0);
	assert(registers[0x0203] == 0);
	assert(registers[BCHGENABLECLR] == 1);
	assert(case_power_set_boost(NULL, true) == -EINVAL);
	registers[SHPHLDSTATUS] = BIT(0);
	registers[VBUSINSTATUS] = BIT(0);
	assert(case_power_enter_ship(&device) == -EBUSY);
	assert(registers[TASKENTERSHIPMODE] == 0);
	registers[VBUSINSTATUS] = 0;
	registers[SHPHLDSTATUS] = 0;
	assert(case_power_enter_ship(&device) == -EPERM);
	assert(registers[TASKENTERSHIPMODE] == 0);
	registers[SHPHLDSTATUS] = BIT(0);
	assert(case_power_enter_ship(&device) == 0);
	assert(registers[TASKENTERSHIPMODE] == 1);
	registers[TASKENTERSHIPMODE] = 0;
	registers[BCHGENABLESET] = 1;
	refuse_charger_stop = true;
	assert(case_power_verify_safe(&device) == -EPERM);
	assert(case_power_enter_ship(&device) == -EIO);
	assert(registers[TASKENTERSHIPMODE] == 0);
	puts("PASS: boost state, boot-safe policy, ship preflight and request");
	return 0;
}
