#include <zephyr/kernel.h>
#include <errno.h>
#include <zephyr/usb/usbd.h>
#include <hal/nrf_usbreg.h>
#include "eco_runtime.h"

K_SEM_DEFINE(eco_wake, 0, 1);
static usbd_msg_cb_t previous_usb_callback;
static struct usbd_context *usb_context;
static bool usb_sleeping;

void case_eco_wake(void) { k_sem_give(&eco_wake); }

static void usb_message(struct usbd_context *const ctx,
	const struct usbd_msg *const msg)
{
	/* Do not touch descriptors, pull-up, controller state or DFU. */
	if (msg->type == USBD_MSG_VBUS_READY || msg->type == USBD_MSG_VBUS_REMOVED ||
	    msg->type == USBD_MSG_UDC_ERROR || msg->type == USBD_MSG_STACK_ERROR)
		case_eco_wake();
	if (previous_usb_callback) previous_usb_callback(ctx, msg);
}

bool case_eco_usb_init(void)
{
	/* The SDK CDC initializer owns this context. Use the public iterable
	 * context API and retain its callback instead of changing SDK files. */
	STRUCT_SECTION_FOREACH(usbd_context, ctx) {
		if (ctx->dev != DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0))) continue;
		previous_usb_callback = ctx->msg_cb;
		int rc = usbd_msg_register_cb(ctx, usb_message);
		if (!rc) usb_context = ctx;
		return rc == 0;
	}
	return false;
}

int case_eco_usb_set_idle(bool idle)
{
	if (!usb_context) return -ENODEV;
	/* Never shut down/uninitialize the context: nRF USBREG detection stays
	 * enabled across udc_disable. Public stack calls release/request HFXO;
	 * no raw writes to USBPULLUP or the controller. */
	idle = idle && !case_eco_usb_present();
	if (idle == usb_sleeping) return 0;
	int rc = idle ? usbd_disable(usb_context) : usbd_enable(usb_context);
	if (!rc || rc == -EALREADY) {
		usb_sleeping = idle;
		return 0;
	}
	return rc;
}

bool case_eco_usb_present(void)
{
	/* Read-only fallback for a lost event or a cable inserted before main.
	 * Charge admission still uses fresh independent PMIC telemetry. */
	return (nrf_usbreg_status_get(NRF_USBREGULATOR) &
		NRF_USBREG_STATUS_VBUSDETECT_MASK) != 0;
}

void case_eco_wait(uint32_t ms)
{
	/* Keep a pending edge: never reset the semaphore before sleeping. */
	if (ms) (void)k_sem_take(&eco_wake, K_MSEC(ms));
}
