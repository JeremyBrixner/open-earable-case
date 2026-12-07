#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define K_FOREVER 0
#define K_MUTEX_DEFINE(name) static int name
struct k_work { int unused; };
struct fake_work { void (*handler)(struct k_work *); };
#define K_WORK_DELAYABLE_DEFINE(name, fn) static struct fake_work name = {fn}
static int64_t clock_ms;
static unsigned scheduled;
static void k_mutex_lock(int *m, int t) { (void)m; (void)t; }
static void k_mutex_unlock(int *m) { (void)m; }
static int64_t k_uptime_get(void) { return clock_ms; }
static int k_work_reschedule(struct fake_work *w, int ms)
{ (void)w; assert(ms == 25); scheduled++; return 0; }
#include "../src/status_led.c"
static uint8_t physical_mask;
static bool fail_write;
int i2c_write(const struct device *dev, const uint8_t *buf, uint32_t len,
              uint16_t addr)
{
    (void)dev; assert(len == 3 && addr == 0x6b);
    if (fail_write) return -EIO;
    uint16_t reg = ((uint16_t)buf[0] << 8) | buf[1];
    if (reg >= 0x0a03 && reg <= 0x0a08) {
        unsigned bit = 1U << ((reg - 0x0a03) / 2);
        if ((reg - 0x0a03) % 2) physical_mask &= ~bit;
        else physical_mask |= bit;
    }
    return 0;
}
int main(void)
{
    struct device dev = {0};
    assert(case_status_led_init(&dev) == 0);
    assert(case_status_led_update(&dev, CASE_LED_CASE_FULL, 0) == 0);
    assert(physical_mask == GREEN);
    case_status_led_usb(true, 0);
    assert(case_status_led_update(&dev, CASE_LED_CASE_FULL, 0) == 0);
    assert(physical_mask == 0);
    const int times[] = {150, 300, 450, 600, 750};
    const unsigned masks[] = {GREEN, 0, GREEN, 0, GREEN};
    for (unsigned i = 0; i < 5; i++) {
        clock_ms = times[i]; status_led_tick(NULL);
        assert(physical_mask == masks[i]);
    }
    unsigned before = scheduled;
    case_status_led_usb(true, 800);
    assert(scheduled == before);
    case_status_led_usb(false, 900); case_status_led_usb(true, 1000);
    assert(case_status_led_update(&dev, CASE_LED_FAULT, 1000) == 0);
    clock_ms = 1200; status_led_tick(NULL);
    assert(physical_mask != GREEN && !usb_event.active);
    case_status_led_usb(false, 1300); case_status_led_usb(true, 1400);
    assert(case_status_led_update(&dev, CASE_LED_CASE_FULL, 1400) == 0);
    fail_write = true;
    clock_ms = 1550; status_led_tick(NULL);
    assert(!usb_event.active);
    fail_write = false;
    assert(case_status_led_init(&dev) == 0);
    assert(case_status_led_update(&dev, CASE_LED_OFF, 1600) == 0);
    assert(physical_mask == 0);
    case_status_led_usb(false, 1700);
    /* An odd uptime used to begin in the OFF half of the global pattern.
     * The supply indicator must now start ON and keep its own cadence. */
    assert(case_status_led_update(&dev, CASE_LED_BATTERY_LOAD, 1701) == 0);
    assert(physical_mask == (RED | GREEN));
    assert(case_status_led_update(&dev, CASE_LED_BATTERY_LOAD, 2700) == 0);
    assert(physical_mask == (RED | GREEN));
    assert(case_status_led_update(&dev, CASE_LED_BATTERY_LOAD, 2701) == 0);
    assert(physical_mask == 0);
    assert(case_status_led_update(&dev, CASE_LED_BATTERY_LOAD, 3701) == 0);
    assert(physical_mask == (RED | GREEN));
    assert(case_status_led_update(&dev, CASE_LED_OFF, 4701) == 0);
    assert(physical_mask == 0);
    assert(case_status_led_update(&dev, CASE_LED_BATTERY_LOAD, 5701) == 0);
    assert(physical_mask == (RED | GREEN));
    assert(case_status_led_update(&dev, CASE_LED_FAULT, 6000) == 0);
    assert(physical_mask == RED);
    /* Each battery color gets one visible 500-ms pulse, even over steady
     * green. No changes to the underlying status or its phase origin. */
    const unsigned soc[] = {200, 201, 800, 801};
    const unsigned color[] = {RED, RED | GREEN, RED | GREEN, GREEN};
    for (unsigned i = 0; i < 4; ++i) {
        int64_t start = 7000 + 1000 * i;
        case_status_led_lid(0, true, soc[i], start - 100);
        case_status_led_lid(1, true, soc[i], start);
        assert(case_status_led_update(&dev, CASE_LED_CASE_FULL, start) == 0);
        assert(physical_mask == 0);
        clock_ms = start + 150; status_led_tick(NULL);
        assert(physical_mask == color[i]);
        clock_ms = start + 649; status_led_tick(NULL);
        assert(physical_mask == color[i]);
        clock_ms = start + 650; status_led_tick(NULL);
        assert(physical_mask == 0);
        clock_ms = start + 800; status_led_tick(NULL);
        assert(physical_mask == GREEN);
        case_status_led_lid(1, true, 0, start + 850);
        assert(!battery_event.pending && !battery_event.active);
    }
    case_status_led_lid(0, true, 500, 11000);
    case_status_led_lid(1, true, 500, 11100);
    assert(case_status_led_update(&dev, CASE_LED_FAULT, 11100) == 0);
    assert(!battery_event.pending && !battery_event.active);
    clock_ms = 11250; status_led_tick(NULL);
    assert(physical_mask != (RED | GREEN));
    /* Existing USB confirmation is shown before a pending lid indication. */
    case_status_led_lid(0, true, 500, 12000);
    case_status_led_usb(true, 12100);
    case_status_led_lid(1, true, 500, 12100);
    assert(case_status_led_update(&dev, CASE_LED_OFF, 12100) == 0);
    clock_ms = 12250; status_led_tick(NULL);
    assert(physical_mask == GREEN);
    clock_ms = 12850; status_led_tick(NULL);
    assert(physical_mask == 0 && battery_event.active);
    clock_ms = 13000; status_led_tick(NULL);
    assert(physical_mask == (RED | GREEN));
    fail_write = true;
    clock_ms = 13500; status_led_tick(NULL);
    assert(!battery_event.active && !battery_event.pending);
    fail_write = false;
    assert(case_status_led_init(&dev) == 0);
    assert(case_status_led_update(&dev, CASE_LED_OFF, 13600) == 0);
    assert(physical_mask == 0);
    puts("PASS: LED writes, USB and battery pulses, thresholds, restore, fault and I2C failure");
}
