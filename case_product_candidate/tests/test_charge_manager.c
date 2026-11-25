#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/charge_manager.c"

static uint8_t registers[65536];
static unsigned int enable_count;
static unsigned int disable_count;
static int32_t test_ntc_millicelsius = 25000;
static int fail_read_once = -1;
static bool check_downgrade_order;
static bool stall_input_adc;

int32_t case_power_decode_die(uint16_t code)
{
	return 394670 - (int32_t)(((int64_t)code * 3963000) / 5000);
}

int case_power_decode_ntc(uint16_t code, uint32_t *ohms,
			  int32_t *millicelsius)
{
	if (!code || code >= 1023) return -ERANGE;
	*ohms = (10000U * code) / (1024U - code);
	/* The regulation tests use the 10 kohm/25 C point. */
	*millicelsius = test_ntc_millicelsius;
	return 0;
}

int i2c_write_read(const struct device *dev, uint16_t addr,
		   const void *write_buf, size_t num_write,
		   void *read_buf, size_t num_read)
{
	const uint8_t *pointer = write_buf;
	unsigned int reg = ((unsigned int)pointer[0] << 8) | pointer[1];
	(void)dev;
	assert(addr == NPM1300_ADDR && num_write == 2 && num_read == 1);
	if ((int)reg == fail_read_once) { fail_read_once = -1; return -EIO; }
	*(uint8_t *)read_buf = registers[reg];
	return 0;
}

int i2c_write(const struct device *dev, const uint8_t *data,
	      uint32_t length, uint16_t addr)
{
	unsigned int reg = ((unsigned int)data[0] << 8) | data[1];
	(void)dev;
	assert(addr == NPM1300_ADDR && length == 3);
	if (check_downgrade_order && reg == VBUSINILIM0 && data[2] == 5)
		assert(registers[0x0308] == 8); /* First reduce charge to 32 mA. */
	if (reg == MAINEVENTSCLR) {
		registers[MAINEVENTS] &= ~data[2];
	} else if (reg == TASKVBUSMEASURE) {
		if (!stall_input_adc) registers[MAINEVENTS] |= 0x80;
	} else if (reg == BCHGENABLESET) {
		registers[BCHGENABLESET] = 1;
		++enable_count;
	} else if (reg == BCHGENABLECLR) {
		registers[BCHGENABLESET] = 0;
		++disable_count;
	} else if (reg == BCHGERRCLR) {
		registers[BCHGERRREASON] = 0;
		registers[BCHGERRSENSOR] = 0;
	} else if (reg != VBUSINILIMUPDATE && reg != TASKAUTOTIMUPDATE) {
		registers[reg] = data[2];
		if (reg == GPIOMODE2) {
			if (data[2] == 0x08) registers[GPIOSTATUS] |= BIT(2);
			if (data[2] == 0x09) registers[GPIOSTATUS] &= ~BIT(2);
		}
	}
	return 0;
}

static struct case_power_telemetry valid_power(void)
{
	return (struct case_power_telemetry){
		.vbat_mv = 3800, .vsys_mv = 4980, .vbus_mv = 4995,
		.ntc_ohms = 10000, .ntc_millicelsius = 25000,
		.die_millicelsius = 29000, .vbus_present = true,
	};
}

static void fixture(void)
{
	memset(registers, 0, sizeof(registers));
	fail_read_once = -1;
	check_downgrade_order = false;
	stall_input_adc = false;
	test_ntc_millicelsius = 25000;
	registers[GPIOMODE2] = 0x09;
	registers[VBUSINSTATUS] = 0x21;
	registers[ADCVBUSMSB] = 696 >> 2; /* 5.10 V. */
	registers[ADCGP1LSBS] = (696 & 3) << 6;
	registers[ADCRESULTNTCMSB] = 512 >> 2;
	registers[ADCRESULTLSBS] = (512 & 3) << 2;
	registers[ADCRESULTTEMPMSB] = 465 >> 2;
	registers[ADCRESULTLSBS] |= (465 & 3) << 4;
	registers[ADCRESULTVBATMSB] = 778 >> 2;
	registers[ADCRESULTLSBS] |= 778 & 3;
	enable_count = disable_count = 0;
}

static void set_vbat_adc_mv(uint16_t millivolts)
{
	uint16_t code = ((uint32_t)millivolts * 1024U + 2500U) / 5000U;
	registers[ADCRESULTVBATMSB] = code >> 2;
	registers[ADCRESULTLSBS] =
		(registers[ADCRESULTLSBS] & ~3U) | (code & 3U);
}

