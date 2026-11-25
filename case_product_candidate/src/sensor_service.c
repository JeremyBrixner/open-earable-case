#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include "power_telemetry.h"
#include "sensor_service.h"
#include "eco_runtime.h"
#include "command_reply.h"

#define TEXT_SIZE 96
#define SENSOR_VALUE_COUNT 20
#define CASE_UUID(n) BT_UUID_DECLARE_128(BT_UUID_128_ENCODE(0xc35e0000 + (n), 0x5340, 0x4b35, 0x8a01, 0x112233445566))

static char values[SENSOR_VALUE_COUNT][TEXT_SIZE] = {
	"WAIT", "WAIT", "WAIT", "WAIT", "WAIT", "WAIT", "WAIT", "WAIT",
	"CHARGE:OFF", "WRITE:HELP", "C=OFF,I=A200,B=OFF,S=ON", "NA:OFF",
	"RAW:NA", "OFF", "EMPTY", "NA:WAIT", "SOC=NA,CASE=OFF,USB=0,HP=OFF",
	"EVENTS EMPTY", "BOOT", "BOOT"
};
static bool debug_enabled;
static bool sensor_mode_enabled;
static bool command_reply_latched;
K_MUTEX_DEFINE(values_lock);
static char pending_command[32];
static bool command_pending;
K_MUTEX_DEFINE(command_lock);
static const struct device *const bmi = DEVICE_DT_GET(DT_NODELABEL(bmi270));
static const struct device *const bme = DEVICE_DT_GET(DT_NODELABEL(bme280));
static const struct gpio_dt_spec hall = GPIO_DT_SPEC_GET(DT_NODELABEL(hall_input), gpios);
static bool hall_ready;
static bool live_configured;
static bool bmi_ready;
static bool sleep_configured;
static bool profile_valid;
static bool hall_irq_ready;
static struct gpio_callback hall_callback;
static void hall_edge(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	ARG_UNUSED(dev); ARG_UNUSED(cb); ARG_UNUSED(pins);
	case_eco_wake();
}
bool case_sensors_hall_wake_ready(void) { return hall_irq_ready; }
static atomic_t motion_pending;
static const struct sensor_trigger motion_trigger = {
	.type = SENSOR_TRIG_MOTION, .chan = SENSOR_CHAN_ACCEL_XYZ,
};
static void motion_callback(const struct device *dev, const struct sensor_trigger *trigger)
{
	ARG_UNUSED(dev); ARG_UNUSED(trigger);
	/* No I2C, BLE or queue manipulation in this callback. Saturate at 1000. */
	atomic_val_t old = atomic_get(&motion_pending);
	while (old < 1000 && !atomic_cas(&motion_pending, old, old + 1))
		old = atomic_get(&motion_pending);
}
unsigned int case_sensors_take_motion(void)
{
	return (unsigned int)atomic_set(&motion_pending, 0);
}

static ssize_t read_text(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			 void *buf, uint16_t len, uint16_t offset)
{
	/* Sensor mode grants read-only measurements; manual controls and RAM
	 * history remain restricted to DEBUG ON. */
	bool sensor_value = false;
	for (unsigned int i = 0; i < 8; ++i)
		if (attr->user_data == values[i]) sensor_value = true;
	if (!debug_enabled &&
	    !(sensor_mode_enabled && sensor_value) &&
	    attr->user_data != values[9] &&
	    attr->user_data != values[17] &&
	    attr->user_data != values[19] &&
	    attr->user_data != values[15] && attr->user_data != values[16])
		return BT_GATT_ERR(BT_ATT_ERR_READ_NOT_PERMITTED);
	char copy[TEXT_SIZE];
	k_mutex_lock(&values_lock, K_FOREVER);
	memcpy(copy, attr->user_data, sizeof(copy));
	k_mutex_unlock(&values_lock);
	return bt_gatt_attr_read(conn, attr, buf, len, offset, copy, strlen(copy));
}

#define SENSOR_CHAR(n, description) \
	BT_GATT_CHARACTERISTIC(CASE_UUID(n), BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY, \
		BT_GATT_PERM_READ, read_text, NULL, values[(n) - 1]), \
	BT_GATT_CUD(description, BT_GATT_PERM_READ), \
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE)

