#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/drivers/i2c.h>
#include "usb_load_probe.h"
#include "charge_manager.h"
#include "power_safe.h"
#include "auto_boost.h"

#define SUSPEND 0x0203
#define VBUS_STATUS 0x0207
static int read_byte(const struct device *d, uint16_t reg, uint8_t *v)
{
	const uint8_t a[] = {reg >> 8, reg & 255};
	return i2c_write_read(d, 0x6b, a, 2, v, 1);
}
static int source(const struct device *d, struct case_usb_probe *p, bool suspend)
{
	const uint8_t w[] = {2, 3, suspend ? 1 : 0};
	uint8_t actual = 255;
	p->last_reg = SUSPEND;
	p->last_value = 0xff;
	int rc = i2c_write(d, w, 3, 0x6b);
	if (!rc) rc = read_byte(d, SUSPEND, &actual);
	if (!rc) p->last_value = actual;
	return rc ? rc : actual == (suspend ? 1 : 0) ? 0 : -EIO;
}
static bool safe(const struct case_power_telemetry *v)
{
	return v->vbat_mv >= 3550 && v->vbat_mv <= 4250 &&
		v->vsys_mv >= 3450 && v->vsys_mv <= 5250 &&
		v->ntc_millicelsius >= 17000 && v->ntc_millicelsius <= 32000 &&
		v->die_millicelsius >= 0 && v->die_millicelsius <= 55000 &&
		(!v->vbus_present || (v->vbus_mv >= 4700 && v->vbus_mv <= 5250));
}
static int flags(const struct device *d, struct case_usb_probe *p,
	bool suspended, bool usb, bool transitioning)
{
	uint8_t v;
	p->last_reg = VBUS_STATUS;
	p->last_value = 0xff;
	int rc = read_byte(d, VBUS_STATUS, &v);
	if (rc) return rc;
	p->vbus_status = p->last_value = v;
	/* Never infer headphone power from VBUSOUT while deliberately running
	 * VSYS from the battery. Hardware trace: SUSPEND reports 0x11, not 0x31.
	 * Require the USB output flag only before SUSPEND and after RESTORE.
	 * Suspended operation still requires detected USB, no OVP/UV, matching
	 * suspend state, safe battery-like VSYS and fresh valid discharge IBAT. */
	if (!!(v & 1) != usb || (usb && !suspended && !(v & 32)) ||
	    (v & 12)) return -ENOLINK;
	bool pending = !!(v & 16) != suspended;
	const uint16_t regs[] = {0x0336, 0x0337, 0x0332, 0x0333};
	for (unsigned int i = 0; i < sizeof(regs) / sizeof(regs[0]); ++i) {
		p->last_reg = regs[i];
		p->last_value = 0xff;
		rc = read_byte(d, regs[i], &v);
		if (rc) return rc;
		p->last_value = v;
		if (v) return -ERANGE;
	}
	if (pending) {
		p->last_reg = VBUS_STATUS;
		p->last_value = p->vbus_status;
		return transitioning ? -EAGAIN : -ENOLINK;
	}
	return 0;
}
void case_usb_probe_init(struct case_usb_probe *p)
{
	memset(p, 0, sizeof(*p));
	/* Normal product policy now checks USB loads automatically. PROBE OFF
	 * is a RAM-only opt-out for this boot; all eligibility guards still apply. */
	p->enabled = true;
	p->vbus_status = p->fault_vbus = 0xff;
	p->phase = p->fault_phase = '-';
	p->last_reg = p->fault_reg = 0xffff;
	p->last_value = p->fault_value = 0xff;
}
bool case_usb_probe_active(const struct case_usb_probe *p)
{
	return p->state != CASE_PROBE_IDLE;
}
bool case_usb_probe_due(struct case_usb_probe *p, int64_t now,
	bool eligible, bool usb)
{
	if (!usb) p->blocked = false;
	if (eligible && !p->rail_seen && p->due_ms < now + CASE_USB_PROBE_FIRST_MS)
		p->due_ms = now + CASE_USB_PROBE_FIRST_MS;
	p->rail_seen = eligible;
	return eligible && usb && p->enabled && !p->blocked &&
		!case_usb_probe_active(p) && now >= p->due_ms;
}
static void save_failure(struct case_usb_probe *p)
{
	if (p->fault_saved) return;
	p->fault_saved = true;
	p->fault_phase = p->phase;
	p->fault_vbus = p->vbus_status;
	p->fault_reg = p->last_reg;
	p->fault_value = p->last_value;
	p->fault_vbat_mv = p->power.vbat_mv;
	p->fault_vsys_mv = p->power.vsys_mv;
}
static void restore_requested(struct case_usb_probe *p, int64_t now, int error,
	bool unsafe)
{
	if (error) save_failure(p);
	p->error = error;
	p->blocked |= error != 0 && error != -ECANCELED;
	p->stop_boost |= unsafe;
	p->fatal |= unsafe;
	p->state = CASE_PROBE_RESTORE;
	p->restore_ms = now;
	p->phase = 'R';
	p->current_valid = false;
}
static int restore(const struct device *d, struct case_usb_probe *p,
	struct case_charge_manager *c, int64_t now, bool boost_on)
{
	/* Never enable an output here; only restore the source and, through the
	 * manager's safety path, a previously active charge. */
	bool keep_boost = boost_on && !p->stop_boost;
	int rc = p->stop_boost ? case_power_set_boost(d, false) : 0;
	if (!rc && p->stop_boost) p->boost_off = true;
	if (!rc) rc = source(d, p, false);
	p->power_valid = false;
	if (!rc) rc = case_power_output_telemetry_sample(d, &p->power, keep_boost);
	if (!rc) {
		p->power_valid = true;
		bool usb = p->power.vbus_present;
		rc = flags(d, p, false, usb, false);
		if (!rc && !safe(&p->power)) rc = -ERANGE;
		if (!rc && usb && p->power.vsys_mv + 200 < p->power.vbus_mv)
			rc = -ERANGE; /* A cleared bit alone is not proof of source recovery. */
		/* A real unplug is allowed, but never silently keep the probe Boost
		 * running from battery after leaving this exclusive transaction. */
		if (!rc && !usb && keep_boost) {
			rc = case_power_set_boost(d, false);
			p->stop_boost = true;
			keep_boost = false;
			p->lost_usb = true;
		}
		if (!rc) {
			rc = case_charge_probe_resume(d, c, now, keep_boost,
				usb, !p->fatal);
			/* A confirmed restored source with a charge timeout/guard fault
			 * is not a failed source switch. Preserve that original fault. */
			if (rc && c->state == CASE_CHARGE_FAULT && !c->probe_paused) {
				save_failure(p);
				p->error = rc;
				p->fatal = p->stop_boost = p->blocked = true;
				rc = case_power_force_safe(d);
				p->boost_off = !rc;
			}
		}
	}
	if (!rc) {
		p->state = CASE_PROBE_IDLE;
		p->due_ms = now + CASE_USB_PROBE_INTERVAL_MS;
		/* Retain the decision code and statistics in a single completion event. */
		if (p->error) snprintf(p->event, sizeof(p->event),
			"PROBE RESTORE OK R=%d OFF=%u ST=%c V=%02x REG=%04x VAL=%02x VB=%u VS=%u MS=%lld",
			p->error, p->stop_boost, p->fault_phase, p->fault_vbus,
			p->fault_reg, p->fault_value, (unsigned)p->fault_vbat_mv,
			(unsigned)p->fault_vsys_mv, (long long)(now - p->began_ms));
		else snprintf(p->event, sizeof(p->event),
			"PROBE RESTORE OK R=%d OFF=%u N=%u L=%u I=%u PK=%u VB=%u VS=%u MS=%lld",
			p->error, p->stop_boost, p->valid, p->load, p->mean, p->peak,
			(unsigned)p->power.vbat_mv, (unsigned)p->power.vsys_mv,
			(long long)(now - p->began_ms));
		return 0;
	}
	if (now - p->restore_ms >= CASE_USB_PROBE_RESTORE_MS) {
		if (!p->error) { p->error = rc; save_failure(p); }
		int safe_rc = case_power_force_safe(d);
		p->boost_off = !safe_rc;
		p->fatal = p->stop_boost = p->blocked = true;
		p->state = CASE_PROBE_IDLE;
		c->probe_paused = false;
		c->state = CASE_CHARGE_FAULT;
		c->start_requested = c->boost_expected = c->combined_mode = false;
		c->fault_cause = CASE_CHARGE_FAULT_IO;
		c->error = rc;
		snprintf(p->event, sizeof(p->event),
			"PROBE RESTORE FAIL R=%d ST=%c V=%02x REG=%04x VAL=%02x; OUTPUTS OFF",
			rc, p->fault_phase, p->fault_vbus, p->fault_reg, p->fault_value);
	}
	return rc;
}
int case_usb_probe_begin(const struct device *d, struct case_usb_probe *p,
	struct case_charge_manager *c, int64_t now)
{
	if (case_usb_probe_active(p)) return -EBUSY;
	p->fatal = p->stop_boost = p->lost_usb = p->boost_off = false;
	p->power_valid = p->current_valid = false;
	p->error = 0;
	p->phase = 'P';
	p->fault_phase = '-';
	p->fault_saved = false;
	p->vbus_status = p->fault_vbus = 0xff;
	p->last_reg = p->fault_reg = 0xffff;
	p->last_value = p->fault_value = 0xff;
	p->fault_vbat_mv = p->fault_vsys_mv = 0;
	p->valid = p->load = p->mean = p->peak = 0;
	p->sum = p->low_windows = p->invalid_streak = 0;
	p->began_ms = now;
	p->due_ms = now + CASE_USB_PROBE_INTERVAL_MS;
	int rc = case_power_verify_boost(d, true);
	if (!rc) rc = case_charge_probe_pause(d, c, now);
	/* From here even a failed suspend WRITE may have reached the PMIC. */
	if (!rc) {
		rc = case_power_boost_telemetry_sample(d, &p->power);
		p->power_valid = !rc;
		if (!rc && (!safe(&p->power) || !p->power.vbus_present ||
		    p->power.vbat_mv < 3700)) rc = -EAGAIN;
		if (!rc) rc = flags(d, p, false, true, false);
		if (!rc) rc = source(d, p, true);
		if (!rc) {
			p->state = CASE_PROBE_SETTLE;
			p->phase = 'S';
			p->window_ms = now + CASE_USB_PROBE_SETTLE_MS;
			p->last_sample_ms = now;
			snprintf(p->event, sizeof(p->event), "PROBE START VBAT=%u", (unsigned)p->power.vbat_mv);
			return 0;
		}
	}
	if (c->probe_paused) {
		restore_requested(p, now, rc, rc != -EAGAIN && rc != -EBUSY);
		if (rc == -EAGAIN) p->blocked = false; /* Admission only: retry after charging. */
		(void)restore(d, p, c, now, true);
	} else {
		snprintf(p->event, sizeof(p->event), "PROBE SKIP R=%d", rc);
		p->fatal = c->state == CASE_CHARGE_FAULT;
		p->stop_boost = p->fatal;
	}
	return rc;
}
void case_usb_probe_step(const struct device *d, struct case_usb_probe *p,
	struct case_charge_manager *c, int64_t now, bool boost_on,
	bool physical_usb, bool cancel)
{
	p->current_valid = false;
	if (!case_usb_probe_active(p)) return;
	if (p->state == CASE_PROBE_RESTORE) {
		(void)restore(d, p, c, now, boost_on);
		return;
	}
	if (!boost_on || !physical_usb || cancel ||
	    now - p->began_ms >= CASE_USB_PROBE_MAX_MS ||
	    (c->state == CASE_CHARGE_ACTIVE && now >= c->deadline_ms)) {
		bool timeout = c->state == CASE_CHARGE_ACTIVE && now >= c->deadline_ms;
		restore_requested(p, now, timeout ? -ETIMEDOUT : -ECANCELED,
			timeout);
		if (!physical_usb) p->stop_boost = p->lost_usb = true;
		(void)restore(d, p, c, now, boost_on);
		return;
	}
	int rc = case_power_boost_telemetry_sample(d, &p->power);
	p->power_valid = !rc;
	if (!rc && !safe(&p->power)) rc = -ERANGE;
	bool settling = p->state == CASE_PROBE_SETTLE && now < p->window_ms;
	bool transition_pending = false;
	if (!rc) {
		rc = flags(d, p, true, true, settling);
		transition_pending = rc == -EAGAIN;
	}
	/* During SETTLE, safe VSYS may still be supplied by USB. Never label
	 * that as battery-only and never take IBAT until the full source proof.
	 * All absolute voltage/temperature and PMIC guards above still apply. */
	if (transition_pending && settling) return;
	if (!rc && settling) return;
	if (!rc && (p->power.vsys_mv > p->power.vbat_mv + 200 ||
	    p->power.vbat_mv > p->power.vsys_mv + 200)) {
		p->last_reg = 0x0514; /* VSYS check; engineering values in VB/VS. */
		p->last_value = 0xff;
		rc = -ERANGE;
	}
	if (rc) {
		restore_requested(p, now, rc, true);
		(void)restore(d, p, c, now, boost_on);
		return;
	}
	if (p->state == CASE_PROBE_SETTLE) {
		if (now < p->window_ms) return;
		p->state = CASE_PROBE_WINDOW;
		p->phase = 'M';
		p->window_ms = now + CASE_USB_PROBE_WINDOW_MS;
		p->last_sample_ms = now - 1000;
		snprintf(p->event, sizeof(p->event), "PROBE WINDOW 1");
	}
	if (now - p->last_sample_ms < 1000) return;
	p->last_sample_ms = now;
	struct case_battery_current_sample current;
	rc = case_power_battery_discharge_sample(d, &current);
	if (!rc && (current.ibat_ma > 1000 || current.vbat_mv < 3550 ||
	    current.vbat_mv > 4250)) rc = -ERANGE;
	if (!rc) {
		p->current_valid = true;
		p->current_ma = current.ibat_ma;
		p->invalid_streak = 0;
		p->valid++;
		p->sum += current.ibat_ma;
		if (current.ibat_ma >= CASE_AUTO_BOOST_LOAD_MA) p->load++;
		if (current.ibat_ma > p->peak) p->peak = current.ibat_ma;
		snprintf(p->event, sizeof(p->event),
			"PROBE SAMPLE T=%lld W=%u I=%u VB=%u VS=%u N=%u",
			(long long)(now - p->began_ms), (unsigned)p->low_windows + 1,
			current.ibat_ma, (unsigned)p->power.vbat_mv,
			(unsigned)p->power.vsys_mv, p->valid);
	} else if (++p->invalid_streak >= 10) {
		restore_requested(p, now, rc, false);
		(void)restore(d, p, c, now, boost_on);
		return;
	}
	if (now < p->window_ms) return;
	unsigned int required = p->low_windows ? CASE_USB_PROBE_CONFIRM_MIN_SAMPLES :
		CASE_USB_PROBE_MIN_SAMPLES;
	if (p->valid < required || now > p->window_ms + 5000) {
		restore_requested(p, now, -ENODATA, false);
		(void)restore(d, p, c, now, boost_on);
		return;
	}
	p->mean = p->sum / p->valid;
	if (p->load * 2U > p->valid) {
		restore_requested(p, now, 0, false);
	} else if (++p->low_windows >= 2) {
		p->stop_boost = true;
		restore_requested(p, now, 0, false);
	} else {
		snprintf(p->event, sizeof(p->event), "PROBE LOW WINDOW1 N=%u L=%u MEAN=%u PEAK=%u",
			p->valid, p->load, p->mean, p->peak);
		p->valid = p->load = p->peak = 0;
		p->sum = 0;
		/* Fifteen seconds can establish load quickly; an OFF decision needs
		 * a separate full 45-second confirmation with proportionate coverage. */
		p->window_ms = now + CASE_USB_PROBE_CONFIRM_MS;
	}
}
int case_usb_probe_abort(const struct device *d, struct case_usb_probe *p,
	struct case_charge_manager *c, int64_t now, bool boost_on)
{
	if (!case_usb_probe_active(p)) return 0;
	restore_requested(p, now, -ECANCELED, false);
	return restore(d, p, c, now, boost_on);
}
