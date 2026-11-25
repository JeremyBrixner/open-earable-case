#include <string.h>
#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/drivers/watchdog.h>
#include "product_runtime.h"
#include "power_safe.h"
#include "power_telemetry.h"
#include "eco_runtime.h"
#include "sensor_service.h"
#include "supervisor_policy.h"
#include <zephyr/bluetooth/bluetooth.h>

/* No flash layout change: only software/watchdog-reset retention, not Ship
 * or loss of supply. Never persist output-enable or debug state. */
struct case_retained_state case_retained __attribute__((section(".noinit")));
/* Keep the reboot-loop latch independent of a gauge checkpoint which can
 * legitimately be interrupted mid-write by the watchdog. */
static uint32_t boot_marker __attribute__((section(".noinit")));
static uint32_t boot_failures __attribute__((section(".noinit")));
#define BOOT_MARKER 0x43534235U
static const struct device *const watchdog = DEVICE_DT_GET(DT_NODELABEL(wdt0));
static int watchdog_channel = -1;
static bool recovery;
bool case_runtime_boot(void)
{
	uint32_t cause = 0;
	(void)hwinfo_get_reset_cause(&cause);
	(void)hwinfo_clear_reset_cause();
	bool warm_reset = (cause & (RESET_SOFTWARE | RESET_WATCHDOG)) && !(cause & RESET_POR);
	boot_failures = case_boot_failure_count(boot_failures,
		warm_reset && boot_marker == BOOT_MARKER);
	boot_marker = BOOT_MARKER;
	bool warm = case_state_boot(&case_retained, warm_reset, cause);
	/* Count interrupted boots as well as watchdog resets. Clear only after
	 * a minute of completed main-loop iterations, never on entry to main. */
	case_retained.failures = boot_failures; case_state_commit(&case_retained);
	recovery = boot_failures >= 3;
	return warm;
}
bool case_runtime_recovery(void) { return recovery; }
int case_runtime_watchdog_start(void)
{
	if (!device_is_ready(watchdog)) return -ENODEV;
	struct wdt_timeout_cfg cfg = {
		.window = {.min = 0, .max = 30000}, .flags = WDT_FLAG_RESET_SOC,
	};
	watchdog_channel = wdt_install_timeout(watchdog, &cfg);
	if (watchdog_channel < 0) return watchdog_channel;
	return wdt_setup(watchdog, WDT_OPT_PAUSE_HALTED_BY_DBG);
}
void case_runtime_healthy(int64_t now)
{
	if (watchdog_channel >= 0) (void)wdt_feed(watchdog, watchdog_channel);
	if (!recovery && now >= 60000 && case_retained.failures) {
		boot_failures = 0;
		case_retained.failures = 0; case_state_commit(&case_retained);
	}
}
void case_runtime_fault(uint32_t reason)
{
	if (reason && case_retained.last_fault != reason) {
		case_retained.last_fault = reason; case_state_commit(&case_retained);
	}
}
void case_runtime_hold_safe(const struct device *i2c)
{
	/* Third interrupted boot: preserve the kernel's USB SMP update path.
	 * No auto charging, no Boost, no blind retry/reboot loop. */
	int64_t entered = k_uptime_get();
	int64_t next_ship_ms = 0;
	bool pmic_usb_present = false;
	(void)case_sensors_set_sleep(true);
	if (bt_is_ready()) (void)bt_disable();
	for (;;) {
		int64_t now = k_uptime_get();
		bool physical_usb = case_eco_usb_present();
		bool usb = physical_usb || pmic_usb_present;
		/* No ADC dependence: even a missing/implausible ADC reading or
		 * VBAT <3 V must not veto a guarded battery isolation request.
		 * Never enable charging in this recovery loop. */
		if (case_recovery_ship_due(physical_usb, now, next_ship_ms)) {
			next_ship_ms = now + 60000;
			int ship_rc = case_power_enter_ship(i2c);
			if (ship_rc && ship_rc != -EBUSY) case_runtime_fault(9);
			/* -EBUSY is independent PMIC proof of USB; keep DFU available
			 * even if the MCU's VBUS wiring is defective. Recheck in 60 s. */
			pmic_usb_present = ship_rc == -EBUSY;
			usb = physical_usb || pmic_usb_present;
		} else if (usb) {
			if (case_power_force_safe(i2c)) case_runtime_fault(9);
		}
		(void)case_eco_usb_set_idle(!usb);
		case_runtime_healthy(0);
		/* Stay in recovery until an explicit USB reset/update, but allow
		 * that reset to leave recovery after a stable minute. */
		if (case_retained.failures && k_uptime_get() - entered >= 60000) {
			boot_failures = 0;
			case_retained.failures = 0; case_state_commit(&case_retained);
		}
		/* If the PMIC is unreachable, software cannot guarantee physical
		 * battery isolation. Remain low duty-cycle, retry independently,
		 * retain watchdog and USB wake; never claim Ship from a return code. */
		case_eco_wait(usb ? 1000 : 5000);
	}
}
