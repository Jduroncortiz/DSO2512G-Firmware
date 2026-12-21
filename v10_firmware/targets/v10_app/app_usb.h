/* V10-R16: glue between the application (app.c) and the native USB subsystem (usb_musb + usb_cdc + dso_proto + dso_snap). NOT hardware validated; USB failure never affects the instrument. */
#ifndef V10_APP_USB_H
#define V10_APP_USB_H
#include "app.h"
#include "usb_cdc.h"
#include "dso_proto.h"
struct app_usb {
    struct app *app; struct usb_musb mu; struct usb_cdc cdc; struct dso_proto proto; struct dso_snapctl snaps; struct dso_ops ops;
    int usb_err; uint8_t active;
};
/* Publishes snapshots (installs app->on_capture), initialises the controller and connects. now = 3 MHz down counter. Returns 0, or a usb error (instrument keeps running, USB stays inactive). */
int  app_usb_init(struct app_usb *u, struct app *a, uint32_t (*now)(void));
void app_usb_service(struct app_usb *u);   /* bounded; call from the main loop as often as possible */
/* exposed for host tests */
void app_usb_publish(void *ctx, struct app *a);
void app_usb_info(void *ctx, struct dso_info *o);
int  app_usb_ctl(void *ctx, unsigned item, int dir);
#endif