static ssize_t write_control_command(struct bt_conn *conn,
				    const struct bt_gatt_attr *attr,
				    const void *buf, uint16_t len,
				    uint16_t offset, uint8_t flags)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(flags);
	if (offset != 0 || !buf || len == 0 || len >= sizeof(pending_command)) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}

	uint16_t original_len = len;
	char command[sizeof(pending_command)] = {0};
	memcpy(command, buf, len);
	for (uint16_t i = 0; i < len; ++i) {
		if (command[i] >= 'a' && command[i] <= 'z') command[i] -= 'a' - 'A';
	}
	while (len && (command[len - 1] == '\n' || command[len - 1] == '\r' ||
		       command[len - 1] == ' ')) command[--len] = '\0';
	if (!len) return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);

	k_mutex_lock(&command_lock, K_FOREVER);
	if (command_pending) {
		k_mutex_unlock(&command_lock);
		return BT_GATT_ERR(BT_ATT_ERR_PROCEDURE_IN_PROGRESS);
	}
	snprintf(pending_command, sizeof(pending_command), "%s", command);
	k_mutex_lock(&values_lock, K_FOREVER);
	command_reply_latched = true;
	snprintf((char *)attr->user_data, TEXT_SIZE, "QUEUED:%s", command);
	k_mutex_unlock(&values_lock);
	/* Publish QUEUED before main can consume this request. */
	command_pending = true;
	k_mutex_unlock(&command_lock);
	return original_len;
}

BT_GATT_SERVICE_DEFINE(case_sensor_service,
	BT_GATT_PRIMARY_SERVICE(CASE_UUID(0)),
	SENSOR_CHAR(1, "Acceleration X,Y,Z [mm/s2]"),
	SENSOR_CHAR(2, "Gyroscope X,Y,Z [mrad/s]"),
	SENSOR_CHAR(3, "Temperature [C], humidity [%RH]"),
	SENSOR_CHAR(4, "Pressure [hPa]"),
	SENSOR_CHAR(5, "VBAT, VSYS [mV]"),
	SENSOR_CHAR(6, "VBUS [mV], present [0/1]"),
	SENSOR_CHAR(7, "Battery NTC [C],ohm,raw,status"),
	SENSOR_CHAR(8, "nPM1300 die [C],raw,status"),
	SENSOR_CHAR(9, "Charger state"),
	SENSOR_CHAR(11, "Lab state: charge,current,boost,sensors"),
	SENSOR_CHAR(12, "IBAT approx [mA],VBAT [mV],raw,status"),
	BT_GATT_CHARACTERISTIC(CASE_UUID(10),
		BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE,
		BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
		read_text, write_control_command, values[9]),
	BT_GATT_CUD("Lab command; write HELP for list", BT_GATT_PERM_READ),
	SENSOR_CHAR(13, "Hall_OUT raw GPIO level [0/1]; P0.22"),
	SENSOR_CHAR(14, "External sensor unavailable in this version"),
	SENSOR_CHAR(15, "RAM charging history; LOG NEXT / LOG ACK sequence"),
	SENSOR_CHAR(16, "Fuel gauge SoC [0.1%]; Jauch model, 25C profile"),
	SENSOR_CHAR(17, "Case status: SOC,CASE,USB,HP,LID,LOW,FAULT"),
	SENSOR_CHAR(18, "Motion/system events; EVENTS NEXT/ACK sequence"),
	SENSOR_CHAR(19, "Reset/fault/load diagnostics; debug only"),
	SENSOR_CHAR(20, "Automatic system messages; separate from command replies"));

static void publish_extra_value(unsigned int number, const char *text)
{
	k_mutex_lock(&values_lock, K_FOREVER);
	snprintf(values[number - 1], TEXT_SIZE, "%s", text);
	k_mutex_unlock(&values_lock);
	if (bt_is_ready() && (debug_enabled || number == 16 || number == 17 || number == 18 || number == 20))
		(void)bt_gatt_notify_uuid(NULL, CASE_UUID(number),
			case_sensor_service.attrs, text, strlen(text));
}

void case_sensor_service_set_debug(bool enabled)
{
	debug_enabled = enabled;
}

void case_sensor_service_set_sensor_mode(bool enabled)
{
	sensor_mode_enabled = enabled;
}

void case_sensor_service_set_product_status(const char *status)
{
	publish_extra_value(17, status ? status : "SOC=NA,CASE=FAULT");
}
void case_sensor_service_set_events(const char *status)
{
	publish_extra_value(18, status ? status : "EVENTS EMPTY");
}
void case_sensor_service_set_diagnostics(const char *status)
{
	publish_extra_value(19, status ? status : "NA");
}

