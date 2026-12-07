#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/device.h>
#include <zephyr/dfu/mcuboot.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/mgmt/mcumgr/transport/smp_bt.h>
#include <zephyr/mgmt/mcumgr/mgmt/callbacks.h>
#include <zephyr/mgmt/mcumgr/mgmt/mgmt.h>
#include <zephyr/mgmt/mcumgr/grp/img_mgmt/img_mgmt_callbacks.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>

#include "power_safe.h"
#include "power_telemetry.h"
#include "charge_manager.h"
#include "sensor_service.h"
#include "lab_history.h"
#include "auto_boost.h"
#include "low_battery.h"
#include "status_led.h"
#include "status_led_policy.h"
#include "discharge_policy.h"
#include "fuel_gauge.h"
#include "auto_charge_policy.h"
#include "product_runtime.h"
#include "eco_runtime.h"
#include "eco_policy.h"
#include "supervisor_policy.h"
#include "usb_load_probe.h"

/* Callbacks never access I2C. A DFU request aborts the lease in main; the
 * first upload chunk may return BUSY until source restoration finishes. */
static atomic_t probe_exclusive;
static atomic_t probe_dfu_requested;
static enum mgmt_cb_return probe_dfu(uint32_t event,
	enum mgmt_cb_return previous, int32_t *rc, uint16_t *group,
	bool *abort_more, void *data, size_t size)
{
	(void)event; (void)previous; (void)group; (void)abort_more;
	(void)data; (void)size;
	atomic_set(&probe_dfu_requested, 1);
	if (atomic_get(&probe_exclusive)) {
		*rc = MGMT_ERR_EBUSY;
		return MGMT_CB_ERROR_RC;
	}
	return MGMT_CB_OK;
}
static struct mgmt_callback probe_dfu_callback = {
	.callback = probe_dfu, .event_id = MGMT_EVT_OP_IMG_MGMT_DFU_CHUNK,
};

static struct case_event_queue product_events;
static void publish_event_head(void)
{
	struct case_event event;
	char text[96];
	if (case_event_peek(&product_events, &event))
		snprintf(text, sizeof(text), "EV:%u,T=%u,K=%u,V=%d,N=%u,LOST=%u",
			event.sequence, event.uptime_s, event.kind, event.value,
			product_events.count, product_events.lost);
	else snprintf(text, sizeof(text), "EV:EMPTY,N=0,LOST=%u", product_events.lost);
	case_sensor_service_set_events(text);
}

#define I2C_BUS_NODE DT_NODELABEL(i2c1)

static atomic_t restart_advertising;
static atomic_t ble_connected;
static atomic_t radio_closed;
static struct bt_conn *active_conn;
K_MUTEX_DEFINE(active_conn_lock);

static void disconnect_active(void)
{
	struct bt_conn *conn;
	k_mutex_lock(&active_conn_lock, K_FOREVER);
	conn = active_conn ? bt_conn_ref(active_conn) : NULL;
	k_mutex_unlock(&active_conn_lock);
	if (conn) {
		(void)bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
		bt_conn_unref(conn);
	}
}

static bool boost_preflight_valid(const struct case_power_telemetry *power)
{
	return power && power->vbat_mv >= 3200 && power->vbat_mv <= 4250 &&
		power->vsys_mv >= 3200 && power->vsys_mv <= 5250 &&
		power->ntc_millicelsius >= 15000 &&
		power->ntc_millicelsius <= 40000 &&
		power->die_millicelsius >= 0 &&
		power->die_millicelsius <= 55000 &&
		(!power->vbus_present ||
		 (power->vbus_mv >= 4700 && power->vbus_mv <= 5250));
}

static bool battery_boost_start_valid(const struct case_power_telemetry *power)
{
	/* Do not allow a fresh battery-only boost below the Ship threshold.
	 * A running boost has its own three-sample stop decision. */
	return boost_preflight_valid(power) && !power->vbus_present &&
		power->vbat_mv >= CASE_LOW_BATTERY_SHIP_MV &&
		power->vsys_mv >= CASE_LOW_BATTERY_SHIP_MV;
}

static const char *charge_short_state(const struct case_charge_manager *charger)
{
	if (charger->probe_paused) return "PAUSE";
	if (case_charge_is_active(charger)) return "ON";
	if (charger->state == CASE_CHARGE_THERMAL_PAUSE) return "PAUSE";
	if (charger->start_requested) return "ARMED";
	if (charger->state == CASE_CHARGE_FULL) return "FULL";
	if (charger->state == CASE_CHARGE_BLOCKED_HIGH_VBAT) return "BLOCKED";
	if (charger->state == CASE_CHARGE_FAULT) return "FAULT";
	return "OFF";
}

static const struct bt_data advertising_data[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, SMP_BT_SVC_UUID_VAL),
};

