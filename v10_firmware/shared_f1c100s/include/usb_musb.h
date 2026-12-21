/* V10-R16: native F1C100s USB device-controller driver (polled). Reconstructed from the stock init sequence (usb_set_mode 0x8001FE88 and its leaf routines) and the stock ISR /
 * EP0 handler (0x800204A8 / 0x800201D8). Uses NO stock code or RAM. Polled, not interrupt driven (see docs/V10_R16_REPORT.md section 4): the native firmware installs no interrupt
 * vectors and masks IRQ/FIQ at start; usb_musb_poll() is the same bounded body an ISR would run. All routines are non-blocking except the bounded, fixed-length init. Not validated on hardware. */
#ifndef USB_MUSB_H
#define USB_MUSB_H
#include <stdint.h>
#include "usb_dev.h"
enum { USB_OK = 0, USB_ERR_STATE = -1, USB_ERR_RANGE = -2 };
struct usb_musb {
    struct usb_dev dev;
    uint8_t inited, connected, speed_known, ep0_state, set_addr_pending, need_zlp, bulk_cfg, _pad;
    const uint8_t *ep0_p; uint16_t ep0_left, ep0_total, ep0_wlen; uint8_t ep0_out[8];
    uint16_t bulk_maxp;                     /* current bulk packet size (0 until configured) */
    uint32_t fifo_next;                     /* FIFO allocator (bytes) */
    uint32_t n_reset, n_suspend, n_resume, n_disc, n_setup, n_stall, n_setupend;
    uint8_t last_cfg_ev;
};
int  usb_musb_init(struct usb_musb *u);        /* clocks, PHY, device-mode routing, interrupt masks; does not connect to the bus */
int  usb_musb_connect(struct usb_musb *u);     /* HSEN + SOFTCONN (as stock, last step) */
void usb_musb_disconnect(struct usb_musb *u);  /* SOFTCONN off, state reset */
void usb_musb_poll(struct usb_musb *u);        /* bounded: bus events, EP0 (at most one SETUP/data step), nothing else */
/* bulk endpoint 1 (IN 0x81 / OUT 0x01); all return immediately */
int  usb_bulk_in_ready(struct usb_musb *u);                          /* 1: configured, not halted, FIFO free */
int  usb_bulk_in_write(struct usb_musb *u, const uint8_t *p, unsigned n);   /* n <= maxp; 0 ok, <0 not ready */
unsigned usb_bulk_out_avail(struct usb_musb *u);                     /* bytes in the pending OUT packet (0 none) */
unsigned usb_bulk_out_read(struct usb_musb *u, uint8_t *p, unsigned max);   /* reads (and releases) the whole pending packet; returns 0 and leaves it if max < avail */
#endif