int case_sensors_init(void)
{
	/* The optional Hall input must not prevent the proven power/sensor boot
	 * path from starting if its GPIO cannot be configured. */
	hall_ready = gpio_is_ready_dt(&hall) &&
		gpio_pin_configure_dt(&hall, GPIO_INPUT) == 0;
	if (hall_ready) {
		gpio_init_callback(&hall_callback, hall_edge, BIT(hall.pin));
		hall_irq_ready = gpio_add_callback(hall.port, &hall_callback) == 0 &&
			gpio_pin_interrupt_configure_dt(&hall, GPIO_INT_EDGE_BOTH) == 0;
	}
	int rc = device_init(bmi);
	if (rc || !device_is_ready(bmi)) return rc ? rc : -ENODEV;
	bmi_ready = true;

	const struct {
		enum sensor_channel channel;
		enum sensor_attribute attribute;
		int value;
	} setup[] = {
		{SENSOR_CHAN_ACCEL_XYZ, SENSOR_ATTR_FULL_SCALE, 2},
		{SENSOR_CHAN_ACCEL_XYZ, SENSOR_ATTR_OVERSAMPLING, 1},
		{SENSOR_CHAN_ACCEL_XYZ, SENSOR_ATTR_SAMPLING_FREQUENCY, 100},
		{SENSOR_CHAN_GYRO_XYZ, SENSOR_ATTR_FULL_SCALE, 500},
		{SENSOR_CHAN_GYRO_XYZ, SENSOR_ATTR_OVERSAMPLING, 1},
		{SENSOR_CHAN_GYRO_XYZ, SENSOR_ATTR_SAMPLING_FREQUENCY, 100},
	};

	for (size_t i = 0; i < ARRAY_SIZE(setup); ++i) {
		struct sensor_value value = {.val1 = setup[i].value};
		rc = sensor_attr_set(bmi, setup[i].channel, setup[i].attribute, &value);
		if (rc) {
			return rc;
		}
	}
	live_configured = true;
	profile_valid = true;
	return case_sensors_set_live(false);
}

int case_sensors_set_live(bool live)
{
	if (!bmi_ready) return -ENODEV;
	if (profile_valid && !sleep_configured && live == live_configured) return 0;
	profile_valid = false;
	struct sensor_value rate = {.val1 = live ? 100 : 50};
	int rc = sensor_attr_set(bmi, SENSOR_CHAN_ACCEL_XYZ,
		SENSOR_ATTR_SAMPLING_FREQUENCY, &rate);
	rate.val1 = live ? 100 : 0; /* disable the gyro outside live/debug */
	if (!rc) rc = sensor_attr_set(bmi, SENSOR_CHAN_GYRO_XYZ,
		SENSOR_ATTR_SAMPLING_FREQUENCY, &rate);
	struct sensor_value threshold = {.val1 = 0, .val2 = 80000}; /* 0.08 g */
	struct sensor_value duration = {.val1 = 160}; /* ms, driver convention */
	if (!rc) rc = sensor_attr_set(bmi, SENSOR_CHAN_ACCEL_XYZ,
		SENSOR_ATTR_SLOPE_TH, &threshold);
	if (!rc) rc = sensor_attr_set(bmi, SENSOR_CHAN_ACCEL_XYZ,
		SENSOR_ATTR_SLOPE_DUR, &duration);
	if (!rc) rc = sensor_trigger_set(bmi, &motion_trigger,
		live ? NULL : motion_callback);
	if (!rc) {
		live_configured = live;
		sleep_configured = false;
		profile_valid = true;
	}
	return rc;
}

int case_sensors_set_sleep(bool sleep)
{
	if (!sleep) return case_sensors_set_live(false);
	if (!bmi_ready) return -ENODEV;
	if (profile_valid && sleep_configured) return 0;
	profile_valid = false;
	/* Disable the any-motion feature before disabling its accelerometer.
	 * ODR=0 is implemented by this SDK driver as clearing PWR_CTRL enables. */
	int rc = sensor_trigger_set(bmi, &motion_trigger, NULL);
	struct sensor_value off = {0};
	if (!rc) rc = sensor_attr_set(bmi, SENSOR_CHAN_GYRO_XYZ,
		SENSOR_ATTR_SAMPLING_FREQUENCY, &off);
	if (!rc) rc = sensor_attr_set(bmi, SENSOR_CHAN_ACCEL_XYZ,
		SENSOR_ATTR_SAMPLING_FREQUENCY, &off);
	if (!rc) {
		atomic_set(&motion_pending, 0);
		sleep_configured = true;
		profile_valid = true;
	}
	/* BME280 is built in forced mode: without fetch it returns to sleep
	 * after its last conversion. No periodic measurement remains enabled. */
	return rc;
}

