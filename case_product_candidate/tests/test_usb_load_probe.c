#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/device.h>
#include "charge_manager.h"
#include "usb_load_probe.h"
#include "product_policy.h"

/* Real charge manager + real probe, only hardware transactions simulated. */
static uint8_t regs[65536];
static bool boost, physical_usb, fail_restore, bad_current;
static bool lag_suspend_status, lag_resume_status, lag_vsys;
static bool suspend_output_bit_off, normal_output_bit_off;
static unsigned int enables, off_writes, discharge_reads;
static uint8_t vbus_fault_bits;
static uint16_t load_ma = 80, voltage = 3900;
static int32_t ntc = 25000;
void k_sleep(int ms) { assert(ms >= 0); }
int32_t case_power_decode_die(uint16_t code)
{ return 394670 - (int32_t)(((int64_t)code * 3963000) / 5000); }
int case_power_decode_ntc(uint16_t code, uint32_t *ohms, int32_t *mc)
{ if (!code || code >= 1023) return -ERANGE; *ohms = 10000; *mc = ntc; return 0; }
int i2c_write_read(const struct device *d, uint16_t addr, const void *w,
	size_t nw, void *r, size_t nr)
{
	(void)d; assert(addr == 0x6b && nw == 2 && nr == 1);
	const uint8_t *p = w;
	unsigned int reg = ((unsigned int)p[0] << 8) | p[1];
	if (reg == 0x207) regs[reg] =
		(physical_usb ? (((regs[0x203] && !lag_suspend_status &&
		 suspend_output_bit_off) || (!regs[0x203] && normal_output_bit_off)) ? 1 : 33) : 0) |
		(((regs[0x203] && !lag_suspend_status) ||
		  (!regs[0x203] && lag_resume_status)) ? 16 : 0) | vbus_fault_bits;
	*(uint8_t *)r = regs[reg]; return 0;
}
int i2c_write(const struct device *d, const uint8_t *p, uint32_t n, uint16_t a)
{
	(void)d; assert(a == 0x6b && n == 3);
	unsigned int reg = ((unsigned int)p[0] << 8) | p[1];
	if (reg == 0x203 && p[2] == 0 && fail_restore) return -EIO;
	if (reg == 0x305) regs[0x304] = 0;
	else if (reg == 0x300) regs[0x336] = regs[0x337] = 0;
	else regs[reg] = p[2];
	if (reg == 0x304 && p[2]) enables++;
	if (reg == 0x602) { boost = p[2] == 8; regs[0x61e] = boost ? 4 : 0; }
	return 0;
}
int case_power_verify_boost(const struct device *d, bool expected)
{ (void)d; return boost == expected ? 0 : -EPERM; }
int case_power_set_boost(const struct device *d, bool on)
{
	(void)d; boost = on; regs[0x602] = on ? 8 : 9; regs[0x61e] = on ? 4 : 0;
	if (!on) off_writes++;
	return 0;
}
int case_power_force_safe(const struct device *d)
{
	(void)case_power_set_boost(d, false); regs[0x304] = 0;
	if (fail_restore) return -EIO;
	regs[0x203] = 0; return 0;
}
int case_power_output_telemetry_sample(const struct device *d,
	struct case_power_telemetry *p, bool expected)
{
	(void)d;
	if (regs[0x304] || boost != expected) return -EPERM;
	*p = (struct case_power_telemetry){ .vbat_mv = voltage,
		.vsys_mv = physical_usb && (!regs[0x203] || lag_vsys) ? 5000 : voltage - 10,
		.vbus_mv = physical_usb ? 5000 : 0, .vbus_present = physical_usb,
		.ntc_millicelsius = ntc, .die_millicelsius = 27000 };
	return 0;
}
int case_power_boost_telemetry_sample(const struct device *d, struct case_power_telemetry *p)
{ return case_power_output_telemetry_sample(d, p, true); }
int case_power_battery_discharge_sample(const struct device *d, struct case_battery_current_sample *p)
{
	(void)d;
	discharge_reads++;
	if (!regs[0x203] || regs[0x304] || !boost || bad_current) return -EAGAIN;
	*p = (struct case_battery_current_sample){ .vbat_mv = voltage,
		.ibat_status = 4, .ibat_ma = load_ma }; return 0;
}
static const struct device dev;
static struct case_charge_manager charge;
static struct case_usb_probe probe;
static void setup(bool full)
{
	memset(regs, 0, sizeof(regs));
	physical_usb = true; fail_restore = bad_current = false; load_ma = 80;
	lag_suspend_status = lag_resume_status = lag_vsys = false;
	suspend_output_bit_off = true;
	normal_output_bit_off = false;
	vbus_fault_bits = 0;
	voltage = 3900; ntc = 25000;
	regs[0x602] = 9; regs[0x207] = 33;
	regs[0x512] = 128; regs[0x513] = 465 >> 2;
	regs[0x511] = 798 >> 2; regs[0x515] = ((465 & 3) << 4) | (798 & 3);
	assert(case_charge_init(&dev, &charge) == 0);
	if (full) charge.state = CASE_CHARGE_FULL;
	else {
		struct case_power_telemetry p = {.vbat_mv = 3900, .vsys_mv = 5000,
			.vbus_mv = 5000, .vbus_present = true, .ntc_millicelsius = 25000,
			.die_millicelsius = 27000};
		assert(case_charge_command(&dev, &charge, CASE_CHARGE_COMMAND_START) == 0);
		for (int i = 0; i < 3; i++) assert(case_charge_step(&dev, &charge, &p, i*1000) == 0);
		assert(case_charge_prepare_boost(&dev, &charge) == 0);
	}
	assert(case_power_set_boost(&dev, true) == 0);
	case_usb_probe_init(&probe);
	assert(probe.enabled); /* Default-on, including after a fresh boot. */
	enables = off_writes = discharge_reads = 0;
}
static void begin(void)
{
	assert(!case_usb_probe_due(&probe, 3000, true, true));
	assert(!case_usb_probe_due(&probe, 62999, true, true));
	assert(case_usb_probe_due(&probe, 63000, true, true));
	assert(case_usb_probe_begin(&dev, &probe, &charge, 63000) == 0);
	assert(charge.probe_paused && !case_charge_is_active(&charge));
	assert(regs[0x203] == 1 && regs[0x304] == 0 && boost);
	assert(case_charge_step(&dev, &charge, NULL, 64000) == -EBUSY);
}
static void tick(int64_t t)
{ case_usb_probe_step(&dev, &probe, &charge, t, boost, physical_usb, false); }
int main(void)
{
	/* Default-on product behavior, explicit per-boot opt-out, and the
	 * independent USB timings must not change the battery cutoff's 30 s. */
	setup(true);
	assert(probe.enabled);
	probe.enabled = false;
	assert(!case_usb_probe_due(&probe, 3000, true, true));
	assert(!case_usb_probe_due(&probe, 63000, true, true));
	case_usb_probe_init(&probe);
	assert(probe.enabled && CASE_USB_PROBE_WINDOW_MS == 15000);
	assert(CASE_USB_PROBE_MIN_SAMPLES == 10 && CASE_USB_PROBE_MAX_MS == 70000);
	assert(CASE_USB_PROBE_CONFIRM_MS == 45000 && CASE_USB_PROBE_CONFIRM_MIN_SAMPLES == 30);

	/* Require ten independent values even in a short window; insufficient
	 * observations are never converted into a low-load cutoff. */
	for (unsigned int count = 9; count <= 10; ++count) {
		setup(true); begin();
		for (unsigned int i = 0; i < count - 1; ++i) tick(65000 + i * 1000);
		tick(80000); tick(81000);
		assert(!case_usb_probe_active(&probe) && boost && probe.valid == count);
		assert(probe.error == (count < 10 ? -ENODATA : 0));
		assert(probe.blocked == (count < 10));
	}
	/* The longer confirmation requires at least thirty independent values.
	 * Never switch off using the first window's ten-value admission rule. */
	for (unsigned int count = 29; count <= 30; ++count) {
		setup(true); begin(); load_ma = 10;
		for (int t = 65000; t <= 80000; t += 1000) tick(t);
		assert(probe.low_windows == 1 && probe.window_ms == 125000);
		for (unsigned int i = 0; i < count - 1; ++i) tick(81000 + i * 1000);
		tick(125000); tick(126000);
		assert(!case_usb_probe_active(&probe) && probe.valid == count);
		assert(probe.error == (count < 30 ? -ENODATA : 0));
		assert(boost == (count < 30));
		assert(probe.blocked == (count < 30));
	}

	/* Actual 90-min boundary during a high-load probe. Mirror main's hard
	 * cap first: turn Boost off, then abort/restore. Even a positive current
	 * observation cannot re-enable the output or reset the charge deadline. */
	setup(false);
	int64_t charge_deadline = charge.deadline_ms;
	int64_t limit = CASE_PRODUCT_WINDOW_MS;
	assert(case_usb_probe_begin(&dev, &probe, &charge, limit - 10000) == 0);
	tick(limit - 8000);
	assert(probe.current_valid && probe.current_ma == 80 && boost);
	assert(case_product_window_expired(true, limit, limit));
	assert(case_power_set_boost(&dev, false) == 0);
	assert(case_charge_set_boost_expected(&charge, false) == 0);
	case_usb_probe_step(&dev, &probe, &charge, limit, false, true, true);
	assert(!case_usb_probe_active(&probe) && !boost && !regs[0x203]);
	assert(case_charge_is_active(&charge) && charge.deadline_ms == charge_deadline);
	assert(!charge.boost_expected && !charge.combined_mode && !probe.fatal);
	tick(limit + 1000); tick(limit + 2000);
	assert(!boost);
	/* The cap also wins in the new long confirmation window, not just in
	 * the quick first window. Restore must never restart expired Boost. */
	setup(false); charge_deadline = charge.deadline_ms; load_ma = 10;
	assert(case_usb_probe_begin(&dev, &probe, &charge, limit - 30000) == 0);
	for (int t = 2000; t <= 17000; t += 1000) tick(limit - 30000 + t);
	assert(probe.low_windows == 1 && probe.state == CASE_PROBE_WINDOW);
	assert(probe.window_ms > limit && boost);
	assert(case_power_set_boost(&dev, false) == 0);
	assert(case_charge_set_boost_expected(&charge, false) == 0);
	case_usb_probe_step(&dev, &probe, &charge, limit, false, true, true);
	assert(!case_usb_probe_active(&probe) && !boost && !regs[0x203]);
	assert(case_charge_is_active(&charge) && charge.deadline_ms == charge_deadline);

	/* Offline replay of the first samples from the two hardware logs.
	 * The full-earbud log omitted its 30th instantaneous sample when the
	 * old window summary replaced it: mark that point invalid, never invent it.
	 * These replays are regression evidence, not a new hardware qualification. */
	static const unsigned int recorded_ms[] = {
		2112,3158,4203,5249,6295,7341,8387,9433,10479,11525,
		12571,13616,14662,15708,16754,17800,18846,19892,20938,
		21984,23030,24075,25121,26167,27213,28258,29304,30350,
		31396,32442,33487,
	};
	static const uint16_t full_trace[] = {
		36,36,18,142,15,36,8,36,5,5,28,8,13,13,35,70,8,15,39,
		70,140,13,24,13,8,8,8,27,140,0,8,
	};
	setup(true); begin();
	for (unsigned int i = 0; i < sizeof(full_trace)/sizeof(full_trace[0]); ++i) {
		load_ma = full_trace[i]; bad_current = i == 29;
		tick(63000 + recorded_ms[i]);
	}
	static const unsigned int full_tail_ms[] = {
		34533,35579,36625,37671,38717,39763,40809,41855,42901,
		43947,44993,46039,47084,48130,49176,50222,51268,52313,
		53359,54405,55451,56496,57542,58588,59634,60679,61725,62771,
	};
	static const uint16_t full_tail_ma[] = {
		24,9,8,70,8,8,35,19,35,12,8,19,8,8,53,10,14,35,8,8,8,70,35,70,70,14,8,26,
	};
	for (unsigned int i = 0; i < sizeof(full_tail_ma)/sizeof(full_tail_ma[0]); ++i) {
		load_ma = full_tail_ma[i]; bad_current = false;
		tick(63000 + full_tail_ms[i]);
	}
	assert(case_usb_probe_active(&probe) && boost);
	/* The old hardware log ended with RESTORE instead of another IBAT value. */
	bad_current = true; tick(63000 + 63816);
	bad_current = false; tick(63000 + 64862);
	assert(!case_usb_probe_active(&probe) && !boost && !probe.fatal);
	assert(probe.low_windows == 2 && probe.error == 0);
	static const uint16_t charging_trace[] = {
		362,321,330,370,362,361,330,370,321,330,234,370,370,325,361,321,
	};
	setup(false); begin();
	for (unsigned int i = 0; i < sizeof(charging_trace)/sizeof(charging_trace[0]); ++i) {
		load_ma = charging_trace[i]; tick(63000 + recorded_ms[i]);
	}
	tick(63000 + 18846);
	assert(!case_usb_probe_active(&probe) && boost && !probe.fatal);
	assert(probe.error == 0 && probe.valid == 16 && probe.load == 16);

	/* Real 0.5.8 trace: command accepted, VBUS=0x11, battery-like VSYS.
	 * Bit 5 is not proof of headphone power while deliberately suspended. */
	setup(false); begin(); suspend_output_bit_off = true;
	tick(63000);
	assert(probe.state == CASE_PROBE_SETTLE && !probe.fatal && boost);
	tick(65000);
	assert(probe.state == CASE_PROBE_WINDOW && probe.valid == 1 && probe.vbus_status == 0x11);
	assert(!probe.fatal && probe.error == 0);
	assert(case_usb_probe_abort(&dev, &probe, &charge, 66000, true) == 0);
	/* Some units/status timing may retain bit 5; that is also acceptable
	 * when all independent battery-source/current guards are valid. */
	setup(false); suspend_output_bit_off = false; begin();
	tick(65000);
	assert(probe.state == CASE_PROBE_WINDOW && probe.vbus_status == 0x31);
	assert(case_usb_probe_abort(&dev, &probe, &charge, 66000, true) == 0);

	/* Bit 5 remains mandatory in normal USB preflight and restoration. */
	setup(true); normal_output_bit_off = true;
	assert(case_usb_probe_begin(&dev, &probe, &charge, 63000) == -ENOLINK);
	assert(probe.fatal && !boost && discharge_reads == 0);
	assert(probe.fault_phase == 'P' && probe.fault_value == 1);
	tick(68000);
	assert(charge.state == CASE_CHARGE_FAULT);
	setup(false); begin();
	for (int t = 64000; t <= 80000; t += 1000) tick(t);
	assert(probe.state == CASE_PROBE_RESTORE && enables == 0);
	normal_output_bit_off = true; tick(81000);
	assert(probe.state == CASE_PROBE_RESTORE && enables == 0);
	tick(85000);
	assert(probe.fatal && !boost && charge.state == CASE_CHARGE_FAULT);
	assert(probe.fault_phase == 'R' && probe.fault_vbus == 1 && enables == 0);

	/* The new suspended mask must still reject OVP/UV and invalid current. */
	for (unsigned int bit = 4; bit <= 8; bit *= 2) {
		setup(true); begin(); vbus_fault_bits = bit; tick(63000);
		assert(probe.fatal && !boost && discharge_reads == 0);
		assert(probe.fault_value == (0x11 | bit));
	}
	setup(true); begin(); bad_current = true;
	for (int t = 64000; t <= 77000; t += 1000) tick(t);
	assert(!case_usb_probe_active(&probe) && probe.blocked && !probe.fatal);
	assert(boost && !regs[0x203] && charge.state == CASE_CHARGE_FULL);

	/* Main calls step in the SAME iteration as begin. The PMIC has accepted
	 * SUSPEND, but its status/VSYS need not have changed at that instant. */
	setup(false); begin(); lag_suspend_status = lag_vsys = true;
	tick(63000);
	assert(probe.state == CASE_PROBE_SETTLE && !probe.fatal && boost);
	assert(probe.valid == 0 && probe.error == 0 && regs[0x203] == 1);
	assert(discharge_reads == 0);
	lag_suspend_status = lag_vsys = false;
	tick(64000);
	assert(probe.state == CASE_PROBE_SETTLE && probe.valid == 0);
	assert(discharge_reads == 0);
	tick(65000);
	assert(probe.state == CASE_PROBE_WINDOW && probe.valid == 1 && boost);
	assert(case_usb_probe_abort(&dev, &probe, &charge, 66000, true) == 0);

	/* A stuck status is tolerated only BEFORE the deadline, not indefinitely.
	 * Preserve the pre-restore status/phase/voltages for the real CSV diagnosis. */
	setup(true); begin(); lag_suspend_status = true;
	tick(63000); tick(64000);
	assert(!probe.fatal && discharge_reads == 0 && boost);
	tick(65000);
	assert(!case_usb_probe_active(&probe) && probe.fatal && !boost);
	assert(probe.error == -ENOLINK && probe.fault_phase == 'S');
	assert(probe.fault_vbus == 0x21 && probe.fault_reg == 0x0207 && probe.fault_value == 0x21);
	assert(strstr(probe.event, "ST=S V=21 REG=0207 VAL=21"));
	assert(probe.fault_vsys_mv == 3890 && probe.power.vsys_mv == 5000);
	assert(discharge_reads == 0 && !regs[0x203]);

	/* A settled status with a delayed VSYS is not yet proof of battery power. */
	setup(true); begin(); lag_vsys = true;
	tick(63000); tick(64000);
	assert(probe.state == CASE_PROBE_SETTLE && !probe.fatal && discharge_reads == 0);
	lag_vsys = false; tick(65000);
	assert(probe.state == CASE_PROBE_WINDOW && discharge_reads == 1);
	assert(case_usb_probe_abort(&dev, &probe, &charge, 66000, true) == 0);
	setup(true); begin(); lag_vsys = true;
	tick(63000); tick(65000);
	assert(probe.fatal && !boost && probe.error == -ERANGE && discharge_reads == 0);
	assert(probe.fault_phase == 'S' && probe.fault_reg == 0x0514);
	assert(probe.fault_vsys_mv == 5000);

	/* Settling grace is NOT permission to ignore real protections. */
	setup(true); begin(); lag_suspend_status = true; regs[0x336] = 1;
	tick(63000);
	assert(probe.fatal && !boost && discharge_reads == 0);
	assert(probe.fault_reg == 0x0336 && probe.fault_value == 1);
	setup(true); begin(); lag_suspend_status = true; vbus_fault_bits = 4;
	tick(63000);
	assert(probe.fatal && !boost && discharge_reads == 0);
	assert(probe.fault_reg == 0x0207 && probe.fault_value == 0x25);
	setup(true); begin(); lag_suspend_status = true; ntc = 33000;
	tick(63000);
	assert(probe.fatal && !boost && discharge_reads == 0);

	setup(false); int64_t deadline = charge.deadline_ms;
	begin(); for (int t = 64000; t <= 82000; t += 1000) tick(t);
	assert(!case_usb_probe_active(&probe) && !regs[0x203] && boost);
	assert(case_charge_is_active(&charge) && charge.deadline_ms == deadline);
	assert(charge.current_ma <= 100 && enables == 1 && off_writes == 0);
	assert(!case_usb_probe_due(&probe, probe.due_ms - 1, true, true));
	assert(case_usb_probe_due(&probe, probe.due_ms, true, true));
	int64_t due = probe.due_ms;
	assert(!case_usb_probe_due(&probe, due - 200000, false, true));
	assert(!case_usb_probe_due(&probe, due - 199000, true, true));
	assert(probe.due_ms == due); /* A guard transition must not shorten cadence. */

	/* USB restore may lag too: do not resume charge until confirmed, and
	 * preserve the original deadline through these extra supervisor ticks. */
	setup(false); deadline = charge.deadline_ms; begin();
	for (int t = 64000; t <= 80000; t += 1000) tick(t);
	assert(probe.state == CASE_PROBE_RESTORE && enables == 0);
	lag_resume_status = true; tick(81000); tick(82000);
	assert(probe.state == CASE_PROBE_RESTORE && !probe.fatal && boost);
	assert(charge.probe_paused && enables == 0 && !regs[0x203]);
	lag_resume_status = false; tick(83000);
	assert(!case_usb_probe_active(&probe) && case_charge_is_active(&charge));
	assert(enables == 1 && charge.deadline_ms == deadline && probe.error == 0);

	setup(true); begin(); load_ma = 10;
	for (int t = 64000; t <= 82000; t += 1000) tick(t);
	assert(case_usb_probe_active(&probe) && boost && probe.low_windows == 1);
	for (int t = 83000; t <= 95000; t += 1000) tick(t);
	assert(probe.state == CASE_PROBE_WINDOW && boost && !probe.stop_boost);
	for (int t = 96000; t <= 124000; t += 1000) tick(t);
	assert(probe.state == CASE_PROBE_WINDOW && boost && !probe.stop_boost);
	tick(125000);
	assert(probe.state == CASE_PROBE_RESTORE && probe.stop_boost);
	tick(126000);
	assert(!case_usb_probe_active(&probe) && !boost && !regs[0x203]);
	assert(charge.state == CASE_CHARGE_FULL && enables == 0 && off_writes == 1);
	assert(probe.boost_off && !probe.fatal);

	/* One low window followed by pulses with a high majority must KEEP. */
	setup(true); begin(); load_ma = 10;
	for (int t = 64000; t <= 80000; t += 1000) tick(t);
	load_ma = 80;
	for (int t = 81000; t <= 127000; t += 1000) tick(t);
	assert(!case_usb_probe_active(&probe) && boost && !probe.stop_boost);

	/* Duplicate observations do not manufacture enough independent samples. */
	setup(true); begin(); tick(65000);
	for (int i = 0; i < 30; i++) tick(65000);
	assert(probe.valid == 1);
	tick(80000); tick(81000);
	assert(!case_usb_probe_active(&probe) && boost && probe.blocked && probe.error == -ENODATA);

	setup(false); begin(); bad_current = true;
	for (int t = 64000; t <= 77000; t += 1000) tick(t);
	assert(!case_usb_probe_active(&probe) && boost && probe.blocked);
	assert(case_charge_is_active(&charge) && !regs[0x203]);

	setup(false); begin();
	assert(case_usb_probe_abort(&dev, &probe, &charge, 64000, true) == 0);
	assert(!case_usb_probe_active(&probe) && case_charge_is_active(&charge));
	assert(!regs[0x203] && boost && charge.deadline_ms > 64000);

	setup(false); begin(); charge.deadline_ms = 64000; tick(64000);
	assert(!boost && !regs[0x203] && probe.fatal);
	assert(charge.state == CASE_CHARGE_FAULT && charge.error == -ETIMEDOUT);

	setup(false); begin(); physical_usb = false; tick(64000);
	assert(!case_usb_probe_active(&probe) && !boost && !regs[0x203]);
	assert(charge.state == CASE_CHARGE_WAIT_VBUS && charge.start_requested && !probe.fatal);

	setup(true); begin(); fail_restore = true;
	case_usb_probe_step(&dev, &probe, &charge, 64000, true, true, true);
	assert(case_usb_probe_active(&probe));
	tick(69000);
	assert(!case_usb_probe_active(&probe) && probe.fatal && probe.blocked);
	assert(charge.state == CASE_CHARGE_FAULT && !boost);

	setup(false); voltage = 3600;
	assert(case_usb_probe_begin(&dev, &probe, &charge, 63000) == -EAGAIN);
	assert(!case_usb_probe_active(&probe) && !regs[0x203] && !probe.blocked);
	assert(case_charge_is_active(&charge));

	/* A scheduler stall is not a low-load finding and cannot extend the lease. */
	setup(true); begin(); tick(63000 + CASE_USB_PROBE_MAX_MS);
	assert(!case_usb_probe_active(&probe) && !regs[0x203] && boost);
	assert(probe.error == -ECANCELED && !probe.stop_boost);

	/* STOP invalidates the paused charge; a later restore must not restart it. */
	setup(false); begin();
	assert(case_charge_command(&dev, &charge, CASE_CHARGE_COMMAND_STOP) == 0);
	assert(!charge.probe_paused);
	assert(case_usb_probe_abort(&dev, &probe, &charge, 64000, false) == 0);
	assert(charge.state == CASE_CHARGE_STOPPED && !regs[0x304] && enables == 0);

	/* An expired active deadline has priority over a ready sample. */
	setup(false); begin(); charge.deadline_ms = 65000; tick(65000);
	assert(!case_usb_probe_active(&probe) && !boost && !regs[0x203]);
	assert(charge.fault_cause == CASE_CHARGE_FAULT_TIMEOUT && enables == 0);

	/* Hardware faults must abort instead of being misclassified as idle load. */
	setup(true); begin(); regs[0x336] = 1; tick(64000); tick(69000);
	assert(probe.fatal && !boost && !regs[0x203]);
	assert(charge.state == CASE_CHARGE_FAULT);

	setup(true); begin(); ntc = 33000; tick(64000); tick(69000);
	assert(!boost && probe.fatal && charge.state == CASE_CHARGE_FAULT);
	puts("PASS: USB probe source lease, 35mA two windows, cadence, FULL, timeout, invalid data, cancel, unplug and restore failure");
}