static void start_auto400(const struct device *device,
			  struct case_charge_manager *manager)
{
	struct case_power_telemetry power = valid_power();
	fixture();
	assert(case_charge_init(device, manager) == 0);
	assert(case_charge_set_auto_limit(manager, 400) == 0);
	assert(case_charge_command(device, manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i)
		assert(case_charge_step(device, manager, &power, i * 1000) == 0);
	assert(manager->state == CASE_CHARGE_ACTIVE);
}

static void test_usb_dynamic_priority(const struct device *device)
{
	struct case_charge_manager manager;
	for (unsigned int cc = 0; cc < 256; ++cc) {
		fixture();
		assert(case_charge_init(device, &manager) == 0);
		registers[USBCDETECTSTATUS] = cc;
		assert(case_charge_update_usb(device, &manager, 0) == 0);
		assert(registers[VBUSINILIM0] == 5);
		/* Repeated same-time calls are not independent confirmations. */
		for (int i = 0; i < 5; ++i)
			assert(case_charge_update_usb(device, &manager, 0) == 0);
		assert(registers[VBUSINILIM0] == 5);
		assert(case_charge_update_usb(device, &manager, 1000) == 0);
		assert(registers[VBUSINILIM0] == 5);
		assert(case_charge_update_usb(device, &manager, 2000) == 0);
		bool high = cc == 2 || cc == 3 || cc == 8 || cc == 12;
		assert(registers[VBUSINILIM0] == (high ? 10 : 5));
		registers[USBCDETECTSTATUS] = 1;
		assert(case_charge_update_usb(device, &manager, 3000) == 0);
		assert(registers[VBUSINILIM0] == 5);
	}
	start_auto400(device, &manager);
	assert(case_charge_prepare_boost(device, &manager) == 0);
	registers[GPIOMODE2] = 0x08; registers[GPIOSTATUS] |= BIT(2);
	for (int i = 3; i < 45; ++i)
		assert(case_charge_step(device, &manager, NULL, i * 1000) == 0);
	assert(manager.current_ma > 100);
	int64_t deadline = manager.deadline_ms;
	/* Saturation reduces Case charging first; the headphone rail stays on. */
	registers[VBUSINSTATUS] = 0x23;
	for (int i = 45; i < 52; ++i) {
		assert(case_charge_step(device, &manager, NULL, i * 1000) == 0);
		assert(registers[GPIOMODE2] == 0x08 && (registers[GPIOSTATUS] & BIT(2)));
	}
	assert(manager.input_paused && manager.state == CASE_CHARGE_THERMAL_PAUSE);
	assert(registers[BCHGENABLESET] == 0);
	assert(manager.fault_cause == CASE_CHARGE_FAULT_NONE);
	registers[VBUSINSTATUS] = 0x21;
	for (int i = 52; i < 61; ++i) {
		assert(case_charge_step(device, &manager, NULL, i * 1000) == 0);
		assert(manager.input_paused && registers[BCHGENABLESET] == 0);
	}
	assert(case_charge_step(device, &manager, NULL, 61000) == 0);
	assert(!manager.input_paused && manager.state == CASE_CHARGE_ACTIVE);
	assert(manager.current_ma == 32 && manager.deadline_ms == deadline);
	/* Confirmed CC headroom is not sticky on a downgrade or I2C failure. */
	registers[USBCDETECTSTATUS] = 2;
	for (int i = 62; i < 100; ++i)
		assert(case_charge_step(device, &manager, NULL, i * 1000) == 0);
	assert(registers[VBUSINILIM0] == 10 && manager.current_ma > 100);
	check_downgrade_order = true;
	registers[USBCDETECTSTATUS] = 1;
	assert(case_charge_step(device, &manager, NULL, 100000) == 0);
	check_downgrade_order = false;
	assert(registers[VBUSINILIM0] == 5 && manager.current_ma == 32);
	registers[USBCDETECTSTATUS] = 2;
	for (int i = 101; i < 104; ++i)
		assert(case_charge_step(device, &manager, NULL, i * 1000) == 0);
	assert(registers[VBUSINILIM0] == 10);
	fail_read_once = USBCDETECTSTATUS;
	assert(case_charge_step(device, &manager, NULL, 104000) == -EIO);
	assert(registers[VBUSINILIM0] == 5 && manager.state == CASE_CHARGE_FAULT);
	assert(registers[GPIOMODE2] == 0x09 && !registers[BCHGENABLESET]);
	/* A measured voltage sag also backs off, even without ILIM indication. */
	start_auto400(device, &manager);
	assert(case_charge_prepare_boost(device, &manager) == 0);
	registers[GPIOMODE2] = 0x08; registers[GPIOSTATUS] |= BIT(2);
	for (int i = 3; i < 40; ++i)
		assert(case_charge_step(device, &manager, NULL, i * 1000) == 0);
	registers[ADCVBUSMSB] = 628 >> 2; /* 4.60 V. */
	registers[ADCGP1LSBS] = (628 & 3) << 6;
	for (int i = 40; i < 48; ++i)
		assert(case_charge_step(device, &manager, NULL, i * 1000) == 0);
	assert(manager.input_paused && registers[GPIOMODE2] == 0x08);
	/* Even an input pause cannot extend the eight-hour session. */
	assert(case_charge_step(device, &manager, NULL, manager.deadline_ms) == -ETIMEDOUT);
	assert(manager.state == CASE_CHARGE_FAULT && !registers[BCHGENABLESET]);
	assert(registers[GPIOMODE2] == 0x09);
	/* No fresh VBUS conversion: no invented headroom or false FULL. */
	start_auto400(device, &manager);
	assert(case_charge_prepare_boost(device, &manager) == 0);
	registers[GPIOMODE2] = 0x08; registers[GPIOSTATUS] |= BIT(2);
	for (int i = 3; i < 40; ++i)
		assert(case_charge_step(device, &manager, NULL, i * 1000) == 0);
	assert(manager.current_ma > 100);
	stall_input_adc = true;
	for (int i = 40; i < 48; ++i)
		assert(case_charge_step(device, &manager, NULL, i * 1000) == 0);
	assert(manager.current_ma <= 100 && !manager.input_voltage_valid);
	assert(manager.state == CASE_CHARGE_ACTIVE && registers[GPIOMODE2] == 0x08);
	/* A fresh result cannot be carried across a long exclusive-probe gap. */
	stall_input_adc = false;
	assert(case_charge_step(device, &manager, NULL, 48000) == 0);
	assert(case_charge_step(device, &manager, NULL, 49000) == 0);
	assert(manager.input_voltage_valid);
	assert(case_charge_update_usb(device, &manager, 100000) == 0);
	assert(!manager.input_voltage_valid);
	/* VBUS event clearing leaves the independent IBAT ready bit alone. */
	registers[MAINEVENTS] |= 0x40;
	assert(case_charge_update_usb(device, &manager, 101000) == 0);
	assert(registers[MAINEVENTS] & 0x40);
	/* An expired deadline cannot re-enable charging via source downgrade. */
	registers[USBCDETECTSTATUS] = 2;
	for (int i = 102; i < 106; ++i)
		assert(case_charge_step(device, &manager, NULL, i * 1000) == 0);
	assert(registers[VBUSINILIM0] == 10);
	registers[USBCDETECTSTATUS] = 1;
	unsigned int enables_before = enable_count;
	assert(case_charge_update_usb(device, &manager, manager.deadline_ms) == 0);
	assert(case_charge_step(device, &manager, NULL, manager.deadline_ms) == -ETIMEDOUT);
	assert(enable_count == enables_before);
	/* Supply backoff must never override a stricter thermal reduction. */
	start_auto400(device, &manager);
	assert(case_charge_prepare_boost(device, &manager) == 0);
	registers[GPIOMODE2] = 0x08; registers[GPIOSTATUS] |= BIT(2);
	for (int i = 3; i < 40; ++i)
		assert(case_charge_step(device, &manager, NULL, i * 1000) == 0);
	assert(manager.current_ma > 100);
	registers[ADCRESULTTEMPMSB] = 428 >> 2; /* About 55 C, combined ISET 32. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((428 & 3) << 4);
	registers[VBUSINSTATUS] = 0x23;
	assert(case_charge_step(device, &manager, NULL, 40000) == 0);
	assert(manager.current_ma == 32);
}

static void test_charge_end_regressions(const struct device *device)
{
	struct case_charge_manager manager;
	/* Both hardware indications must enter the cooling state, not latch a
	 * fault; clear indications and cool ADC then allow a guarded restart. */
	for (int i = 0; i < 2; ++i) {
		start_auto400(device, &manager);
		registers[BCHGCHARGESTATUS] = BIT(0) | BIT(6);
		registers[0x0333] = i ? BIT(0) : 0;
		assert(case_charge_step(device, &manager, NULL, 4000) == 0);
		assert(manager.state == CASE_CHARGE_THERMAL_PAUSE);
		assert(registers[BCHGENABLESET] == 0);
		assert(manager.fault_cause == CASE_CHARGE_FAULT_NONE);
		registers[0x0333] = 0;
		registers[BCHGCHARGESTATUS] = 0;
		assert(case_charge_step(device, &manager, NULL, 5000) == 0);
		assert(manager.state == CASE_CHARGE_ACTIVE);
		assert(registers[BCHGENABLESET] == 1);
	}
	/* An expired thermal pause may never briefly re-enable charging, even
	 * when the next sample is already cool enough to resume. */
	start_auto400(device, &manager);
	manager.state = CASE_CHARGE_THERMAL_PAUSE;
	registers[BCHGENABLESET] = 0;
	unsigned int enables = enable_count;
	assert(case_charge_step(device, &manager, NULL, manager.deadline_ms) == -ETIMEDOUT);
	assert(manager.state == CASE_CHARGE_FAULT);
	assert(manager.fault_cause == CASE_CHARGE_FAULT_TIMEOUT);
	assert(enable_count == enables && registers[BCHGENABLESET] == 0);
	assert(case_charge_step(device, &manager, NULL, manager.deadline_ms + 1000) == 0);
	assert(enable_count == enables);

	/* COMPLETE must win over current derating, without any ENABLE write. */
	start_auto400(device, &manager);
	test_ntc_millicelsius = 30000;
	registers[BCHGCHARGESTATUS] = BIT(1);
	enables = enable_count;
	assert(case_charge_step(device, &manager, NULL, 4000) == 0);
	assert(manager.state == CASE_CHARGE_FULL);
	assert(!manager.start_requested && registers[BCHGENABLESET] == 0);
	assert(enable_count == enables);

	/* COMPLETE must not mask an independent unsafe battery temperature. */
	start_auto400(device, &manager);
	test_ntc_millicelsius = 33000;
	registers[BCHGCHARGESTATUS] = BIT(1);
	assert(case_charge_step(device, &manager, NULL, 4000) == -ERANGE);
	assert(manager.state == CASE_CHARGE_FAULT);
	assert(manager.fault_cause == CASE_CHARGE_FAULT_NTC_RAW);
	assert(registers[BCHGENABLESET] == 0);

	/* Supplement status remains a fault, even with thermal-pause bit set. */
	start_auto400(device, &manager);
	registers[BCHGCHARGESTATUS] = BIT(6) | BIT(7);
	assert(case_charge_step(device, &manager, NULL, 4000) == -EIO);
	assert(manager.state == CASE_CHARGE_FAULT);
	assert(manager.fault_cause == CASE_CHARGE_FAULT_CHARGER_STATUS);
}

int main(void)
{
	const struct device device = {0};
	struct case_charge_manager manager;
	struct case_power_telemetry power = valid_power();
	char status[96];

	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_get_current(&manager) == 200);
	assert(case_charge_is_automatic(&manager));
	assert(manager.state == CASE_CHARGE_WAIT_COMMAND && disable_count == 1);
	assert(case_charge_step(&device, &manager, &power, 500) == 0);
	assert(manager.state == CASE_CHARGE_WAIT_COMMAND && enable_count == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	assert(manager.state == CASE_CHARGE_WAIT_VBUS);
	assert(case_charge_step(&device, &manager, &power, 1000) == 0);
	assert(case_charge_step(&device, &manager, &power, 2000) == 0);
	assert(manager.state == CASE_CHARGE_QUALIFYING && enable_count == 0);
	assert(case_charge_step(&device, &manager, &power, 3000) == 0);
	assert(manager.state == CASE_CHARGE_ACTIVE && enable_count == 1);
	assert(registers[0x0308] == 37 && registers[0x0309] == 1);
	assert((((unsigned int)registers[0x0308] * 2U) | registers[0x0309]) == 75);
	assert(registers[0x030c] == 8 && registers[0x030f] == 0);
	assert(registers[0x0310] == 171 && registers[0x0311] == 1);
	assert(registers[0x0312] == 157 && registers[0x0313] == 0);
	assert(registers[0x0314] == 101 && registers[0x0315] == 0);
	assert(registers[0x0316] == 88 && registers[0x0317] == 3);
	assert(registers[0x0318] == 102 && registers[0x0319] == 2);
	assert(registers[0x031a] == 105 && registers[0x031b] == 2);
	assert(registers[VBUSINILIM0] == 5);
	case_charge_format_status(&manager, 3000, status, sizeof(status));
	assert(strstr(status, "CHARGING:0s") != NULL);
	assert(strstr(status, "V=00") != NULL);
	assert(case_charge_step(&device, &manager, NULL, 4000) == 0);
	assert(manager.state == CASE_CHARGE_ACTIVE);
	assert(manager.vbus_status == 0x21);

	/* The nPM1300 input-current limiter can legitimately become active during
	 * combined charging and boost. VBUSINSTATUS=0x23 must stay active rather
	 * than being mistaken for a disconnected VBUS source. */
	registers[VBUSINSTATUS] = 0x23;
	assert(case_charge_step(&device, &manager, NULL, 4500) == 0);
	assert(manager.state == CASE_CHARGE_ACTIVE);
	assert(manager.vbus_status == 0x23);
	case_charge_format_status(&manager, 4500, status, sizeof(status));
	assert(strstr(status, "V=23") != NULL);
	registers[VBUSINSTATUS] = 0x21;
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);
	assert(manager.state == CASE_CHARGE_STOPPED && registers[BCHGENABLESET] == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, 5000 + i * 1000) == 0);
	}
	assert(manager.state == CASE_CHARGE_ACTIVE && enable_count == 2);
	registers[BCHGCHARGESTATUS] = BIT(1);
	assert(case_charge_step(&device, &manager, NULL, 8000) == 0);
	assert(manager.state == CASE_CHARGE_FULL && registers[BCHGENABLESET] == 0);
	case_charge_format_status(&manager, 8000, status, sizeof(status));
	assert(!strcmp(status, "FULL:AUTO_OFF"));

	/* Reaching full in combined mode stops only charging and preserves 5 V. */
	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_current(&manager, 200) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	}
	registers[GPIOMODE2] = 0x08;
	registers[GPIOSTATUS] |= BIT(2);
	assert(case_charge_set_boost_expected(&manager, true) == 0);
	registers[BCHGCHARGESTATUS] = BIT(1);
	assert(case_charge_step(&device, &manager, NULL, 4000) == 0);
	assert(manager.state == CASE_CHARGE_FULL);
	assert(registers[BCHGENABLESET] == 0);
	assert(registers[GPIOMODE2] == 0x08);
	assert(registers[GPIOSTATUS] & BIT(2));

	/* A nearly full battery is refused before charger enable. */
	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_current(&manager, 200) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	power.vbat_mv = 4180;
	assert(case_charge_step(&device, &manager, &power, 1000) == 0);
	assert(manager.state == CASE_CHARGE_BLOCKED_HIGH_VBAT && enable_count == 0);
	case_charge_format_status(&manager, 1000, status, sizeof(status));
	assert(!strcmp(status, "BLOCKED:VBAT_HIGH"));
	power = valid_power();

	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_current(&manager, 200) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	}
	registers[VBUSINSTATUS] = 0;
	assert(case_charge_step(&device, &manager, NULL, 4000) == 0);
	assert(manager.state == CASE_CHARGE_WAIT_VBUS &&
	       registers[BCHGENABLESET] == 0);
	assert(manager.start_requested);
	registers[VBUSINSTATUS] = 0x21;
	assert(case_charge_step(&device, &manager, &power, 5000) == 0);
	assert(case_charge_step(&device, &manager, &power, 6000) == 0);
	assert(case_charge_step(&device, &manager, &power, 7000) == 0);
	assert(manager.state == CASE_CHARGE_ACTIVE && enable_count == 2);

	/* A real PMIC/sensor failure remains latched until STOP acknowledges it. */
	registers[BCHGERRSENSOR] = 1;
	assert(case_charge_step(&device, &manager, NULL, 8000) == -EIO);
	assert(manager.state == CASE_CHARGE_FAULT && !manager.start_requested);
	assert(manager.fault_cause == CASE_CHARGE_FAULT_PMIC);
	case_charge_format_status(&manager, 8000, status, sizeof(status));
	assert(strstr(status, "FAULT:PMIC:-5") != NULL);
	assert(case_charge_command(&device, &manager,
				   CASE_CHARGE_COMMAND_START) == -EPERM);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);
	assert(manager.state == CASE_CHARGE_STOPPED);

	/* A die-temperature trip retains the live ADC values before forcing OFF. */
	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_current(&manager, 200) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	}
	registers[0x0333] = BIT(0);
	assert(case_charge_step(&device, &manager, NULL, 4000) == -ERANGE);
	assert(manager.state == CASE_CHARGE_FAULT);
	assert(manager.fault_cause == CASE_CHARGE_FAULT_DIE_TEMP);
	assert(manager.ntc_raw == 512 && manager.die_raw == 465);
	case_charge_format_status(&manager, 4000, status, sizeof(status));
	assert(strstr(status, "FAULT:DIE_TEMP:-34:R512,T465,N00,D01") != NULL);

	/* The independent eight-hour failsafe still forces OFF. */
	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_current(&manager, 200) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	}
	assert(case_charge_step(&device, &manager, NULL,
				manager.deadline_ms) == -ETIMEDOUT);
	assert(manager.state == CASE_CHARGE_FAULT && registers[BCHGENABLESET] == 0);

	assert(write_reg(&device, 0x0602, 0x08) == -EPERM);
	assert(write_reg(&device, 0x0308, 51) == -EPERM);

	/* Reviewed discrete currents and AUTO limits are accepted only while idle. */
	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_get_auto_limit(&manager) == 400);
	assert(case_charge_set_current(&manager, 32) == 0);
	assert(case_charge_set_current(&manager, 50) == 0);
	assert(case_charge_set_current(&manager, 100) == 0);
	assert(case_charge_set_current(&manager, 150) == 0);
	assert(case_charge_set_current(&manager, 200) == 0);
	assert(case_charge_set_current(&manager, 250) == 0);
	assert(case_charge_set_current(&manager, 300) == 0);
	assert(case_charge_set_current(&manager, 400) == 0);
	assert(case_charge_set_current(&manager, 75) == -EINVAL);
	assert(case_charge_set_auto_limit(&manager, 300) == 0);
	assert(case_charge_get_auto_limit(&manager) == 300);
	assert(case_charge_set_current(&manager, 300) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	assert(case_charge_set_current(&manager, 400) == -EBUSY);
	assert(case_charge_set_auto_limit(&manager, 400) == -EBUSY);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	}
	assert(registers[0x0308] == 75 && registers[0x0309] == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);
	assert(case_charge_set_automatic(&manager, true) == 0);
	assert(case_charge_is_automatic(&manager));
	assert(case_charge_get_current(&manager) == 200);

	/* COMBINED AUTO starts at 50 mA, ignores a slope/ADC spike while more than
	 * 8 C below target, raises after 10 cool samples,
	 * reduces immediately on a fast rise, pauses at 58 C while preserving
	 * boost, and resumes at the safe 32 mA floor below 52 C. */
	assert(case_charge_set_auto_limit(&manager, 400) == 0);
	assert(case_charge_set_combined_mode(&manager, true) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, 10000 + i * 1000) == 0);
	}
	assert(manager.current_ma == 50 && manager.automatic_current);
	manager.die_slope_millicelsius = 1200;
	for (int i = 0; i < 9; ++i) {
		assert(case_charge_step(&device, &manager, NULL, 14000 + i * 1000) == 0);
		assert(manager.current_ma == 50);
	}
	assert(case_charge_step(&device, &manager, NULL, 23000) == 0);
	assert(manager.current_ma == 100);
	registers[ADCRESULTTEMPMSB] = 428 >> 2; /* About 55 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((428 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 24000) == 0);
	assert(manager.current_ma == 32);
	assert(case_charge_set_automatic(&manager, false) == -EBUSY);
	assert(case_charge_set_boost_expected(&manager, true) == 0);
	registers[GPIOMODE2] = 0x08;
	registers[GPIOSTATUS] |= BIT(2);
	registers[ADCRESULTTEMPMSB] = 424 >> 2; /* About 58.7 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((424 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 25000) == 0);
	assert(manager.state == CASE_CHARGE_THERMAL_PAUSE);
	assert(manager.current_ma == 32);
	assert(registers[BCHGENABLESET] == 0);
	assert(registers[0x0308] == 8 && registers[0x0309] == 0);
	assert(registers[GPIOMODE2] == 0x08);
	assert(registers[GPIOSTATUS] & BIT(2));
	registers[ADCRESULTTEMPMSB] = 433 >> 2; /* About 51.5 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((433 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 26000) == 0);
	assert(manager.state == CASE_CHARGE_ACTIVE);
	assert(registers[BCHGENABLESET] == 1);
	/* Keep the headphone rail enabled while checking the combined guard.
	 * Boost-off now deliberately returns to the standalone thermal policy. */
	registers[ADCRESULTTEMPMSB] = 415 >> 2; /* Above 65 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((415 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 27000) == -ERANGE);
	assert(manager.state == CASE_CHARGE_FAULT);
	assert(manager.fault_cause == CASE_CHARGE_FAULT_DIE_TEMP);
	assert(registers[BCHGENABLESET] == 0);

	/* A 29.5 C battery may ramp only after ten cool samples. At 30 C the
	 * existing immediate 32 mA derating must still take precedence. */
	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_combined_mode(&manager, true) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	}
	assert(manager.current_ma == 50);
	test_ntc_millicelsius = 29500;
	for (int i = 0; i < 9; ++i) {
		assert(case_charge_step(&device, &manager, NULL, 3000 + i * 1000) == 0);
		assert(manager.current_ma == 50);
	}
	assert(case_charge_step(&device, &manager, NULL, 12000) == 0);
	assert(manager.current_ma == 100);
	test_ntc_millicelsius = 30000;
	assert(case_charge_step(&device, &manager, NULL, 13000) == 0);
	assert(manager.current_ma == 32);
	assert(manager.state == CASE_CHARGE_ACTIVE);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);

	/* Diagnostics must explain a cool, steady AUTO ramp without changing the
	 * existing 10-sample qualification or any power-safety decision. */
	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_auto_limit(&manager, 300) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	}
	manager.current_ma = 150;
	manager.thermal_integral = CONTROL_INTEGRAL_LIMIT;
	registers[ADCRESULTTEMPMSB] = 442 >> 2; /* About 44.3 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((442 & 3) << 4);
	manager.previous_die_millicelsius = case_power_decode_die(442);
	for (int i = 0; i < 9; ++i) {
		assert(case_charge_step(&device, &manager, NULL, 3000 + i * 1000) == 0);
		assert(manager.current_ma == 150);
		assert(manager.auto_target_ma == 200);
		assert(manager.auto_gate == 'W');
		assert(manager.auto_raise_samples == i + 1);
	}
	case_charge_format_status(&manager, 11000, status, sizeof(status));
	assert(strstr(status, "Q=216/200,G=W,J=6000") != NULL);
	assert(strlen(status) < sizeof(status) - 1);
	assert(case_charge_step(&device, &manager, NULL, 12000) == 0);
	assert(manager.current_ma == 200 && manager.auto_gate == 'U');
	assert(manager.auto_raise_samples == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);

	/* Replay the observed 0.3.12 failure: Q=146 at 45.9 C must not turn a
	 * steady 200 mA into 100 mA, and one coarse ADC rise must not turn it
	 * into 32 mA. The 48 C limit still reduces to 150 mA immediately. */
	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_auto_limit(&manager, 200) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	}
	assert(manager.current_ma == 150);
	registers[ADCRESULTTEMPMSB] = 443 >> 2; /* About 43.5 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((443 & 3) << 4);
	manager.previous_die_millicelsius = case_power_decode_die(443);
	manager.thermal_integral = 1500000;
	for (int i = 0; i < 9; ++i) {
		assert(case_charge_step(&device, &manager, NULL, 3000 + i * 1000) == 0);
		assert(manager.current_ma == 150);
		assert(manager.auto_target_ma == 200);
		assert(manager.auto_gate == 'W');
	}
	assert(case_charge_step(&device, &manager, NULL, 12000) == 0);
	assert(manager.current_ma == 200 && manager.auto_gate == 'U');
	assert(case_charge_step(&device, &manager, NULL, 13000) == 0);
	assert(manager.current_ma == 200 && manager.auto_gate == 'K');
	registers[ADCRESULTTEMPMSB] = 440 >> 2; /* About 45.9 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((440 & 3) << 4);
	manager.previous_die_millicelsius = case_power_decode_die(440);
	manager.die_slope_millicelsius = 214;
	manager.thermal_integral = 686000;
	assert(case_charge_step(&device, &manager, NULL, 14000) == 0);
	assert(manager.auto_requested_ma < 150 && manager.current_ma == 200);
	assert(manager.auto_gate == 'K');
	registers[ADCRESULTTEMPMSB] = 442 >> 2; /* About 44.3 C, one ADC rise. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((442 & 3) << 4);
	manager.previous_die_millicelsius = case_power_decode_die(443);
	manager.die_slope_millicelsius = 300;
	assert(case_charge_step(&device, &manager, NULL, 15000) == 0);
	assert(manager.die_slope_millicelsius > AUTO_SLOPE_GUARD_MC);
	assert(manager.current_ma == 200 && manager.auto_fast_rise_samples == 1);
	assert(manager.auto_requested_ma > 150);
	registers[ADCRESULTTEMPMSB] = 437 >> 2; /* About 48.3 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((437 & 3) << 4);
	manager.previous_die_millicelsius = case_power_decode_die(437);
	manager.die_slope_millicelsius = 0;
	assert(case_charge_step(&device, &manager, NULL, 16000) == 0);
	assert(manager.current_ma == 150 && manager.auto_gate == 'B');
	assert(manager.auto_settle_until_ms == 26000);
	registers[ADCRESULTTEMPMSB] = 440 >> 2; /* PI requests only 100 mA. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((440 & 3) << 4);
	manager.previous_die_millicelsius = case_power_decode_die(440);
	manager.die_slope_millicelsius = 0;
	manager.thermal_integral = 686000;
	for (int64_t now = 17000; now < 26000; now += 1000) {
		assert(case_charge_step(&device, &manager, NULL, now) == 0);
		assert(manager.current_ma == 150);
		assert(manager.auto_gate == 'O');
	}
	assert(case_charge_step(&device, &manager, NULL, 26000) == 0);
	assert(manager.current_ma == 100 && manager.auto_gate == 'D');
	assert(manager.state == CASE_CHARGE_ACTIVE);
	/* A genuine NTC limit bypasses the short settling delay immediately. */
	manager.current_ma = 200;
	manager.auto_settle_until_ms = 0;
	registers[ADCRESULTTEMPMSB] = 437 >> 2;
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((437 & 3) << 4);
	manager.previous_die_millicelsius = case_power_decode_die(437);
	assert(case_charge_step(&device, &manager, NULL, 27000) == 0);
	assert(manager.current_ma == 150 && manager.auto_settle_until_ms == 37000);
	test_ntc_millicelsius = 30000;
	assert(case_charge_step(&device, &manager, NULL, 28000) == 0);
	assert(manager.current_ma == 32 && manager.state == CASE_CHARGE_ACTIVE);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);
	/* Three consecutive rises can reduce 200 -> 150 before 48 C, but never
	 * straight to 32 mA. If the die reaches 52 C during the 10 s buffer,
	 * further reduction is allowed immediately. At 56 C, force 32 mA. */
	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_auto_limit(&manager, 200) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	}
	assert(change_active_current(&device, &manager, 200) == 0);
	manager.previous_die_millicelsius = case_power_decode_die(443);
	manager.die_slope_millicelsius = 300;
	for (int i = 0; i < 3; ++i) {
		uint16_t code = 442 - i;
		registers[ADCRESULTTEMPMSB] = code >> 2;
		registers[ADCRESULTLSBS] =
			(registers[ADCRESULTLSBS] & ~(3U << 4)) |
			((code & 3) << 4);
		assert(case_charge_step(&device, &manager, NULL,
					3000 + i * 1000) == 0);
		assert(manager.auto_fast_rise_samples == (i == 2 ? 0 : i + 1));
		assert(manager.current_ma == (i == 2 ? 150 : 200));
	}
	assert(manager.auto_gate == 'B' && manager.auto_settle_until_ms == 15000);
	registers[ADCRESULTTEMPMSB] = 430 >> 2; /* About 53.9 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((430 & 3) << 4);
	manager.previous_die_millicelsius = case_power_decode_die(430);
	manager.die_slope_millicelsius = 0;
	assert(case_charge_step(&device, &manager, NULL, 6000) == 0);
	assert(manager.current_ma < 150 && manager.state == CASE_CHARGE_ACTIVE);
	registers[ADCRESULTTEMPMSB] = 427 >> 2; /* About 56.3 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((427 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 7000) == 0);
	assert(manager.current_ma == 32 && manager.state == CASE_CHARGE_ACTIVE);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);
	test_ntc_millicelsius = 25000;
	assert(case_charge_set_auto_limit(&manager, 400) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power, 29000 + i * 1000) == 0);
	}
	manager.current_ma = 150;
	manager.previous_die_millicelsius = case_power_decode_die(443);
	manager.thermal_integral = 1500000;
	registers[ADCRESULTTEMPMSB] = 443 >> 2;
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((443 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 32000) == 0);
	assert(manager.current_ma == 150 && manager.auto_target_ma == 200);
	assert(manager.auto_gate == 'W');
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);

	/* AUTO LIMIT is a ceiling, not a mode switch after fixed CURRENT 400. */
	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_current(&manager, 400) == 0);
	assert(case_charge_set_auto_limit(&manager, 400) == 0);
	assert(!case_charge_is_automatic(&manager));
	assert(case_charge_set_automatic(&manager, true) == 0);
	assert(case_charge_is_automatic(&manager));

	/* In the new 400 mA AUTO profile, 57 C must not retain 400 mA. A
	 * stationary reading observes each step for 10 s; another rise bypasses
	 * the observation, and the NTC floor remains immediate. */
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power,
					 40000 + i * 1000) == 0);
	}
	assert(change_active_current(&device, &manager, 400) == 0);
	registers[ADCRESULTTEMPMSB] = 426 >> 2; /* About 57 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((426 & 3) << 4);
	manager.previous_die_millicelsius = case_power_decode_die(426);
	assert(case_charge_step(&device, &manager, NULL, 43000) == 0);
	assert(manager.current_ma == 300 && manager.auto_gate == 'B');
	case_charge_format_status(&manager, 43000, status, sizeof(status));
	assert(strstr(status, "I=A300/400") != NULL);
	assert(case_charge_step(&device, &manager, NULL, 44000) == 0);
	assert(manager.current_ma == 300 && manager.auto_gate == 'O');
	assert(case_charge_step(&device, &manager, NULL, 53000) == 0);
	assert(manager.current_ma == 250);
	registers[ADCRESULTTEMPMSB] = 423 >> 2; /* About 59 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((423 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 54000) == 0);
	assert(manager.current_ma == 200);
	registers[ADCRESULTTEMPMSB] = 414 >> 2; /* About 66 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((414 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 55000) == 0);
	assert(manager.current_ma == 32 && manager.state == CASE_CHARGE_ACTIVE);
	registers[ADCRESULTTEMPMSB] = 411 >> 2; /* Above 68 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((411 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 56000) == 0);
	assert(manager.state == CASE_CHARGE_THERMAL_PAUSE);
	assert(registers[BCHGENABLESET] == 0);
	registers[ADCRESULTTEMPMSB] = 423 >> 2; /* Below 60 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((423 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 57000) == 0);
	assert(manager.state == CASE_CHARGE_ACTIVE && manager.current_ma == 32);
	/* The PMIC's 70 C stop indication is a cooling pause in AUTO 400,
	 * not a latched error. Do not resume until both ADC and status recover. */
	registers[0x0333] = BIT(0);
	registers[ADCRESULTTEMPMSB] = 413 >> 2; /* Below 68 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((413 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 58000) == 0);
	assert(manager.state == CASE_CHARGE_THERMAL_PAUSE);
	registers[ADCRESULTTEMPMSB] = 423 >> 2; /* Below 60 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((423 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 59000) == 0);
	assert(manager.state == CASE_CHARGE_THERMAL_PAUSE);
	registers[0x0333] = 0;
	assert(case_charge_step(&device, &manager, NULL, 60000) == 0);
	assert(manager.state == CASE_CHARGE_ACTIVE);
	registers[ADCRESULTTEMPMSB] = 396 >> 2; /* Above 80 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((396 & 3) << 4);
	assert(case_charge_step(&device, &manager, NULL, 61000) == -ERANGE);
	assert(manager.state == CASE_CHARGE_FAULT);
	assert(manager.fault_cause == CASE_CHARGE_FAULT_DIE_TEMP);
	assert(registers[BCHGENABLESET] == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);

	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power,
					 60000 + i * 1000) == 0);
	}
	assert(change_active_current(&device, &manager, 400) == 0);
	test_ntc_millicelsius = 30000;
	assert(case_charge_step(&device, &manager, NULL, 63000) == 0);
	assert(manager.current_ma == 32 && manager.state == CASE_CHARGE_ACTIVE);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);

	/* Sustained rise also bypasses a 400 mA hold before the 52 C band; a
	 * stable temperature just below 50 C must not bounce back to 400 mA. */
	fixture();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i) {
		assert(case_charge_step(&device, &manager, &power,
					 70000 + i * 1000) == 0);
	}
	assert(change_active_current(&device, &manager, 400) == 0);
	registers[ADCRESULTTEMPMSB] = 435 >> 2; /* About 50 C. */
	registers[ADCRESULTLSBS] = (registers[ADCRESULTLSBS] & ~(3U << 4)) |
		((435 & 3) << 4);
	manager.previous_die_millicelsius = case_power_decode_die(435);
	manager.die_slope_millicelsius = 1000;
	for (int i = 0; i < 2; ++i) {
		assert(case_charge_step(&device, &manager, NULL,
					 73000 + i * 1000) == 0);
		assert(manager.current_ma == 400);
	}
	assert(case_charge_step(&device, &manager, NULL, 75000) == 0);
	assert(manager.current_ma == 300 && manager.auto_gate == 'B');
	for (int i = 0; i < 10; ++i) {
		assert(case_charge_step(&device, &manager, NULL,
					 76000 + i * 1000) == 0);
		assert(manager.current_ma == 300);
	}
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);

	/* Only standalone AUTO may enter the guarded 3.00--3.30 V phase.
	 * A fixed-current command cannot accidentally apply 400 mA there. */
	fixture();
	power = valid_power();
	power.vbat_mv = 2990;
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	assert(case_charge_step(&device, &manager, &power, 0) == 0);
	assert(manager.state == CASE_CHARGE_BLOCKED_LOW_VBAT && enable_count == 0);
	case_charge_format_status(&manager, 0, status, sizeof(status));
	assert(!strcmp(status, "BLOCKED:VBAT_LOW"));

	fixture();
	power.vbat_mv = 3260;
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_current(&manager, 400) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	assert(case_charge_step(&device, &manager, &power, 0) == 0);
	assert(manager.state == CASE_CHARGE_BLOCKED_LOW_VBAT && enable_count == 0);

	fixture();
	set_vbat_adc_mv(3260);
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_auto_limit(&manager, 200) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i)
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	assert(manager.state == CASE_CHARGE_ACTIVE && manager.recovery_active);
	assert(manager.current_ma == 50 && manager.auto_gate == 'L');
	set_vbat_adc_mv(3305);
	for (int i = 0; i < 3; ++i)
		assert(case_charge_step(&device, &manager, NULL, 3000 + i * 1000) == 0);
	assert(!manager.recovery_active && manager.current_ma == 100);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_STOP) == 0);

	fixture();
	set_vbat_adc_mv(3260);
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_auto_limit(&manager, 200) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i)
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	assert(case_charge_step(&device, &manager, NULL,
				   2000 + RECOVERY_PROGRESS_MS) == -ERANGE);
	assert(manager.state == CASE_CHARGE_FAULT && !manager.recovery_active);
	assert(registers[BCHGENABLESET] == 0);
	assert(manager.fault_cause == CASE_CHARGE_FAULT_RECOVERY);

	/* A spurious PMIC completion below 3.30 V is not a valid FULL event. */
	fixture();
	set_vbat_adc_mv(3260);
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_auto_limit(&manager, 200) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i)
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	registers[BCHGCHARGESTATUS] = BIT(1);
	assert(case_charge_step(&device, &manager, NULL, 3000) == -EIO);
	assert(manager.state == CASE_CHARGE_FAULT && registers[BCHGENABLESET] == 0);
	assert(manager.fault_cause == CASE_CHARGE_FAULT_RECOVERY);

	/* Reserve USB headroom before the headphone rail is switched on. */
	fixture();
	power = valid_power();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_current(&manager, 400) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; i++)
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	assert(manager.current_ma == 400);
	assert(case_charge_prepare_boost(&device, &manager) == 0);
	assert(manager.current_ma == 100 && manager.boost_expected);
	assert(registers[0x0308] == 25 && registers[GPIOMODE2] == 0x09);
	manager.recovery_active = true;
	assert(case_charge_prepare_boost(&device, &manager) == -EBUSY);
	assert(case_charge_init(NULL, &manager) == -EINVAL);
	assert(case_charge_command(NULL, &manager, CASE_CHARGE_COMMAND_STOP) == -EINVAL);

	/* Same lower battery-NTC limit for admission, run and thermal resume. */
	for (int i = 0; i < 3; ++i) {
		int32_t ntc = i == 0 ? 17000 : i == 1 ? 20000 : 22999;
		fixture(); power = valid_power(); power.ntc_millicelsius = ntc;
		test_ntc_millicelsius = ntc;
		assert(case_charge_init(&device, &manager) == 0);
		assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
		for (int j = 0; j < 3; j++)
			assert(case_charge_step(&device,&manager,&power,j*1000) == 0);
		assert(manager.state == CASE_CHARGE_ACTIVE);
		assert(case_charge_step(&device,&manager,NULL,4000) == 0);
		assert(manager.state == CASE_CHARGE_ACTIVE);
		manager.state = CASE_CHARGE_THERMAL_PAUSE;
		registers[BCHGENABLESET] = 0;
		assert(case_charge_step(&device,&manager,NULL,5000) == 0);
		assert(manager.state == CASE_CHARGE_ACTIVE);
		test_ntc_millicelsius = 16999;
		assert(case_charge_step(&device,&manager,NULL,6000) == -ERANGE);
		assert(manager.state == CASE_CHARGE_FAULT && registers[BCHGENABLESET] == 0);
	}
	fixture(); power = valid_power(); power.ntc_millicelsius = 16999;
	assert(case_charge_init(&device,&manager) == 0);
	assert(case_charge_command(&device,&manager,CASE_CHARGE_COMMAND_START) == 0);
	for (int i=0;i<4;i++) assert(case_charge_step(&device,&manager,&power,i*1000) == 0);
	assert(manager.state == CASE_CHARGE_QUALIFYING && enable_count == 0);
	fixture(); power = valid_power(); power.vbat_mv = 3100;
	set_vbat_adc_mv(3100);
	assert(case_charge_init(&device,&manager) == 0);
	assert(case_charge_command(&device,&manager,CASE_CHARGE_COMMAND_START) == 0);
	for (int i=0;i<3;i++) assert(case_charge_step(&device,&manager,&power,i*1000) == 0);
	assert(manager.state == CASE_CHARGE_ACTIVE && manager.recovery_active && manager.current_ma == 50);
	/* An already running or paused charge must not ignore a voltage collapse. */
	set_vbat_adc_mv(2900);
	assert(case_charge_step(&device,&manager,NULL,4000) == -ERANGE);
	assert(manager.state == CASE_CHARGE_FAULT && registers[BCHGENABLESET] == 0);
	assert(manager.fault_cause == CASE_CHARGE_FAULT_VBAT);
	/* DEBUG/Boost-off must release a previously latched combined budget.
	 * Re-enabling Boost must reserve it again before the rail is enabled. */
	fixture(); power = valid_power();
	assert(case_charge_init(&device, &manager) == 0);
	assert(case_charge_set_auto_limit(&manager, 400) == 0);
	assert(case_charge_set_combined_mode(&manager, true) == 0);
	assert(case_charge_command(&device, &manager, CASE_CHARGE_COMMAND_START) == 0);
	for (int i = 0; i < 3; ++i)
		assert(case_charge_step(&device, &manager, &power, i * 1000) == 0);
	assert(case_charge_prepare_boost(&device, &manager) == 0);
	assert(manager.combined_mode && manager.boost_expected);
	assert(case_charge_set_boost_expected(&manager, false) == 0);
	assert(!manager.combined_mode && !manager.boost_expected);
	assert(standalone_auto_400(&manager));
	for (int i = 3; i < 100; ++i)
		assert(case_charge_step(&device, &manager, NULL, i * 1000) == 0);
	assert(manager.current_ma == 400);
	assert(case_charge_prepare_boost(&device, &manager) == 0);
	assert(manager.current_ma == 100 && manager.combined_mode && manager.boost_expected);
	assert(!standalone_auto_400(&manager));
	registers[GPIOMODE2] = 0x08; registers[GPIOSTATUS] |= BIT(2);
	for (int i = 100; i < 125; ++i)
		assert(case_charge_step(&device, &manager, NULL, i * 1000) == 0);
	assert(manager.current_ma > 100 && manager.current_ma <= 400);
	assert(case_charge_set_boost_expected(&manager, false) == 0);
	registers[GPIOMODE2] = 0x09; registers[GPIOSTATUS] &= ~BIT(2);
	for (int i = 125; i < 220; ++i)
		assert(case_charge_step(&device, &manager, NULL, i * 1000) == 0);
	assert(manager.current_ma == 400);
	test_charge_end_regressions(&device);
	test_usb_dynamic_priority(&device);
	puts("PASS: charge guards, recovery, thermal-pause timeout and completion ordering");
	return 0;
}