int case_sensors_sample_hall(void)
{
	char next[TEXT_SIZE];
	int level = case_sensors_hall_level();

	if (level < 0) {
		snprintf(next, sizeof(next), "ERR:%d", level);
	} else {
		/* Do not equate a voltage level with lid/magnet state until the
		 * exact DRV5032 variant and magnetic orientation are verified. */
		snprintf(next, sizeof(next), "RAW:%d", level);
	}
	if (strcmp(values[12], next)) publish_extra_value(13, next);
	return level < 0 ? level : 0;
}

int case_sensors_hall_level(void)
{
	return hall_ready ? gpio_pin_get_dt(&hall) : -ENODEV;
}

int case_sensors_extra_enable(void)
{
	return -ENOTSUP;
}

void case_sensors_extra_disable(void)
{
}

bool case_sensors_extra_is_enabled(void)
{
	return false;
}

int case_sensors_sample_extra(void)
{
	return -ENOTSUP;
}

static void format_hundredths(char *out, size_t size, int64_t value)
{
	bool negative = value < 0;
	uint64_t magnitude = negative ? (uint64_t)-value : (uint64_t)value;
	snprintf(out, size, "%s%llu.%02llu", negative ? "-" : "",
		 (unsigned long long)(magnitude / 100),
		 (unsigned long long)(magnitude % 100));
}

int case_sensors_sample(void)
{
	char next[4][TEXT_SIZE] = {{0}};
	struct sensor_value acc[3], gyr[3], temp, humidity, pressure;
	int motion_rc = sensor_sample_fetch(bmi);
	if (!motion_rc) motion_rc = sensor_channel_get(bmi, SENSOR_CHAN_ACCEL_XYZ, acc);
	if (!motion_rc) motion_rc = sensor_channel_get(bmi, SENSOR_CHAN_GYRO_XYZ, gyr);
	if (motion_rc) {
		snprintf(next[0], TEXT_SIZE, "ERR:%d", motion_rc);
		snprintf(next[1], TEXT_SIZE, "ERR:%d", motion_rc);
	} else {
		snprintf(next[0], TEXT_SIZE, "%lld,%lld,%lld",
			 (long long)sensor_value_to_milli(&acc[0]),
			 (long long)sensor_value_to_milli(&acc[1]),
			 (long long)sensor_value_to_milli(&acc[2]));
		snprintf(next[1], TEXT_SIZE, "%lld,%lld,%lld",
			 (long long)sensor_value_to_milli(&gyr[0]),
			 (long long)sensor_value_to_milli(&gyr[1]),
			 (long long)sensor_value_to_milli(&gyr[2]));
	}

 int env_rc = device_is_ready(bme) ? sensor_sample_fetch(bme) : -ENODEV;
	if (!env_rc) env_rc = sensor_channel_get(bme, SENSOR_CHAN_AMBIENT_TEMP, &temp);
	if (!env_rc) env_rc = sensor_channel_get(bme, SENSOR_CHAN_HUMIDITY, &humidity);
	if (!env_rc) env_rc = sensor_channel_get(bme, SENSOR_CHAN_PRESS, &pressure);
	if (env_rc) {
		snprintf(next[2], TEXT_SIZE, "ERR:%d", env_rc);
		snprintf(next[3], TEXT_SIZE, "ERR:%d", env_rc);
	} else {
		char t[16], h[16];
		format_hundredths(t, sizeof(t), sensor_value_to_milli(&temp) / 10);
		format_hundredths(h, sizeof(h), sensor_value_to_milli(&humidity) / 10);
		snprintf(next[2], TEXT_SIZE, "%s,%s", t, h);
		format_hundredths(next[3], TEXT_SIZE, sensor_value_to_milli(&pressure));
	}

	k_mutex_lock(&values_lock, K_FOREVER);
	memcpy(values, next, sizeof(next));
	k_mutex_unlock(&values_lock);
	for (unsigned int i = 0; (debug_enabled || sensor_mode_enabled) && i < 4; ++i) {
		(void)bt_gatt_notify(NULL, &case_sensor_service.attrs[2 + 4 * i],
				     next[i], strlen(next[i]));
	}

	return motion_rc ? motion_rc : env_rc;
}