static const struct bt_data scan_response[] = {
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME,
		sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static int advertise(void)
{
	return bt_le_adv_start(BT_LE_ADV_CONN_FAST_2,
		advertising_data, ARRAY_SIZE(advertising_data),
		scan_response, ARRAY_SIZE(scan_response));
}

static void connected(struct bt_conn *conn, uint8_t err)
{
	ARG_UNUSED(conn);
	if (err) {
		printk("BLE connection failed: %u\n", err);
	} else {
		k_mutex_lock(&active_conn_lock, K_FOREVER);
		active_conn = bt_conn_ref(conn);
		k_mutex_unlock(&active_conn_lock);
		atomic_set(&ble_connected, 1);
		printk("BLE connected\n");
		if (atomic_get(&radio_closed)) disconnect_active();
	}
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	k_mutex_lock(&active_conn_lock, K_FOREVER);
	if (active_conn == conn) {
		bt_conn_unref(active_conn);
		active_conn = NULL;
	}
	k_mutex_unlock(&active_conn_lock);
	atomic_set(&ble_connected, 0);
	printk("BLE disconnected: %u\n", reason);
}

static void recycled(void)
{
	if (!atomic_get(&radio_closed)) atomic_set(&restart_advertising, 1);
}

BT_CONN_CB_DEFINE(connection_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
	.recycled = recycled,
};

int main(void)
{
	const struct device *const i2c = DEVICE_DT_GET(I2C_BUS_NODE);
	struct case_charge_manager charger;
	struct case_usb_probe usb_probe;
	case_usb_probe_init(&usb_probe);
	mgmt_callback_register(&probe_dfu_callback);
	bool warm_boot = case_runtime_boot();
	int watchdog_rc = case_runtime_watchdog_start();
	if (watchdog_rc) {
		(void)case_power_force_safe(i2c);
		printk("FATAL: watchdog unavailable %d; USB DFU only\n", watchdog_rc);
		return 0;
	}
	bool usb_wake_ready = case_eco_usb_init();
	if (case_runtime_recovery()) case_runtime_hold_safe(i2c);
	printk("Case product candidate %s starting\n", CONFIG_MCUBOOT_IMGTOOL_SIGN_VERSION);
	printk("Boot policy: charger OFF, boost OFF, product mode ON, debug OFF\n");

	if (!device_is_ready(i2c) || case_power_force_safe(i2c)) {
		printk("FATAL: safe power state could not be confirmed\n");
		return 0;
	}
	if (case_charge_init(i2c, &charger)) {
		printk("FATAL: charger OFF state could not be confirmed\n");
		return 0;
	}
	bool led_available = case_status_led_init(i2c) == 0;
	if (!led_available) printk("status LED unavailable; power policy unchanged\n");
	int current_monitor_rc = case_power_enable_battery_current_monitor(i2c);
	if (current_monitor_rc) {
		/* Current is diagnostic only; retain the tested power policy. */
		printk("IBAT monitor unavailable: %d\n", current_monitor_rc);
	}

	int sensors_rc = case_sensors_init();
	if (!usb_wake_ready) printk("ECO USB wake unavailable; retain one-second supervision\n");
	if (sensors_rc) {
		printk("motion sensor unavailable: %d; power/BLE remain operational\n", sensors_rc);
		case_event_add(&product_events, 0, CASE_EVENT_SENSOR_ERROR, sensors_rc);
	}

	int rc = bt_enable(NULL);
	if (rc) {
		printk("FATAL: Bluetooth initialization failed: %d\n", rc);
		return 0;
	}
	bool radio_sleeping = false;
	unsigned int radio_failures = 0;

	struct case_power_telemetry power;
	static struct case_fuel_gauge fuel_gauge;
	if (warm_boot && case_retained.gauge_size)
		(void)case_fuel_gauge_restore(&fuel_gauge, case_retained.gauge,
			case_retained.gauge_size, case_retained.anchor, case_retained.vbat_mv);
	bool power_valid = false;
	bool sensors_enabled = true;
	bool boost_on = false;
	bool boost_continuous = false;
	bool combined_requested = false;
	struct case_auto_boost auto_boost;
	case_auto_boost_init(&auto_boost);
	struct case_low_battery low_battery;
	case_low_battery_reset(&low_battery);
	int64_t next_ship_attempt_ms = 0;
	bool auto_charge_enabled = true;
	bool auto_charge_attempted = false;
	uint8_t vbus_absent_samples = 0;
	bool eco_mode = !case_retained.always;
	bool debug_mode = false;
	bool sensor_mode = false;
	/* Product policy is the default; debug is deliberately RAM-only. */
	bool product_mode = true;
	bool product_window = false;
	bool product_boost_owned = false;
	enum case_boost_source product_boost_source = CASE_BOOST_NONE;
	bool product_fault = false;
	bool low_battery_led_fault = false;
	bool product_open_latched = true;
	int64_t product_deadline_ms = 0;
	int64_t product_next_periodic_ms = 24LL * 60 * 60 * 1000;
	bool lid_closed = false;
	int hall_candidate = -1;
	unsigned int hall_stable = 0;
	int64_t next_history_ms = 0;
	int last_history_state = -1;
	bool last_history_boost = false;
	/* The 512-entry history is larger than Zephyr's 4 KiB main stack.
	 * Keep it in static RAM; never allocate it in main's stack frame. */
	static struct case_history history;
	case_history_init(&history);
	int64_t boost_deadline_ms = 0;
	int64_t next_extra_sample_ms = 0;
	int64_t next_checkpoint_ms = 10000;
	int64_t next_event_publish_ms = 0;
	int64_t next_motion_event_ms = 0;
	bool previous_lid_closed = false;
	int probe_hall_start = -1;
	int previous_event_charge = -1;
	bool previous_event_boost = false;
	uint32_t previous_fault = case_retained.last_fault;
	unsigned int profile_failures = 0;
	uint8_t power_sample_misses = 0, fault_ship_attempts = 0;
	int64_t next_fault_ship_ms = 0;
	int64_t next_low_battery_sample_ms = 0;
	case_event_add(&product_events, 0, CASE_EVENT_BOOT, case_retained.reset_cause);
	rc = case_power_telemetry_sample(i2c, &power);
	if (rc) {
		printk("FATAL: initial power telemetry failed: %d\n", rc);
		(void)bt_disable();
		return 0;
	}
	case_sensor_service_set_power(&power);
	(void)case_sensors_sample_hall();
	lid_closed = case_sensors_hall_level() == 0;
	previous_lid_closed = lid_closed;
	atomic_set(&radio_closed, eco_mode && lid_closed);
	case_sensor_service_set_debug(false);
	case_sensor_service_set_sensor_mode(false);
	power_valid = true;

	rc = eco_mode && lid_closed ? 0 : advertise();
	if (rc) {
		printk("FATAL: advertising failed: %d\n", rc);
		return 0;
	}

	/* Report the image as confirmed only after PMIC, sensors and BLE are ready.
	 * The installed MCUboot uses overwrite-only mode: this does NOT provide
	 * automatic rollback if a newly uploaded image fails to boot. */
	rc = boot_write_img_confirmed();
	printk("SAFE READY; BLE=%s; image confirm rc=%d\n",
	       CONFIG_BT_DEVICE_NAME, rc);

	while (true) {
		int64_t now = k_uptime_get();
		char charge_status[96];
		char control_status[96];
		char command[32];
		uint16_t observed_ibat_ma = 0;
		bool observed_ibat_valid = false;
		uint16_t gauge_vbat_mv = 0;
		int32_t gauge_ntc_millicelsius = 0;
		bool gauge_charging = false;
		rc = 0;
		if (product_mode && !product_window && !product_fault &&
		    now >= product_next_periodic_ms) {
			/* The 24-hour retry is independent of the lid. The same guarded
			 * power path decides whether Boost may actually start. */
			product_window = true;
			product_deadline_ms = now + CASE_PRODUCT_WINDOW_MS;
			product_next_periodic_ms = now + 24LL * 60 * 60 * 1000;
			case_sensor_service_set_command_result("OK:PRODUCT DAILY WINDOW");
		}
		/* Three consecutive one-second observations avoid changing radio
		 * state on a single noisy Hall sample. An invalid input leaves the
		 * radio available rather than silently inferring a closed lid. */
		int hall_level = case_sensors_hall_level();
		if (hall_level < 0) {
			if (sensor_mode) {
				sensor_mode = false;
				case_sensor_service_set_sensor_mode(false);
			}
			hall_candidate = -1;
			hall_stable = 0;
			/* An invalid Hall sample must not manufacture an opening edge. */
			product_open_latched = true;
			if (eco_mode && lid_closed) {
				lid_closed = false;
				atomic_set(&radio_closed, 0);
				atomic_set(&restart_advertising, 1);
			}
		} else {
			if (hall_candidate == hall_level) {
				if (hall_stable < 3) hall_stable++;
			} else {
				hall_candidate = hall_level;
				hall_stable = 1;
			}
			if (hall_stable >= 3)
				case_auto_boost_lid(&auto_boost, now, hall_level == 1);
			if (hall_stable >= 3 && hall_level == 0 && sensor_mode) {
				sensor_mode = false;
				case_sensor_service_set_sensor_mode(false);
			}
			if (product_mode && hall_stable >= 3) {
				if (hall_level == 0) product_open_latched = false;
				else if (!product_open_latched) {
					product_open_latched = true;
					if (!product_window && !product_fault) {
						product_window = true;
						product_deadline_ms = now + CASE_PRODUCT_WINDOW_MS;
						product_next_periodic_ms = now + 24LL * 60 * 60 * 1000;
						case_sensor_service_set_command_result(
							"OK:PRODUCT WINDOW 90MIN");
					}
				}
			}
			if (eco_mode && hall_stable >= 3 && lid_closed != (hall_level == 0)) {
				lid_closed = hall_level == 0;
				atomic_set(&radio_closed, lid_closed);
				if (lid_closed) {
					atomic_set(&restart_advertising, 0);
					(void)bt_le_adv_stop();
					disconnect_active();
					next_history_ms = now;
					last_history_state = -1;
				} else {
					atomic_set(&restart_advertising, 1);
				}
			}
		}
		if (product_mode && !product_fault && hall_level < 0) {
			/* Lid-controlled operation must not continue for 90 minutes
			 * on an invalid input. Leave Case charging independent. */
			int off_rc = product_boost_owned ?
				case_power_set_boost(i2c, false) : 0;
			if (off_rc) {
				(void)case_power_force_safe(i2c);
				(void)bt_disable();
				return 0;
			}
			if (product_boost_owned) {
				boost_on = false;
				boost_continuous = false;
				product_boost_owned = false;
			}
			if (auto_boost.running) case_auto_boost_fault(&auto_boost);
			combined_requested = false;
			(void)case_charge_set_boost_expected(&charger, false);
			product_window = false;
			product_fault = true;
			case_sensor_service_set_command_result("ERR:PRODUCT HALL; OFF");
		}
		if (case_power_verify_boost(i2c, boost_on)) {
			printk("FATAL: BOOST_EN state mismatch\n");
			(void)case_power_force_safe(i2c);
			(void)bt_disable();
			return 0;
		}
		if (boost_on && boost_deadline_ms > 0 && now >= boost_deadline_ms) {
			rc = case_power_set_boost(i2c, false);
			boost_on = false;
			boost_continuous = false;
			boost_deadline_ms = 0;
			case_sensor_service_set_command_result(
				rc ? "ERR:BOOST_AUTO_OFF" : "OK:BOOST_AUTO_OFF");
		}
		/* This hard cap precedes probe handling and wins even when a load is
		 * confirmed or a measurement is still in flight. Restore may resume
		 * Case charging, never re-enable the expired headphone supply. */
		if (case_product_window_expired(product_window, now, product_deadline_ms)) {
			int off_rc = product_boost_owned ?
				case_power_set_boost(i2c, false) : 0;
			if (off_rc) {
				(void)case_power_force_safe(i2c);
				(void)bt_disable();
				return 0;
			}
			if (product_boost_owned) {
				boost_on = false;
				boost_continuous = false;
				product_boost_owned = false;
			}
			if (auto_boost.running)
				case_auto_boost_stopped(&auto_boost, now,
						CASE_AUTO_BOOST_TIME_LIMIT);
			combined_requested = false;
			(void)case_charge_set_boost_expected(&charger, false);
			product_window = false;
			case_sensor_service_set_command_result("OK:PRODUCT 90MIN OFF");
		}
		/* Resume USB before any potentially slow BLE restart. USB attach
		 * events wake the semaphore, and its physical level is also checked. */
		if (usb_wake_ready && (case_eco_usb_present() || !eco_mode || !lid_closed))
			(void)case_eco_usb_set_idle(false);
		if (!atomic_get(&radio_closed) && radio_sleeping) {
			int wake_rc = bt_enable(NULL);
			if (!wake_rc || bt_is_ready()) {
				radio_sleeping = false;
				(void)case_radio_failed(&radio_failures, true);
				atomic_set(&restart_advertising, 1);
			} else {
				case_runtime_fault(7);
				printk("Bluetooth wake failed: %d; USB and power protection remain active\n", wake_rc);
				if (case_radio_failed(&radio_failures, false))
					case_runtime_hold_safe(i2c);
			}
		}
		/* With one connection slot, connectable advertising must wait until
		 * the active link is gone. recycled() requests a restart when its
		 * connection object becomes available again. */
		if (case_radio_can_advertise(radio_sleeping,
			atomic_get(&radio_closed), atomic_get(&ble_connected)) &&
		    atomic_cas(&restart_advertising, 1, 0)) {
			rc = advertise();
			printk("advertising restart rc=%d\n", rc);
			if (rc && rc != -EALREADY && !atomic_get(&ble_connected)) {
				atomic_set(&restart_advertising, 1);
				case_runtime_fault(7);
				if (case_radio_failed(&radio_failures, false))
					case_runtime_hold_safe(i2c);
			} else (void)case_radio_failed(&radio_failures, true);
		}
		if (case_sensor_service_take_command(command, sizeof(command))) {
			int command_rc = 0;
			char result[96];

			int probe_abort_rc = 0;
			if (case_usb_probe_active(&usb_probe) && strcmp(command, "PROBE STATUS") &&
			    strcmp(command, "STATUS") && strcmp(command, "USB STATUS") &&
			    strcmp(command, "PROBE NOW")) {
				probe_abort_rc = case_usb_probe_abort(i2c, &usb_probe, &charger,
					now, boost_on);
				if (probe_abort_rc) {
					(void)case_power_force_safe(i2c);
					(void)case_charge_command(i2c, &charger, CASE_CHARGE_COMMAND_STOP);
					usb_probe.state = CASE_PROBE_IDLE;
					usb_probe.blocked = true;
					boost_on = boost_continuous = product_boost_owned = false;
					combined_requested = product_window = auto_charge_enabled = false;
					product_fault = true;
				} else if (usb_probe.boost_off) {
					boost_on = boost_continuous = product_boost_owned = false;
					combined_requested = false;
					if (!usb_probe.lost_usb) product_window = false;
				}
				if (usb_probe.fatal) product_fault = true;
				atomic_set(&probe_exclusive, 0);
				fuel_gauge.last_sample_ms = now; /* No integration across source switch. */
			}
			if (probe_abort_rc) {
				command_rc = probe_abort_rc;
				snprintf(result, sizeof(result), "ERR:PROBE RESTORE; OUTPUTS OFF");
			} else if (!strcmp(command, "USB STATUS")) {
				snprintf(result, sizeof(result),
					"OK:USB STATUS LIM=%u CC=%02x N=%u VB=%u FRESH=%u IP=%u C=%u G=%c",
					charger.usb_input_limit_ma, charger.usb_cc_status,
					charger.usb_high_samples, charger.input_vbus_mv,
					charger.input_voltage_valid && now >= charger.input_voltage_ms &&
						now - charger.input_voltage_ms <= 2000,
					charger.input_paused, charger.current_ma, charger.auto_gate);
			} else if (!strcmp(command, "PROBE STATUS")) {
				snprintf(result, sizeof(result), "OK:PROBE STATUS EN=%u S=%u B=%u N=%u L=%u I=%u PK=%u R=%d ST=%c V=%02x REG=%04x VAL=%02x",
					usb_probe.enabled, usb_probe.state, usb_probe.blocked,
					usb_probe.valid, usb_probe.load, usb_probe.mean, usb_probe.peak, usb_probe.error,
					usb_probe.fault_phase, usb_probe.fault_vbus, usb_probe.fault_reg, usb_probe.fault_value);
			} else if (!strcmp(command, "PROBE OFF")) {
				usb_probe.enabled = false;
				snprintf(result, sizeof(result), "OK:PROBE OFF; 90MIN WINDOW UNCHANGED");
			} else if (!strcmp(command, "PROBE NOW")) {
				if (!product_mode || !product_window || !product_boost_owned ||
				    product_boost_source != CASE_BOOST_USB || !boost_on ||
				    usb_probe.blocked || atomic_get(&probe_dfu_requested) ||
				    case_usb_probe_active(&usb_probe)) command_rc = -EBUSY;
				else { usb_probe.enabled = true; usb_probe.due_ms = now; usb_probe.rail_seen = true; }
				snprintf(result, sizeof(result), command_rc ? "ERR:PROBE NOW BUSY" : "OK:PROBE NOW REQUESTED");
			} else if (!strcmp(command, "EVENTS STATUS") || !strcmp(command, "EVENTS NEXT")) {
				publish_event_head();
				snprintf(result, sizeof(result), "OK:EVENTS N=%u LOST=%u",
					product_events.count, product_events.lost);
			} else if (!strncmp(command, "EVENTS ACK ", 11)) {
				unsigned int seq; char extra;
				bool parsed = sscanf(command + 11, "%u%c", &seq, &extra) == 1;
				bool ack = parsed && case_event_ack(&product_events, seq);
				command_rc = ack ? 0 : -EINVAL;
				snprintf(result, sizeof(result), "%s:EVENTS ACK", ack ? "OK" : "ERR");
				publish_event_head();
			} else if (!debug_mode && strcmp(command, "DEBUG ON") &&
			    strcmp(command, "MODE ALWAYS") &&
			    strcmp(command, "MODE ECO") &&
			    strcmp(command, "SENSOR MODE ON") &&
			    strcmp(command, "SENSOR MODE OFF") &&
			    strcmp(command, "STATUS")) {
				command_rc = -EACCES;
				snprintf(result, sizeof(result), "ERR:DEBUG REQUIRED");
			} else if (!strcmp(command, "DEBUG ON")) {
				int off_rc = product_boost_owned ?
					case_power_set_boost(i2c, false) : 0;
				if (off_rc) {
					(void)case_power_force_safe(i2c);
					(void)bt_disable();
					return 0;
				}
				if (product_boost_owned) {
					boost_on = false;
					boost_continuous = false;
					power_valid = false;
				}
				combined_requested = false;
				case_auto_boost_disable(&auto_boost);
				(void)case_charge_set_boost_expected(&charger, false);
				product_mode = false;
				product_window = false;
				product_boost_owned = false;
				product_fault = false;
				eco_mode = false;
				lid_closed = false;
				debug_mode = true;
				sensor_mode = false;
				case_sensor_service_set_debug(true);
				case_sensor_service_set_sensor_mode(false);
				atomic_set(&radio_closed, 0);
				atomic_set(&restart_advertising, 1);
				snprintf(result, sizeof(result), "OK:DEBUG ON; CHARGE UNCHANGED");
			} else if (!strcmp(command, "DEBUG OFF")) {
				if (boost_on || auto_boost.enabled || combined_requested ||
				    case_sensors_extra_is_enabled())
					command_rc = -EBUSY;
				else {
					debug_mode = false;
					sensor_mode = false;
					case_sensor_service_set_debug(false);
					case_sensor_service_set_sensor_mode(false);
					product_mode = true;
					product_window = false;
					product_fault = false;
					product_open_latched = true;
					product_next_periodic_ms = now + 24LL * 60 * 60 * 1000;
					eco_mode = !case_retained.always;
					auto_charge_enabled = true;
				}
				snprintf(result, sizeof(result), command_rc ?
					"ERR:DEBUG OFF; TURN BOOST OFF" :
					"OK:DEBUG OFF; PRODUCT ON");
			} else if (debug_mode && !strncmp(command, "PRODUCT ", 8)) {
				command_rc = -EINVAL;
				snprintf(result, sizeof(result), "ERR:USE DEBUG OFF");
			} else if (product_mode && (!strcmp(command, "CHARGE ON") ||
			    !strcmp(command, "CHARGE OFF") ||
			    !strncmp(command, "CURRENT ", 8) ||
			    !strncmp(command, "AUTO LIMIT ", 11) ||
			    !strncmp(command, "BOOST ", 6) ||
			    !strncmp(command, "COMBINED ", 9) ||
			    !strncmp(command, "AUTO CHARGE ", 12) ||
			    !strncmp(command, "BOOST AUTO ", 11) ||
			    !strcmp(command, "EXTRA ON"))) {
				command_rc = -EBUSY;
				snprintf(result, sizeof(result), "ERR:PRODUCT ACTIVE; DEBUG ON");
			} else if (!strcmp(command, "PRODUCT ON")) {
				if (product_mode || boost_on || auto_boost.enabled ||
				    combined_requested || case_sensors_extra_is_enabled())
					command_rc = -EBUSY;
				else if (hall_level != 1 || hall_stable < 3)
					command_rc = -EAGAIN;
				else if (case_charge_is_active(&charger) ?
					 (charger.vbat_mv < CASE_LOW_BATTERY_SHIP_MV ||
					  charger.vbat_mv > 4250 ||
					  charger.ntc_millicelsius < 15000 ||
					  charger.ntc_millicelsius > 40000 ||
					  charger.die_millicelsius < 0 ||
					  charger.die_millicelsius > 55000 ||
					  charger.recovery_active) :
					 (!power_valid || !boost_preflight_valid(&power) ||
					  (!power.vbus_present &&
					   !battery_boost_start_valid(&power))))
					command_rc = -ERANGE;
				if (!command_rc) {
					product_mode = true;
					product_window = true;
					product_fault = false;
					product_open_latched = true;
					product_deadline_ms = now + CASE_PRODUCT_WINDOW_MS;
					eco_mode = true;
					sensors_enabled = true;
					auto_charge_enabled = true;
					if (!case_charge_is_active(&charger) &&
					    !charger.start_requested &&
					    charger.state != CASE_CHARGE_FAULT)
						auto_charge_attempted = false;
				}
				snprintf(result, sizeof(result), command_rc ?
					"ERR:PRODUCT ON:%d" : "OK:PRODUCT ON 90MIN",
					command_rc);
			} else if (!strcmp(command, "PRODUCT OFF")) {
				if (product_boost_owned) {
					command_rc = case_power_set_boost(i2c, false);
					if (command_rc && case_power_force_safe(i2c)) {
						(void)bt_disable();
						return 0;
					}
					boost_on = false;
					boost_continuous = false;
					power_valid = false;
				}
				combined_requested = false;
				if (auto_boost.running) case_auto_boost_disable(&auto_boost);
				(void)case_charge_set_boost_expected(&charger, false);
				product_mode = false;
				product_window = false;
				product_boost_owned = false;
				product_fault = false;
				eco_mode = false;
				lid_closed = false;
				atomic_set(&radio_closed, 0);
				atomic_set(&restart_advertising, 1);
				snprintf(result, sizeof(result), command_rc ?
					"ERR:PRODUCT OFF:%d" : "OK:PRODUCT OFF; CHARGE UNCHANGED",
					command_rc);
			} else if (!strcmp(command, "HELP")) {
				snprintf(result, sizeof(result),
					 "HELP1: CHARGE ON/OFF; CURRENT AUTO/32..400; AUTO LIMIT n; HELP2");
			} else if (!strcmp(command, "HELP2")) {
				snprintf(result, sizeof(result),
					 "HELP2: BOOST 10/60/300/ON/OFF; COMBINED ON/OFF; HELP3");
			} else if (!strcmp(command, "HELP3")) {
				snprintf(result, sizeof(result),
					 "HELP3: SENSORS ON/OFF; EXTRA ON/OFF; STATUS; ALL OFF; HELP4");
			} else if (!strcmp(command, "HELP4")) {
				snprintf(result, sizeof(result),
					 "HELP4: MODE ALWAYS/ECO; LOG STATUS/NEXT/ACK n; HELP5");
			} else if (!strcmp(command, "HELP5")) {
				snprintf(result, sizeof(result),
					 "HELP5: BOOST AUTO ON/OFF; PRODUCT ON/OFF (90min lid window)");
			} else if (!strcmp(command, "MODE ALWAYS")) {
				eco_mode = false;
				lid_closed = false;
				atomic_set(&radio_closed, 0);
				atomic_set(&restart_advertising, 1);
				snprintf(result, sizeof(result), "OK:MODE ALWAYS");
				case_retained.always = 1; case_state_commit(&case_retained);
			} else if (!strcmp(command, "MODE ECO")) {
				if (hall_level != 1 || hall_stable < 3) command_rc = -EAGAIN;
				else {
					eco_mode = true;
					case_retained.always = 0; case_state_commit(&case_retained);
				}
				snprintf(result, sizeof(result), command_rc ?
					 "ERR:MODE ECO HALL OPEN REQUIRED" : "OK:MODE ECO");
			} else if (!strcmp(command, "SENSOR MODE ON")) {
				if (debug_mode) command_rc = -EBUSY;
				else if (hall_level != 1 || hall_stable < 3)
					command_rc = -EAGAIN;
				if (!command_rc) {
					sensor_mode = true;
					sensors_enabled = true;
					case_sensor_service_set_sensor_mode(true);
				}
				snprintf(result, sizeof(result), command_rc ?
					 "ERR:SENSOR MODE ON:%d" : "OK:SENSOR MODE ON",
					 command_rc);
			} else if (!strcmp(command, "SENSOR MODE OFF")) {
				sensor_mode = false;
				case_sensor_service_set_sensor_mode(false);
				snprintf(result, sizeof(result), "OK:SENSOR MODE OFF");
			} else if (!strcmp(command, "LOG STATUS")) {
				snprintf(result, sizeof(result), "OK:LOG count=%u lost=%u",
					 history.count, history.overwritten);
			} else if (!strcmp(command, "LOG NEXT")) {
				struct case_history_record record;
				char line[96];
				if (case_history_peek(&history, &record)) {
					snprintf(line, sizeof(line),
						 "R,%u,%u,%u,%u,%d,%d,%u,%u,%u,%u",
						 record.sequence, record.uptime_s,
						 record.vbat_mv, record.vbus_mv,
						 record.ntc_deci_c, record.die_deci_c,
						 record.current_ma, record.programmed_ma,
						 record.charge_state,
						 record.flags);
					case_sensor_service_set_history(line);
					snprintf(result, sizeof(result), "OK:LOG NEXT %u", record.sequence);
				} else {
					case_sensor_service_set_history("EMPTY");
					snprintf(result, sizeof(result), "OK:LOG EMPTY lost=%u",
						 history.overwritten);
				}
			} else if (!strncmp(command, "LOG ACK ", 8)) {
				unsigned int sequence;
				char extra;
				if (sscanf(command + 8, "%u%c", &sequence, &extra) != 1 ||
				    !case_history_ack(&history, sequence)) command_rc = -EINVAL;
				snprintf(result, sizeof(result), command_rc ?
					 "ERR:LOG ACK:%d" : "OK:LOG ACK %u", command_rc ? command_rc : sequence);
			} else if (!strcmp(command, "STATUS")) {
				snprintf(result, sizeof(result), debug_mode ?
					"OK:READ DEBUG STATE" : "OK:READ CASE STATUS");
			} else if (!strcmp(command, "SENSORS ON")) {
				sensors_enabled = true;
				snprintf(result, sizeof(result), "OK:SENSORS ON");
			} else if (!strcmp(command, "SENSORS OFF")) {
				sensors_enabled = false;
				snprintf(result, sizeof(result), "OK:SENSORS OFF");
			} else if (!strcmp(command, "EXTRA ON")) {
				/* The external BME680 is excluded from this candidate. */
				command_rc = -ENOTSUP;
				snprintf(result, sizeof(result), "ERR:EXTRA DISABLED");
			} else if (!strcmp(command, "EXTRA OFF")) {
				case_sensors_extra_disable();
				next_extra_sample_ms = 0;
				snprintf(result, sizeof(result), "OK:EXTRA OFF");
			} else if (!strcmp(command, "CHARGE OFF")) {
				if (boost_on) command_rc = -EBUSY;
				else command_rc = case_charge_command(i2c, &charger,
								    CASE_CHARGE_COMMAND_STOP);
				if (!command_rc) auto_charge_attempted = true;
				snprintf(result, sizeof(result), command_rc ?
					 "ERR:CHARGE OFF:%d" : "OK:CHARGE OFF", command_rc);
			} else if (!strcmp(command, "AUTO CHARGE OFF")) {
				auto_charge_enabled = false;
				auto_charge_attempted = true;
				snprintf(result, sizeof(result), "OK:AUTO CHARGE OFF");
			} else if (!strcmp(command, "AUTO CHARGE ON")) {
				auto_charge_enabled = true;
				/* Explicit re-arming allows one checked attempt on this VBUS. */
				auto_charge_attempted = false;
				snprintf(result, sizeof(result), "OK:AUTO CHARGE ON");
			} else if (!strcmp(command, "CHARGE ON")) {
				if (boost_on || auto_boost.enabled ||
				    case_sensors_extra_is_enabled()) command_rc = -EBUSY;
				else {
					command_rc = case_charge_set_combined_mode(&charger, false);
					if (!command_rc) command_rc = case_charge_command(
						i2c, &charger, CASE_CHARGE_COMMAND_START);
				}
				snprintf(result, sizeof(result), command_rc ?
					 "ERR:CHARGE ON:%d" : "OK:CHARGE ARMED", command_rc);
			} else if (!strcmp(command, "CURRENT AUTO")) {
				command_rc = case_charge_set_automatic(&charger, true);
				if (command_rc) {
					snprintf(result, sizeof(result),
						 "ERR:CURRENT AUTO:%d", command_rc);
				} else {
					snprintf(result, sizeof(result),
						 "OK:CURRENT AUTO LIMIT %u",
						 case_charge_get_auto_limit(&charger));
				}
			} else if (!strncmp(command, "AUTO LIMIT ", 11)) {
				unsigned int limit = 0;
				char extra;
				if (sscanf(command + 11, "%u%c", &limit, &extra) != 1) {
					command_rc = -EINVAL;
				} else {
					command_rc = case_charge_set_auto_limit(&charger, limit);
				}
				if (command_rc) {
					snprintf(result, sizeof(result),
						 "ERR:AUTO LIMIT:%d", command_rc);
				} else {
					snprintf(result, sizeof(result),
						 "OK:AUTO LIMIT %u", limit);
				}
			} else if (!strncmp(command, "CURRENT ", 8)) {
				unsigned int current = 0;
				char extra;
				if (sscanf(command + 8, "%u%c", &current, &extra) != 1) command_rc = -EINVAL;
				else command_rc = case_charge_set_current(&charger, current);
				if (command_rc) {
					snprintf(result, sizeof(result), "ERR:CURRENT:%d", command_rc);
				} else {
					snprintf(result, sizeof(result), "OK:CURRENT %u", current);
				}
			} else if (!strcmp(command, "BOOST AUTO ON")) {
				if (auto_boost.enabled || boost_on || combined_requested ||
				    case_charge_is_active(&charger) || charger.start_requested ||
				    case_sensors_extra_is_enabled()) command_rc = -EBUSY;
				else if (current_monitor_rc || hall_level != 1 || hall_stable < 3)
					command_rc = -EAGAIN;
				else if (!power_valid ||
					 !battery_boost_start_valid(&power)) command_rc = -ERANGE;
				else case_auto_boost_enable(&auto_boost, now, true);
				snprintf(result, sizeof(result), command_rc ?
					 "ERR:BOOST AUTO ON:%d" : "OK:BOOST AUTO ON", command_rc);
			} else if (!strcmp(command, "BOOST AUTO OFF")) {
				if (auto_boost.running) {
					command_rc = case_power_set_boost(i2c, false);
					if (command_rc && case_power_force_safe(i2c)) {
						printk("FATAL: BOOST AUTO OFF could not force safe state\n");
						(void)bt_disable();
						return 0;
					}
					boost_on = false;
					boost_continuous = false;
					boost_deadline_ms = 0;
					power_valid = false;
					if (command_rc) case_auto_boost_fault(&auto_boost);
				}
				if (!command_rc) case_auto_boost_disable(&auto_boost);
				snprintf(result, sizeof(result), command_rc ?
					 "ERR:BOOST AUTO OFF:%d" : "OK:BOOST AUTO OFF", command_rc);
			} else if (!strcmp(command, "BOOST OFF")) {
				command_rc = case_power_set_boost(i2c, false);
				case_auto_boost_disable(&auto_boost);
				boost_on = false;
				boost_continuous = false;
				boost_deadline_ms = 0;
				combined_requested = false;
				(void)case_charge_set_boost_expected(&charger, false);
				snprintf(result, sizeof(result), command_rc ?
					 "ERR:BOOST OFF:%d" : "OK:BOOST OFF", command_rc);
			} else if (!strcmp(command, "BOOST ON")) {
				if (!atomic_get(&ble_connected)) command_rc = -ENOTCONN;
				else if (auto_boost.enabled || case_sensors_extra_is_enabled() ||
					 case_charge_is_active(&charger) ||
					 charger.start_requested || boost_on) command_rc = -EBUSY;
				else if (!power_valid ||
					 !battery_boost_start_valid(&power))
					command_rc = -ERANGE;
				else {
					command_rc = case_power_set_boost(i2c, true);
					if (!command_rc) {
						boost_on = true;
						boost_continuous = true;
						boost_deadline_ms = 0;
						power_valid = false;
					}
				}
				snprintf(result, sizeof(result), command_rc ?
					 "ERR:BOOST ON:%d" : "OK:BOOST ON GUARDED", command_rc);
			} else if (!strncmp(command, "BOOST ", 6)) {
				unsigned int seconds = 0;
				char extra;
				if (sscanf(command + 6, "%u%c", &seconds, &extra) != 1 ||
				    (seconds != 10 && seconds != 60 && seconds != 300)) {
					command_rc = -EINVAL;
				} else if (auto_boost.enabled ||
					   case_sensors_extra_is_enabled() ||
					   case_charge_is_active(&charger) ||
					   charger.start_requested) {
					command_rc = -EBUSY;
				} else if (!power_valid ||
					   !battery_boost_start_valid(&power)) {
					command_rc = -ERANGE;
				} else {
					command_rc = case_power_set_boost(i2c, true);
					if (!command_rc) {
						boost_on = true;
						boost_continuous = false;
						boost_deadline_ms = now + seconds * 1000LL;
						power_valid = false;
					}
				}
				 snprintf(result, sizeof(result), command_rc ?
					 "ERR:BOOST:%d" : "OK:BOOST %us", command_rc ? command_rc : seconds);
			} else if (!strcmp(command, "COMBINED ON")) {
				if (boost_on || auto_boost.enabled ||
				    case_sensors_extra_is_enabled() ||
				    case_charge_is_active(&charger) ||
				    charger.start_requested) {
					command_rc = -EBUSY;
				} else {
					/* Combined operation always uses the bounded thermal
					 * controller. AUTO LIMIT remains operator-configurable. */
					command_rc = case_charge_set_automatic(&charger, true);
					if (!command_rc) {
						command_rc = case_charge_set_combined_mode(&charger, true);
					}
					if (!command_rc) {
						command_rc = case_charge_command(
							i2c, &charger, CASE_CHARGE_COMMAND_START);
					}
					if (!command_rc) combined_requested = true;
				}
				if (command_rc) {
					snprintf(result, sizeof(result),
						 "ERR:COMBINED ON:%d", command_rc);
				} else {
					snprintf(result, sizeof(result),
						 "OK:COMBINED ARMED AUTO<=%umA",
						 case_charge_get_auto_limit(&charger));
				}
			} else if (!strcmp(command, "COMBINED OFF")) {
				int charge_rc = case_charge_command(
					i2c, &charger, CASE_CHARGE_COMMAND_STOP);
				int boost_rc = case_power_set_boost(i2c, false);
				boost_on = false;
				boost_continuous = false;
				combined_requested = false;
				boost_deadline_ms = 0;
				(void)case_charge_set_boost_expected(&charger, false);
				command_rc = charge_rc ? charge_rc : boost_rc;
				snprintf(result, sizeof(result), command_rc ?
					 "ERR:COMBINED OFF:%d" : "OK:COMBINED OFF",
					 command_rc);
			} else if (!strcmp(command, "ALL OFF")) {
				int charge_rc = case_charge_command(i2c, &charger,
								    CASE_CHARGE_COMMAND_STOP);
				int boost_rc = case_power_set_boost(i2c, false);
				case_sensors_extra_disable();
				next_extra_sample_ms = 0;
				boost_on = false;
				boost_continuous = false;
				combined_requested = false;
				boost_deadline_ms = 0;
				case_auto_boost_disable(&auto_boost);
				product_mode = false;
				product_window = false;
				product_boost_owned = false;
				product_fault = false;
				auto_charge_enabled = false;
				auto_charge_attempted = true;
				eco_mode = false;
				lid_closed = false;
				atomic_set(&radio_closed, 0);
				atomic_set(&restart_advertising, 1);
				command_rc = charge_rc ? charge_rc : boost_rc;
				snprintf(result, sizeof(result), command_rc ?
					 "ERR:ALL OFF:%d" : "OK:ALL OFF", command_rc);
			} else {
				command_rc = -EINVAL;
				snprintf(result, sizeof(result), "ERR:UNKNOWN; WRITE HELP");
			}
			case_sensor_service_set_command_reply(result);
			printk("BLE lab command='%s' rc=%d result='%s'\n",
			       command, command_rc, result);
		}
		if (case_auto_boost_due(&auto_boost, now) &&
		    !boost_on && !combined_requested &&
		    !case_charge_is_active(&charger) && !charger.start_requested) {
			/* Never reuse the previous loop's ADC values to start power.
			 * AUTO uses the discharge ADC, so it is battery-only. */
			struct case_power_telemetry fresh;
			int auto_rc = (hall_level < 0 || hall_stable < 3) ?
				-ENODEV : case_power_telemetry_sample(i2c, &fresh);
			if (!auto_rc && !battery_boost_start_valid(&fresh))
				auto_rc = -ERANGE;
			if (!auto_rc) auto_rc = case_power_set_boost(i2c, true);
			if (auto_rc) {
				case_auto_boost_fault(&auto_boost);
				case_sensor_service_set_command_result(
					"ERR:BOOST AUTO PREFLIGHT; OFF");
			} else {
				case_auto_boost_started(&auto_boost, now);
				boost_on = true;
				boost_continuous = true;
				boost_deadline_ms = 0;
				power_valid = false;
				case_sensor_service_set_command_result("OK:BOOST AUTO START");
			}
		}
		bool live_sensors = sensors_enabled && (sensor_mode || debug_mode) &&
			!lid_closed;
		bool sleep_sensors = eco_mode && lid_closed && !debug_mode && !sensor_mode;
		if (!sensors_rc && profile_failures < 3) {
			int profile_rc = sleep_sensors ? case_sensors_set_sleep(true) :
				case_sensors_set_live(live_sensors);
			if (profile_rc) {
				profile_failures++;
				case_event_add(&product_events, now / 1000,
					CASE_EVENT_SENSOR_ERROR, profile_rc);
				if (profile_failures >= 3) sensors_rc = profile_rc;
			} else profile_failures = 0;
		}
		if (live_sensors && !sensors_rc)
			(void)case_sensors_sample();
		bool probe_tick = case_usb_probe_active(&usb_probe);
		bool physical_usb = case_eco_usb_present();
		bool probe_eligible = product_mode && product_window && !product_fault &&
			product_boost_owned && boost_on && product_boost_source == CASE_BOOST_USB &&
			!auto_boost.running && !atomic_get(&probe_dfu_requested) &&
			hall_stable >= 3 && hall_level >= 0 && !charger.recovery_active &&
			(charger.state == CASE_CHARGE_ACTIVE || charger.state == CASE_CHARGE_FULL ||
			 charger.state == CASE_CHARGE_STOPPED || charger.state == CASE_CHARGE_BLOCKED_HIGH_VBAT);
		if (case_usb_probe_due(&usb_probe, now, probe_eligible, physical_usb) &&
		    atomic_cas(&probe_exclusive, 0, 1)) {
			/* Close the race with the upload hook before the first I2C write. */
			if (!atomic_get(&probe_dfu_requested)) {
				probe_hall_start = hall_level;
				(void)case_usb_probe_begin(i2c, &usb_probe, &charger, now);
				fuel_gauge.last_sample_ms = now;
				probe_tick = true;
			} else atomic_set(&probe_exclusive, 0);
		}
		if (probe_tick) {
			case_usb_probe_step(i2c, &usb_probe, &charger, now, boost_on,
				physical_usb, !product_mode || !product_window || product_fault ||
				(hall_stable >= 3 && hall_level != probe_hall_start) ||
				atomic_get(&probe_dfu_requested));
			power_valid = usb_probe.power_valid;
			if (power_valid) {
				power = usb_probe.power;
				case_sensor_service_set_power(&power);
			}
			case_sensor_service_set_battery_current(NULL, -EAGAIN);
			if (usb_probe.current_valid) {
				observed_ibat_valid = true;
				observed_ibat_ma = usb_probe.current_ma;
				gauge_vbat_mv = power.vbat_mv;
				struct case_battery_current_sample s = {
					.vbat_mv = power.vbat_mv, .ibat_ma = usb_probe.current_ma,
					.ibat_status = 0x04,
				};
				case_sensor_service_set_battery_current(&s, 0);
				case_fuel_gauge_observe(&fuel_gauge, false, false, false, 0, 0);
				case_fuel_gauge_update(&fuel_gauge, now, power.vbat_mv,
					usb_probe.current_ma, power.ntc_millicelsius, false);
			}
			if (usb_probe.boost_off) {
				/* Do not restart the product rail after a low-load decision. */
				boost_on = boost_continuous = product_boost_owned = false;
				combined_requested = false;
				if (!usb_probe.lost_usb) product_window = false;
			}
			if (usb_probe.fatal) {
				product_fault = true;
				product_window = false;
			}
			if (usb_probe.fatal && !case_usb_probe_active(&usb_probe) && !usb_probe.boost_off) {
				/* I2C safety could not be established: use the existing guarded
				 * recovery loop, retain USB DFU and never re-enable outputs. */
				case_runtime_fault(10);
				case_runtime_hold_safe(i2c);
			}
			if (!case_usb_probe_active(&usb_probe)) {
				atomic_set(&probe_exclusive, 0);
				fuel_gauge.last_sample_ms = now;
				power_valid = false; /* Resume decisions require a new normal sample. */
			}
		} else {
		/* CC permission can fall even after Case FULL. Keep source limits
		 * supervised while the headphone rail remains on; never during probe. */
		if (case_charge_update_usb(i2c, &charger, now)) {
			product_fault = true;
			case_runtime_fault(10);
			case_runtime_hold_safe(i2c);
		}
		if (!case_charge_is_active(&charger))
			case_sensor_service_set_battery_current(NULL, 0);
		if (case_charge_is_active(&charger)) {
			rc = case_charge_step(i2c, &charger, NULL, now);
			case_sensor_service_set_charge_thermal(
				charger.ntc_raw, charger.die_raw,
				charger.ntc_status, charger.die_status);
			if (!rc && case_charge_is_active(&charger)) {
				struct case_battery_current_sample current;
				int current_rc = case_power_battery_current_sample(
					i2c, case_charge_get_current(&charger), &current);
				case_sensor_service_set_battery_current(
					current_rc ? NULL : &current, current_rc);
				if (!current_rc) {
					observed_ibat_ma = current.ibat_ma;
					observed_ibat_valid = true;
					gauge_vbat_mv = current.vbat_mv;
					gauge_ntc_millicelsius = charger.ntc_millicelsius;
					gauge_charging = true;
				}
			} else {
				case_sensor_service_set_battery_current(NULL, 0);
			}
		} else if (!boost_on) {
			rc = case_power_telemetry_sample(i2c, &power);
			if (rc) {
				power_valid = false;
				case_sensor_service_set_power_error(rc);
				printk("power telemetry failed: %d\n", rc);
				/* During a charger thermal pause, stale ADC values must never
				 * qualify an automatic restart. Fail closed on lost telemetry. */
				if (charger.state == CASE_CHARGE_THERMAL_PAUSE) {
					(void)case_charge_command(i2c, &charger,
						CASE_CHARGE_COMMAND_STOP);
					case_sensor_service_set_command_result(
						"ERR:PAUSE TELEMETRY; CHARGE OFF");
				} else {
					(void)case_charge_step(i2c, &charger, NULL, now);
				}
			} else {
				power_valid = true;
				case_sensor_service_set_power(&power);
				rc = case_charge_step(i2c, &charger, &power, now);
			}
		} else if (boost_continuous) {
			/* The timed boost modes retain their established behavior. Only
			 * this unbounded mode requires fresh telemetry every loop. */
			rc = case_power_boost_telemetry_sample(i2c, &power);
			if (rc) {
				power_valid = false;
				case_sensor_service_set_power_error(rc);
			} else {
				power_valid = true;
				case_sensor_service_set_power(&power);
				if (!boost_preflight_valid(&power)) rc = -ERANGE;
			}
			if (auto_boost.running && hall_level < 0 && !rc) rc = -ENODEV;
			if (!rc && case_boost_needs_usb_handoff(product_boost_owned,
				boost_on, product_boost_source, power_valid, power.vbus_present)) {
				/* Let the Case charger qualify VBUS before attaching the
				 * product boost again. Never block charging with battery boost. */
				int off_rc = case_power_set_boost(i2c, false);
				if (off_rc) rc = off_rc;
				else {
					if (auto_boost.running)
						case_auto_boost_disable(&auto_boost);
					boost_on = false;
					boost_continuous = false;
					product_boost_owned = false;
					product_boost_source = CASE_BOOST_NONE;
					power_valid = false;
				}
			}
			if (!product_mode && !auto_boost.running &&
			    !atomic_get(&ble_connected) &&
			    !lid_closed && !rc) rc = -ENOTCONN;
			if (rc) {
				int off_rc = case_power_set_boost(i2c, false);
				if (auto_boost.running) case_auto_boost_fault(&auto_boost);
				if (product_mode && product_boost_owned) {
					product_fault = true;
					product_window = false;
				}
				boost_on = false;
				boost_continuous = false;
				boost_deadline_ms = 0;
				case_sensor_service_set_command_result(
					"ERR:BOOST GUARD; OFF");
				if (off_rc) {
					printk("FATAL: boost guard could not switch OFF\n");
					(void)case_power_force_safe(i2c);
					(void)bt_disable();
					return 0;
				}
			}
		} else if (boost_on && !combined_requested) {
			/* Timed boost must also be monitored near battery depletion. */
			rc = case_power_boost_telemetry_sample(i2c, &power);
			if (rc) {
				power_valid = false;
				case_sensor_service_set_power_error(rc);
			} else {
				power_valid = true;
				case_sensor_service_set_power(&power);
				if (!boost_preflight_valid(&power)) rc = -ERANGE;
			}
			if (rc) {
				int off_rc = case_power_set_boost(i2c, false);
				boost_on = false;
				boost_deadline_ms = 0;
				case_sensor_service_set_command_result(
					"ERR:BOOST GUARD; OFF");
				if (off_rc) {
					printk("FATAL: boost guard could not switch OFF\n");
					(void)case_power_force_safe(i2c);
					(void)bt_disable();
					return 0;
				}
			}
		} else if (combined_requested &&
			   charger.state == CASE_CHARGE_THERMAL_PAUSE && boost_on) {
			/* Auto-ADC remains active while only the charger is paused, so the
			 * charge manager can supervise temperatures and resume below 52 C
			 * without interrupting the 5 V headphone rail. */
			rc = case_charge_step(i2c, &charger, NULL, now);
			case_sensor_service_set_charge_thermal(
				charger.ntc_raw, charger.die_raw,
				charger.ntc_status, charger.die_status);
		} else if (combined_requested && charger.state == CASE_CHARGE_FULL) {
			/* Once charging finishes, keep the requested 5 V rail alive but
			 * continue supervising its source and temperatures every second. */
			rc = case_power_output_telemetry_sample(i2c, &power, boost_on);
			if (!rc) {
				power_valid = true;
				case_sensor_service_set_power(&power);
				if (!boost_preflight_valid(&power)) {
					rc = -ERANGE;
				} else if (!power.vbus_present && product_mode && boost_on &&
					   product_boost_owned && battery_boost_start_valid(&power)) {
					/* FULL ends Case charging, not the headphone window.
					 * Continue on battery only with fresh guards/last checks. */
					combined_requested = false;
					(void)case_charge_set_boost_expected(&charger, false);
					boost_continuous = true;
					product_boost_source = CASE_BOOST_BATTERY;
					case_auto_boost_started(&auto_boost, now);
				} else if (!power.vbus_present) {
					rc = -ERANGE;
				}
			} else {
				power_valid = false;
				case_sensor_service_set_power_error(rc);
			}
		}
		if (combined_requested && case_charge_is_active(&charger) && !boost_on) {
			int expected_rc = case_charge_prepare_boost(i2c, &charger);
			int boost_rc = expected_rc ? expected_rc :
				case_power_set_boost(i2c, true);
			if (boost_rc) {
				(void)case_charge_set_boost_expected(&charger, false);
				(void)case_charge_command(i2c, &charger,
						  CASE_CHARGE_COMMAND_STOP);
				combined_requested = false;
				case_sensor_service_set_command_result(
					"ERR:COMBINED BOOST START");
			} else {
				boost_on = true;
				boost_continuous = false;
				boost_deadline_ms = 0;
				power_valid = false;
				case_sensor_service_set_command_result(
					"OK:COMBINED ON THERMAL AUTO");
			}
		}
		if (combined_requested && charger.state != CASE_CHARGE_FULL &&
		    charger.state != CASE_CHARGE_THERMAL_PAUSE &&
		    !case_charge_is_active(&charger) && boost_on) {
			/* VBUS removal pauses the armed charger. Its safety path already
			 * forces BOOST_EN low; mirror that physical state here. */
			(void)case_power_set_boost(i2c, false);
			(void)case_charge_set_boost_expected(&charger, false);
			boost_on = false;
			boost_continuous = false;
			boost_deadline_ms = 0;
		}
		if (combined_requested && charger.state == CASE_CHARGE_FULL &&
		    !boost_on && power_valid) {
			if (!power.vbus_present || !boost_preflight_valid(&power)) {
				combined_requested = false;
				case_sensor_service_set_command_result(
					"OK:COMBINED AUTO_OFF POWER");
			} else {
				int boost_rc = case_power_set_boost(i2c, true);
				if (boost_rc) {
					combined_requested = false;
					case_sensor_service_set_command_result(
						"ERR:COMBINED FULL BOOST");
				} else {
					boost_on = true;
					boost_continuous = false;
					boost_deadline_ms = 0;
					power_valid = false;
					case_sensor_service_set_command_result(
						"OK:COMBINED BOOST ONLY FULL");
				}
			}
		}
		if (combined_requested && charger.state != CASE_CHARGE_FULL &&
		    !case_charge_is_active(&charger) && !charger.start_requested) {
			/* Timeout or any charger fault ends both rails. */
			(void)case_power_set_boost(i2c, false);
			(void)case_charge_set_boost_expected(&charger, false);
			boost_on = false;
			boost_continuous = false;
			combined_requested = false;
			boost_deadline_ms = 0;
			case_sensor_service_set_command_result("OK:COMBINED AUTO_OFF");
		}
		if (rc) {
			if (combined_requested || boost_on) {
				if (auto_boost.running) case_auto_boost_fault(&auto_boost);
				(void)case_power_set_boost(i2c, false);
				(void)case_charge_set_boost_expected(&charger, false);
				boost_on = false;
				boost_continuous = false;
				combined_requested = false;
				boost_deadline_ms = 0;
			}
			printk("charger state transition/guard rc=%d\n", rc);
		}
		/* Missing VBAT/temperature cannot leave the system running forever
		 * while low-battery detection is unable to make a valid decision.
		 * Active/paused charging has its own ADC and independent fault path. */
		bool safety_power_valid = case_power_voltage_valid(power_valid,
			power.vbat_mv, power.vsys_mv);
		if (safety_power_valid) { fault_ship_attempts = 0; next_fault_ship_ms = 0; }
		if (case_power_sample_failed(&power_sample_misses,
			case_charge_is_active(&charger) ||
			charger.state == CASE_CHARGE_THERMAL_PAUSE, safety_power_valid) &&
		    now >= next_fault_ship_ms && fault_ship_attempts < 3) {
			fault_ship_attempts++;
			next_fault_ship_ms = now + 60000;
			auto_charge_enabled = false;
			product_fault = true; product_window = false;
			case_auto_boost_disable(&auto_boost);
			(void)case_charge_command(i2c, &charger, CASE_CHARGE_COMMAND_STOP);
			int safe_rc = case_power_force_safe(i2c);
			boost_on = false; boost_continuous = false;
			product_boost_owned = false; combined_requested = false;
			case_runtime_fault(5);
			case_event_add(&product_events, now / 1000, CASE_EVENT_FAULT, 5);
			case_sensor_service_set_command_result("ERR:POWER DATA; OUTPUTS OFF; USB REQUIRED");
			/* This PMIC helper independently confirms absent VBUS and low
			 * outputs. It never infers a depleted battery from an ADC error. */
			int ship_rc = safe_rc ? safe_rc : case_power_enter_ship(i2c);
			if (ship_rc != -EBUSY && fault_ship_attempts == 3)
				case_runtime_hold_safe(i2c);
		}
		/* Read the total battery discharge after the existing safety and
		 * boost transitions. Timed and continuous boost use the same readout;
		 * a failed diagnostic never affects the safety state. */
		if (case_discharge_sample_allowed(
			case_charge_is_active(&charger), charger.start_requested,
			charger.state == CASE_CHARGE_WAIT_VBUS, combined_requested,
			boost_on, power_valid, power_valid && power.vbus_present)) {
			struct case_battery_current_sample discharge;
			int discharge_rc = case_power_battery_discharge_sample(
				i2c, &discharge);
			case_sensor_service_set_battery_current(
				discharge_rc ? NULL : &discharge, discharge_rc);
			if (!discharge_rc) {
				observed_ibat_ma = discharge.ibat_ma;
				observed_ibat_valid = true;
				gauge_vbat_mv = discharge.vbat_mv;
				gauge_ntc_millicelsius = power.ntc_millicelsius;
				gauge_charging = false;
			}
		} else if (!case_charge_is_active(&charger)) {
			case_sensor_service_set_battery_current(NULL, 0);
		}
		/* Diagnostic estimate only. Safety logic continues to use measured
		 * VBAT/temperature and does not consult the fuel gauge. */
		if (observed_ibat_valid) {
			case_fuel_gauge_update(&fuel_gauge, now, gauge_vbat_mv,
				observed_ibat_ma, gauge_ntc_millicelsius,
				gauge_charging);
		} else if (charger.state == CASE_CHARGE_FULL && power_valid &&
			   power.vbus_present && !boost_on &&
			   power.vbat_mv >= 3000 && power.vbat_mv <= 4250 &&
			   power.ntc_millicelsius >= -10000 &&
			   power.ntc_millicelsius <= 60000) {
			/* After charge completion the nPM1300 charger is disabled, so
			 * its IBAT ADC no longer returns a charging sample. With USB
			 * present and no Boost, battery current is approximately zero.
			 * Use fresh VBAT/NTC to keep the diagnostic estimate visible. */
			case_fuel_gauge_update(&fuel_gauge, now, power.vbat_mv, 0,
				power.ntc_millicelsius, false);
		} else {
			case_fuel_gauge_invalidate(&fuel_gauge);
		}
		case_fuel_gauge_observe(&fuel_gauge,
			power_valid ? power.vbus_present :
				(charger.vbus_status & 1U) != 0,
			case_charge_is_active(&charger),
			charger.state == CASE_CHARGE_FULL,
			charger.charger_status,
			case_charge_get_current(&charger));
		case_sensor_service_set_fuel_gauge(fuel_gauge.valid,
			fuel_gauge.soc_deci_percent);
		/* Ordinary public status; probe-owned ticks are published separately. */
		{
			char public_status[96];
			char soc_text[12];
			if (fuel_gauge.valid)
				snprintf(soc_text, sizeof(soc_text), "%u.%u",
					fuel_gauge.soc_deci_percent / 10,
					fuel_gauge.soc_deci_percent % 10);
			else snprintf(soc_text, sizeof(soc_text), "NA");
			snprintf(public_status, sizeof(public_status),
				"SOC=%s,CASE=%s,USB=%u,HP=%s,LID=%s,LOW=%u,FAULT=%u,M=%c,D=%u,S=%u,V=%s",
				soc_text, charge_short_state(&charger),
				case_charge_is_active(&charger) ||
					(power_valid && power.vbus_present) ? 1U : 0U,
				boost_on ? "ON" : "OFF",
				hall_level < 0 ? "NA" : hall_level ? "OPEN" : "CLOSED",
				low_battery_led_fault ? 1U : 0U,
				product_fault || charger.state == CASE_CHARGE_FAULT ? 1U : 0U,
				eco_mode ? 'E' : 'A', debug_mode ? 1U : 0U,
				sensor_mode ? 1U : 0U, CONFIG_MCUBOOT_IMGTOOL_SIGN_VERSION);
			case_sensor_service_set_product_status(public_status);
		}
		if (auto_boost.running && boost_on) {
			enum case_auto_boost_result decision = case_auto_boost_sample(
				&auto_boost, now, observed_ibat_valid, observed_ibat_ma);
			if (decision != CASE_AUTO_BOOST_KEEP) {
				int off_rc = case_power_set_boost(i2c, false);
				if (off_rc) {
					(void)case_power_force_safe(i2c);
					(void)bt_disable();
					printk("FATAL: auto boost could not switch OFF\n");
					return 0;
				}
				boost_on = false;
				boost_continuous = false;
				power_valid = false;
				if (product_mode && product_boost_owned) {
					/* Battery-only PRODUCT uses the same reviewed
					 * windowed load decision as BOOST AUTO. */
					product_window = false;
					product_boost_owned = false;
					if (decision == CASE_AUTO_BOOST_NO_CURRENT)
						product_fault = true;
				}
				if (decision == CASE_AUTO_BOOST_NO_CURRENT) {
					case_auto_boost_fault(&auto_boost);
					case_sensor_service_set_command_result(
						"ERR:BOOST AUTO CURRENT; OFF");
				} else {
					case_auto_boost_stopped(&auto_boost, now, decision);
					case_sensor_service_set_command_result(
						decision == CASE_AUTO_BOOST_NO_LOAD ?
						"OK:BOOST AUTO NO_LOAD" :
						"OK:BOOST AUTO TIME_LIMIT");
				}
			}
		}
		/* A new VBUS session gets one automatic, guarded charging request.
		 * Manual STOP or a charger fault never silently retries on the same
		 * connection. The existing charge manager still requires three valid
		 * preflight samples and performs every PMIC/temperature guard. */
		if (power_valid && !power.vbus_present) {
			if (vbus_absent_samples < 3) ++vbus_absent_samples;
			if (vbus_absent_samples == 3) auto_charge_attempted = false;
		} else if (power_valid && power.vbus_present) {
			vbus_absent_samples = 0;
			next_ship_attempt_ms = 0;
		}
		/* An armed charge can resume after an ordinary unplug without a new
		 * automatic START. Claim this VBUS attempt while it is running so
		 * completion cannot trigger a second START at high battery voltage. */
		if (case_auto_charge_session_owns_vbus(power_valid,
			power.vbus_present, charger.start_requested,
			case_charge_is_active(&charger))) {
			auto_charge_attempted = true;
		}
		if (auto_charge_enabled && !auto_charge_attempted && power_valid &&
		    power.vbus_present && !boost_on && !auto_boost.enabled &&
		    !combined_requested && !case_sensors_extra_is_enabled() &&
		    !case_charge_is_active(&charger) && !charger.start_requested &&
		    charger.state != CASE_CHARGE_FAULT) {
			if (!case_auto_charge_environment_ok(power.ntc_millicelsius,
				power.die_millicelsius, power.vbus_mv) ||
			    power.vbat_mv < CASE_CHARGE_RECOVERY_MIN_MV) {
				case_sensor_service_set_command_result(
					"WAIT:AUTO CHARGE PREFLIGHT");
			} else if (power.vbat_mv > 4150) {
				/* High voltage is not FULL, but this session must not restart
				 * the Case charger. USB headphone supply may still proceed. */
				auto_charge_attempted = true;
				case_sensor_service_set_command_result("OK:AUTO CHARGE HIGH VBAT; OFF");
			} else {
				auto_charge_attempted = true;
				int auto_rc = case_charge_set_auto_limit(&charger, 400);
				if (!auto_rc) auto_rc = case_charge_set_automatic(&charger, true);
				if (!auto_rc) auto_rc = case_charge_set_combined_mode(&charger, false);
				if (!auto_rc) auto_rc = case_charge_command(
					i2c, &charger, CASE_CHARGE_COMMAND_START);
				case_sensor_service_set_command_result(auto_rc ?
					"ERR:AUTO CHARGE START; OFF" :
					"OK:AUTO CHARGE ARMED 400");
			}
		}
		if (product_mode && combined_requested && !boost_on &&
		    !case_charge_is_active(&charger) && power_valid &&
		    !power.vbus_present) {
			/* VBUS disappeared: the charger is paused. A battery-only
			 * boost must not retain the combined charger expectation. */
			combined_requested = false;
			(void)case_charge_set_boost_expected(&charger, false);
		}
		/* The product window owns only the headphone rail. The established
		 * Case charger remains autonomous and is never stopped at 90 min.
		 * Under VBUS, do not infer headphone presence from battery current. */
		if (product_mode && product_window && !product_fault &&
		    !product_boost_owned && !boost_on &&
		    charger.state != CASE_CHARGE_FAULT) {
			if (case_charge_is_active(&charger)) {
				if (charger.vbat_mv >= CASE_LOW_BATTERY_SHIP_MV &&
				    charger.vbat_mv <= 4250 &&
				    charger.ntc_millicelsius >= 15000 &&
				    charger.ntc_millicelsius <= 40000 &&
				    charger.die_millicelsius >= 0 &&
				    charger.die_millicelsius <= 55000 &&
				    !charger.recovery_active) {
					combined_requested = true;
				}
			} else if (charger.state == CASE_CHARGE_FULL &&
				   power_valid && power.vbus_present &&
				   boost_preflight_valid(&power)) {
				combined_requested = true;
			} else if (power_valid && !power.vbus_present &&
				   battery_boost_start_valid(&power)) {
				int start_rc = case_power_set_boost(i2c, true);
				if (!start_rc) {
					boost_on = true;
					boost_continuous = true;
					product_boost_owned = true;
					product_boost_source = CASE_BOOST_BATTERY;
					case_auto_boost_started(&auto_boost, now);
					power_valid = false;
					case_sensor_service_set_command_result(
						"OK:PRODUCT BOOST BATTERY");
				} else {
					product_fault = true;
					case_sensor_service_set_command_result(
						"ERR:PRODUCT BOOST START");
				}
			} else if (power_valid && power.vbus_present &&
				   !charger.start_requested && auto_charge_attempted &&
				   charger.state != CASE_CHARGE_THERMAL_PAUSE &&
				   charger.state != CASE_CHARGE_BLOCKED_LOW_VBAT &&
				   power.vbat_mv >= CASE_LOW_BATTERY_SHIP_MV &&
				   boost_preflight_valid(&power)) {
				/* FULL/high-VBAT: power the earbuds from USB without
				 * claiming that the Case battery is charging. */
				int start_rc = case_power_set_boost(i2c, true);
				if (!start_rc) {
					boost_on = true;
					boost_continuous = true;
					product_boost_owned = true;
					product_boost_source = CASE_BOOST_USB;
					power_valid = false;
					case_sensor_service_set_command_result(
						"OK:PRODUCT BOOST USB");
				} else {
					product_fault = true;
					case_sensor_service_set_command_result(
						"ERR:PRODUCT BOOST START");
				}
			}
		}
		if (product_mode && product_window && combined_requested && boost_on) {
			product_boost_owned = true;
			product_boost_source = CASE_BOOST_USB;
		}
		if (product_mode && product_boost_owned && !boost_on) {
			product_boost_owned = false;
			if (charger.state == CASE_CHARGE_FAULT ||
			    (rc && !(power_valid && !power.vbus_present))) {
				product_fault = true;
				product_window = false;
			}
		}
		if (product_mode && charger.state == CASE_CHARGE_FAULT) {
			product_fault = true;
			product_window = false;
		}
		} /* End ordinary power owner; the USB probe has an exclusive branch. */
		if (usb_probe.event[0]) {
			case_sensor_service_set_command_result(usb_probe.event);
			printk("%s\n", usb_probe.event);
			/* Full sample trace goes to the connected logger, not the small
			 * event queue. Closed-lid history keeps its existing 30-s cadence. */
			if (strncmp(usb_probe.event, "PROBE SAMPLE ", 13))
				case_event_add(&product_events, now / 1000, CASE_EVENT_USB_PROBE,
					((int32_t)usb_probe.state << 16) | (usb_probe.stop_boost ? 1 : 0));
			usb_probe.event[0] = 0;
		}
		if (probe_tick) {
			char public_status[96], soc[12];
			if (fuel_gauge.valid) snprintf(soc, sizeof(soc), "%u.%u",
				fuel_gauge.soc_deci_percent / 10, fuel_gauge.soc_deci_percent % 10);
			else snprintf(soc, sizeof(soc), "NA");
			snprintf(public_status, sizeof(public_status),
				"SOC=%s,CASE=%s,USB=%u,HP=%s,LID=%s,LOW=%u,FAULT=%u,M=%c,D=%u,S=%u,V=%s",
				soc, charge_short_state(&charger), physical_usb ? 1U : 0U,
				boost_on ? "ON" : "OFF", hall_level ? "OPEN" : "CLOSED",
				low_battery_led_fault, product_fault, eco_mode ? 'E' : 'A',
				debug_mode, sensor_mode, CONFIG_MCUBOOT_IMGTOOL_SIGN_VERSION);
			case_sensor_service_set_product_status(public_status);
			case_sensor_service_set_fuel_gauge(fuel_gauge.valid, fuel_gauge.soc_deci_percent);
		}
		/* An armed charger waiting for absent VBUS must not suppress the
		 * battery-only boost cutoff or the later Ship request. Actual charging
		 * and a qualifying START still veto these low-battery actions.
		 * Never confuse a transient boost sag with an empty resting cell.
		 * First stop the boost, then require one minute of low off-load
		 * readings before physically isolating the battery. */
		bool charger_blocks_low_battery = case_low_battery_charger_blocks(
			case_charge_is_active(&charger), charger.start_requested,
			charger.state == CASE_CHARGE_WAIT_VBUS);
		enum case_low_battery_action low_action = CASE_LOW_BATTERY_NONE;
		/* GPIO/USB wake bursts must not manufacture 60 one-second samples
		 * within a shorter interval. Invalid/VBUS data still reset promptly. */
		if (case_eco_low_sample_due(now, next_low_battery_sample_ms,
			power_valid, power.vbus_present, charger_blocks_low_battery)) {
			low_action = case_low_battery_sample(
				&low_battery, power_valid, power_valid && power.vbus_present,
				boost_on, charger_blocks_low_battery,
				power_valid ? power.vbat_mv : 0,
				power_valid ? power.vsys_mv : 0);
			next_low_battery_sample_ms = now + 1000;
		}
		if (low_action == CASE_LOW_BATTERY_STOP_BOOST) {
			low_battery_led_fault = true;
			int off_rc = case_power_set_boost(i2c, false);
			if (off_rc) {
				(void)case_power_force_safe(i2c);
				(void)bt_disable();
				return 0;
			}
			if (auto_boost.running) case_auto_boost_fault(&auto_boost);
			boost_on = false;
			boost_continuous = false;
			boost_deadline_ms = 0;
			if (product_mode) {
				product_boost_owned = false;
				product_window = false;
				product_fault = true;
				combined_requested = false;
				(void)case_charge_set_boost_expected(&charger, false);
			}
			case_sensor_service_set_command_result(
				"ERR:LOW BATTERY BOOST OFF");
		} else if (low_action == CASE_LOW_BATTERY_ENTER_SHIP &&
			   now >= next_ship_attempt_ms && !boost_on &&
			   !combined_requested) {
			/* A failed PMIC request must not leave the nRF running forever.
			 * Retry at most once per minute while all low-battery guards hold. */
			next_ship_attempt_ms = now + 60000;
			case_sensor_service_set_command_result(
				"LOW BATTERY: ENTER SHIP; USB WAKE");
			printk("LOW BATTERY: enter PMIC ship mode\n");
			int ship_rc = case_power_enter_ship(i2c);
			if (ship_rc) {
				printk("SHIP refused: %d\n", ship_rc);
				case_sensor_service_set_command_result(
					"ERR:SHIP REFUSED");
			}
		}
		if (power_valid && power.vbus_present &&
		    power.vbat_mv >= CASE_LOW_BATTERY_SHIP_MV)
			low_battery_led_fault = false;
		case_charge_format_status(&charger, now, charge_status,
					  sizeof(charge_status));
		case_sensor_service_set_charge_status(charge_status);
		int64_t boost_remaining = boost_on && boost_deadline_ms > now ?
			(boost_deadline_ms - now + 999) / 1000 : 0;
		char boost_time[20];
		if (boost_on && boost_continuous) {
			snprintf(boost_time, sizeof(boost_time), "CONT");
		} else {
			snprintf(boost_time, sizeof(boost_time), "%lld",
				 (long long)boost_remaining);
		}
		snprintf(control_status, sizeof(control_status),
			 "C=%s,I=%s%u/%u,B=%s:%s,S=%s,M=%s",
			 charge_short_state(&charger),
			 case_charge_is_automatic(&charger) ? "A" : "",
			 case_charge_get_current(&charger),
			 case_charge_get_auto_limit(&charger),
			 boost_on ? "ON" : "OFF", boost_time,
			 sensors_enabled ? "ON" : "OFF",
				 combined_requested ? "COMBINED" : "NORMAL");
		if (eco_mode) {
			/* Keep the established lab-state fields intact for older loggers. */
			size_t used = strlen(control_status);
			snprintf(control_status + used, sizeof(control_status) - used,
				 ",E=%s", lid_closed ? "CLOSED" : "OPEN");
		}
		{
			size_t used = strlen(control_status);
			snprintf(control_status + used, sizeof(control_status) - used,
				 ",A=%s", case_auto_boost_status(&auto_boost));
		}
		{
			size_t used = strlen(control_status);
			snprintf(control_status + used, sizeof(control_status) - used,
				 ",AC=%s", auto_charge_enabled ? "ON" : "OFF");
		}
		{
			size_t used = strlen(control_status);
			if (product_mode && product_window && !product_fault) {
				int64_t remaining = product_deadline_ms > now ?
					(product_deadline_ms - now + 999) / 1000 : 0;
				snprintf(control_status + used,
					 sizeof(control_status) - used,
					 ",P=RUN:%lld", (long long)remaining);
			} else {
				snprintf(control_status + used,
					 sizeof(control_status) - used,
					 ",P=%s", !product_mode ? "OFF" :
					 product_fault ? "FAULT" : "WAIT");
			}
		}
		case_sensor_service_set_control_status(control_status);
		(void)case_sensors_sample_hall();
		if (!lid_closed && !(eco_mode && boost_on) &&
		    next_extra_sample_ms && now >= next_extra_sample_ms) {
			(void)case_sensors_sample_extra();
			next_extra_sample_ms = now + 5000;
		}
		bool history_changed = last_history_state != charger.state ||
			last_history_boost != boost_on;
		if (lid_closed && (history_changed || now >= next_history_ms) &&
		    (history_changed || case_charge_is_active(&charger) ||
		     charger.start_requested || boost_on)) {
			struct case_history_record record = {
				.uptime_s = (uint32_t)(now / 1000),
				.charge_state = (uint8_t)charger.state,
				.flags = (boost_on ? 8U : 0U),
			};
			if (case_charge_is_active(&charger)) {
				record.vbat_mv = charger.vbat_mv;
				record.ntc_deci_c = charger.ntc_millicelsius / 100;
				record.die_deci_c = charger.die_millicelsius / 100;
				record.programmed_ma = case_charge_get_current(&charger);
				if (record.vbat_mv >= 3000 && record.vbat_mv <= 4250)
					record.flags |= 1U;
				if (observed_ibat_valid) {
					record.current_ma = observed_ibat_ma;
					record.flags |= 4U;
				}
				if (charger.ntc_millicelsius >= -10000 &&
				    charger.ntc_millicelsius <= 60000 &&
				    charger.die_millicelsius >= 0 &&
				    charger.die_millicelsius <= 100000)
					record.flags |= 16U;
			} else if (power_valid) {
				record.vbat_mv = power.vbat_mv;
				record.vbus_mv = power.vbus_mv;
				record.ntc_deci_c = power.ntc_millicelsius / 100;
				record.die_deci_c = power.die_millicelsius / 100;
				record.flags |= 1U | 2U | 16U;
			}
			if (!case_charge_is_active(&charger) &&
			    observed_ibat_valid) {
				record.current_ma = observed_ibat_ma;
				record.flags |= 4U | 32U; /* valid IBAT, discharging */
			}
			case_history_append(&history, &record);
			last_history_state = charger.state;
			last_history_boost = boost_on;
			next_history_ms = now + 30000;
		}
		/* LED reports only observed states. In particular, USB-powered Boost
		 * never implies earbud presence or a confirmed headphone load. */
		enum case_status_led led_state = case_status_led_select(
			charger.state == CASE_CHARGE_FAULT || product_fault ||
		    low_battery_led_fault ||
		    (auto_boost.last_result == CASE_AUTO_BOOST_NO_CURRENT),
			case_charge_is_active(&charger), charger.state == CASE_CHARGE_FULL,
			power_valid, power.vbus_present, boost_on);
		if (!led_available) led_available = case_status_led_init(i2c) == 0;
		case_status_led_usb(case_eco_usb_present(), k_uptime_get());
		/* Ignore unconfirmed Hall candidates; an actually invalid sensor
		 * cancels the indication and cannot manufacture an opening edge. */
		if (hall_level < 0 || hall_stable >= 3)
			case_status_led_lid(hall_level,
				fuel_gauge.initialized && fuel_gauge.valid,
				fuel_gauge.soc_deci_percent, k_uptime_get());
		if (led_available && case_status_led_update(i2c, led_state, k_uptime_get())) {
			led_available = false;
			printk("status LED write failed; retry next cycle\n");
		}
		/* Events are RAM-only and independent of BLE availability. Debounce
		 * motion bursts to one record per five seconds; count pulses in V. */
		unsigned int motion = case_sensors_take_motion();
		if (motion && now >= next_motion_event_ms) {
			case_event_add(&product_events, now / 1000, CASE_EVENT_MOTION, motion);
			next_motion_event_ms = now + 5000;
		}
		if (hall_stable >= 3 && previous_lid_closed != (hall_level == 0)) {
			previous_lid_closed = hall_level == 0;
			case_event_add(&product_events, now / 1000, CASE_EVENT_LID, hall_level);
		}
		if (previous_event_charge != charger.state || previous_event_boost != boost_on) {
			previous_event_charge = charger.state; previous_event_boost = boost_on;
			case_event_add(&product_events, now / 1000, CASE_EVENT_POWER,
				((int32_t)charger.state << 1) | boost_on);
		}
		uint32_t fault = charger.state == CASE_CHARGE_FAULT ?
			100U + charger.fault_cause : product_fault ? 2U :
			low_battery_led_fault ? 3U :
			auto_boost.last_result == CASE_AUTO_BOOST_NO_CURRENT ? 4U : 0U;
		if (fault && fault != previous_fault) {
			case_runtime_fault(fault); previous_fault = fault;
			case_event_add(&product_events, now / 1000, CASE_EVENT_FAULT, fault);
		}
		if (!fault) previous_fault = 0;
		char diag[96];
		snprintf(diag, sizeof(diag), "R=%u,F=%u,N=%u,L=%u,MEAN=%u,PEAK=%u,LOWWIN=%u,SERR=%d",
			case_retained.reset_cause, case_retained.last_fault,
			auto_boost.last_valid, auto_boost.last_load,
			auto_boost.last_mean_ma, auto_boost.last_peak_ma,
			auto_boost.low_windows, sensors_rc);
		case_sensor_service_set_diagnostics(diag);
		if (atomic_get(&ble_connected) && !atomic_get(&radio_closed) &&
		    now >= next_event_publish_ms) {
			publish_event_head(); next_event_publish_ms = now + 5000;
		}
		if (fuel_gauge.initialized && fuel_gauge.valid && now >= next_checkpoint_ms) {
			case_retained.magic = 0; /* incomplete saves are never restored */
			int size = case_fuel_gauge_save(case_retained.gauge, sizeof(case_retained.gauge));
			case_retained.gauge_size = size > 0 ? size : 0;
			case_retained.vbat_mv = gauge_vbat_mv ? gauge_vbat_mv : power.vbat_mv;
			case_retained.anchor = fuel_gauge.full_anchor_valid ?
				fuel_gauge.full_anchor_raw_soc_deci_percent : 0;
			case_state_commit(&case_retained);
			next_checkpoint_ms = now + 10000;
		}
		case_runtime_healthy(k_uptime_get());
		/* Radio teardown happens in main, never an IRQ/BT callback. Wait for
		 * the normal disconnection callback before closing the HCI transport.
		 * Keep the USB DFU context initialized and cable detection armed. */
		if (eco_mode && lid_closed && !debug_mode && !sensor_mode &&
		    !radio_sleeping && !atomic_get(&ble_connected)) {
			int sleep_rc = bt_disable();
			if (!sleep_rc) {
				radio_sleeping = true;
				(void)case_radio_failed(&radio_failures, true);
			}
			else {
				/* SDK can clear READY before returning a reset failure. */
				radio_sleeping = !bt_is_ready();
				case_runtime_fault(7);
				printk("Bluetooth sleep failed: %d\n", sleep_rc);
				if (case_radio_failed(&radio_failures, false) || radio_sleeping)
					case_runtime_hold_safe(i2c);
			}
		}
		bool idle = case_eco_idle_allowed(eco_mode, lid_closed,
			debug_mode, sensor_mode,
			power.vbus_present || case_eco_usb_present(), boost_on,
			case_charge_is_active(&charger),
			combined_requested || product_window ||
			case_low_battery_charger_blocks(false, charger.start_requested,
				charger.state == CASE_CHARGE_WAIT_VBUS),
			power_valid, fault != 0 || power_sample_misses != 0 || radio_failures != 0,
			usb_wake_ready && case_sensors_hall_wake_ready() && hall_stable >= 3,
			sleep_sensors && !sensors_rc && !profile_failures && radio_sleeping);
		if (usb_wake_ready) {
			int usb_rc = case_eco_usb_set_idle(eco_mode && lid_closed &&
				!debug_mode && !sensor_mode);
			if (usb_rc) {
				idle = false;
				case_runtime_fault(8);
				printk("USB ECO transition failed: %d; retry next cycle\n", usb_rc);
			}
		}
		int64_t deadline = product_mode && !product_window && !product_fault ?
			product_next_periodic_ms : 0;
		if (auto_boost.enabled && !auto_boost.running &&
		    (!deadline || auto_boost.next_start_ms < deadline))
			deadline = auto_boost.next_start_ms;
		uint32_t wait = case_eco_wait_ms(idle, power.vbat_mv, power.vsys_mv,
			k_uptime_get(), deadline);
		/* Recheck the physical wake levels after teardown to close the
		 * IRQ-before-sleep race. Near-empty cells never use the long wait. */
		if (idle && (case_sensors_hall_level() != 0 || case_eco_usb_present()))
			wait = 0;
		if (idle) case_eco_wait(wait);
		else k_sleep(K_MSEC(wait));
	}
}