static void format_millicelsius(char *out, size_t size, int32_t value)
{
	bool negative = value < 0;
	uint32_t magnitude = negative ? (uint32_t)-(int64_t)value : (uint32_t)value;

	snprintf(out, size, "%s%u.%02u", negative ? "-" : "",
		 magnitude / 1000U, (magnitude % 1000U) / 10U);
}

static void publish_power(char next[4][TEXT_SIZE])
{
	k_mutex_lock(&values_lock, K_FOREVER);
	memcpy(&values[4], next, sizeof(char[4][TEXT_SIZE]));
	k_mutex_unlock(&values_lock);

	for (unsigned int i = 0; (debug_enabled || sensor_mode_enabled) && i < 4; ++i) {
		(void)bt_gatt_notify(NULL, &case_sensor_service.attrs[2 + 4 * (i + 4)],
				     next[i], strlen(next[i]));
	}
}

void case_sensor_service_set_power(const struct case_power_telemetry *power)
{
	char next[4][TEXT_SIZE] = {{0}};
	char ntc_temperature[16];
	char die_temperature[16];

	format_millicelsius(ntc_temperature, sizeof(ntc_temperature),
			       power->ntc_millicelsius);
	format_millicelsius(die_temperature, sizeof(die_temperature),
			       power->die_millicelsius);
	snprintf(next[0], TEXT_SIZE, "%u,%u", power->vbat_mv, power->vsys_mv);
	snprintf(next[1], TEXT_SIZE, "%u,%u", power->vbus_mv,
		 power->vbus_present ? 1U : 0U);
	snprintf(next[2], TEXT_SIZE, "%s,%u,%u,00", ntc_temperature,
		 power->ntc_ohms, power->ntc_raw);
	snprintf(next[3], TEXT_SIZE, "%s,%u,00", die_temperature,
		 power->die_raw);
	publish_power(next);
}

void case_sensor_service_set_charge_thermal(uint16_t ntc_raw, uint16_t die_raw,
					    uint8_t ntc_status,
					    uint8_t die_status)
{
	char ntc_text[TEXT_SIZE] = {0};
	char die_text[TEXT_SIZE] = {0};
	char temperature[16];
	uint32_t ohms = 0;
	int32_t ntc_millicelsius = 0;

	if (case_power_decode_ntc(ntc_raw, &ohms, &ntc_millicelsius)) {
		snprintf(ntc_text, sizeof(ntc_text), "RAW:%u,N%02x",
			 ntc_raw, ntc_status);
	} else {
		format_millicelsius(temperature, sizeof(temperature),
				       ntc_millicelsius);
		snprintf(ntc_text, sizeof(ntc_text), "%s,%u,%u,%02x",
			 temperature, ohms, ntc_raw, ntc_status);
	}
	if (die_raw == 0 || die_raw >= 1023) {
		snprintf(die_text, sizeof(die_text), "RAW:%u,D%02x",
			 die_raw, die_status);
	} else {
		format_millicelsius(temperature, sizeof(temperature),
				       case_power_decode_die(die_raw));
		snprintf(die_text, sizeof(die_text), "%s,%u,%02x",
			 temperature, die_raw, die_status);
	}

	k_mutex_lock(&values_lock, K_FOREVER);
	snprintf(values[6], TEXT_SIZE, "%s", ntc_text);
	snprintf(values[7], TEXT_SIZE, "%s", die_text);
	k_mutex_unlock(&values_lock);
	if (debug_enabled || sensor_mode_enabled) {
		(void)bt_gatt_notify(NULL, &case_sensor_service.attrs[2 + 4 * 6],
				     ntc_text, strlen(ntc_text));
		(void)bt_gatt_notify(NULL, &case_sensor_service.attrs[2 + 4 * 7],
				     die_text, strlen(die_text));
	}
}

void case_sensor_service_set_power_error(int error)
{
	char next[4][TEXT_SIZE] = {{0}};

	for (unsigned int i = 0; i < 4; ++i) {
		snprintf(next[i], TEXT_SIZE, "ERR:%d", error);
	}
	publish_power(next);
}

void case_sensor_service_set_battery_current(
	const struct case_battery_current_sample *sample, int error)
{
	char next[TEXT_SIZE] = {0};

	if (sample && !error) {
		snprintf(next, sizeof(next), "%u,%u,%u,%02x",
			 sample->ibat_ma, sample->vbat_mv, sample->ibat_raw,
			 sample->ibat_status);
		/* Charging has no off-only power snapshot, so publish its fresh
		 * VBAT. In discharge mode keep the valid VSYS/VBAT snapshot intact;
		 * the current characteristic already carries its paired VBAT. */
		if (sample->ibat_status != 0x04) {
			char battery[TEXT_SIZE] = {0};
			snprintf(battery, sizeof(battery), "%u,", sample->vbat_mv);
			k_mutex_lock(&values_lock, K_FOREVER);
			snprintf(values[4], TEXT_SIZE, "%s", battery);
			k_mutex_unlock(&values_lock);
			if (debug_enabled) (void)bt_gatt_notify(NULL,
				&case_sensor_service.attrs[2 + 4 * 4],
				battery, strlen(battery));
		}
	} else if (error == -EAGAIN) {
		snprintf(next, sizeof(next), "NA:INVALID");
	} else if (error) {
		snprintf(next, sizeof(next), "NA:ERR:%d", error);
	} else {
		snprintf(next, sizeof(next), "NA:OFF");
	}
	k_mutex_lock(&values_lock, K_FOREVER);
	snprintf(values[11], TEXT_SIZE, "%s", next);
	k_mutex_unlock(&values_lock);
	if (debug_enabled) (void)bt_gatt_notify(NULL,
		&case_sensor_service.attrs[2 + 4 * 10], next, strlen(next));
}

void case_sensor_service_set_fuel_gauge(bool valid, uint16_t soc_deci_percent)
{
	char text[TEXT_SIZE];
	if (valid) {
		snprintf(text, sizeof(text), "EST:%u.%u,MODEL=LP523450JUNEU_25C",
			 soc_deci_percent / 10, soc_deci_percent % 10);
	} else {
		snprintf(text, sizeof(text), "NA:NO_FRESH_CURRENT");
	}
	publish_extra_value(16, text);
}

void case_sensor_service_set_charge_status(const char *status)
{
	char next[TEXT_SIZE] = {0};

	snprintf(next, sizeof(next), "%s", status ? status : "ERR");
	k_mutex_lock(&values_lock, K_FOREVER);
	memcpy(values[8], next, sizeof(next));
	k_mutex_unlock(&values_lock);
	if (debug_enabled) (void)bt_gatt_notify(NULL,
		&case_sensor_service.attrs[2 + 4 * 8], next, strlen(next));
}

void case_sensor_service_set_control_status(const char *status)
{
	char next[TEXT_SIZE] = {0};
	snprintf(next, sizeof(next), "%s", status ? status : "ERR");
	k_mutex_lock(&values_lock, K_FOREVER);
	memcpy(values[10], next, sizeof(next));
	k_mutex_unlock(&values_lock);
	/* Characteristic 11 is placed directly after the first nine sensor
	 * characteristics, so its value attribute follows the same stride. */
	if (debug_enabled) (void)bt_gatt_notify(NULL,
		&case_sensor_service.attrs[2 + 4 * 9], next, strlen(next));
}

void case_sensor_service_set_command_result(const char *status)
{
	const char *text = status ? status : "ERR";
	k_mutex_lock(&values_lock, K_FOREVER);
	bool changed = strcmp(values[19], text) != 0;
	snprintf(values[19], TEXT_SIZE, "%s", text);
	case_reply_write(values[9], TEXT_SIZE, text, command_reply_latched, false);
	k_mutex_unlock(&values_lock);
	if (changed && bt_is_ready())
		(void)bt_gatt_notify_uuid(NULL, CASE_UUID(20),
			case_sensor_service.attrs, text, strlen(text));
}

void case_sensor_service_set_command_reply(const char *status)
{
	k_mutex_lock(&values_lock, K_FOREVER);
	command_reply_latched = true;
	case_reply_write(values[9], TEXT_SIZE, status, true, true);
	k_mutex_unlock(&values_lock);
}

void case_sensor_service_set_history(const char *status)
{
	publish_extra_value(15, status ? status : "ERR");
}

bool case_sensor_service_take_command(char *command, size_t size)
{
	if (!command || !size) return false;
	k_mutex_lock(&command_lock, K_FOREVER);
	bool present = command_pending;
	if (present) {
		snprintf(command, size, "%s", pending_command);
		pending_command[0] = '\0';
		command_pending = false;
	}
	k_mutex_unlock(&command_lock);
	return present;
}
