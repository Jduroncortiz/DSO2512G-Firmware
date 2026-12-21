/* V10-R16: CDC-ACM byte transport on bulk endpoint 1: bounded RX/TX rings, packet fragmentation, backpressure, connection epochs. No hardware access beyond the
 * usb_musb bulk calls; no stock code. Single-context (main loop) ownership: nothing here runs in interrupt context. */
#ifndef USB_CDC_H
#define USB_CDC_H
#include <stdint.h>
#include "usb_musb.h"
#define CDC_RX_LEN 1024u            /* power of two */
#define CDC_TX_LEN 2048u            /* power of two */
#define CDC_MAX_PKTS_PER_POLL 8u    /* bound per service call; 8 x 512 B = 4 KB per call at high speed */
struct usb_cdc {
    struct usb_musb *u;
    uint8_t rx[CDC_RX_LEN], tx[CDC_TX_LEN], pk[512];
    uint32_t rxh, rxt, txh, txt;
    uint32_t seen_epoch, epoch;                 /* epoch changes whenever the link was reset/reconfigured/disconnected: protocol state must be dropped */
    uint32_t (*now)(void); uint32_t stall_ticks, last_progress, tx_aborts;   /* host-not-reading watchdog (now() is a down counter: elapsed = last - now) */
    uint32_t rx_bytes, tx_bytes, rx_full_events;
    uint8_t host_open;                          /* DTR set by the host */
};
void cdc_init(struct usb_cdc *c, struct usb_musb *u, uint32_t (*now)(void), uint32_t stall_ticks);   /* stall_ticks in now() units (3 MHz timer: 3000000 = 1 s) */
void cdc_service(struct usb_cdc *c);                  /* bounded: moves up to CDC_MAX_PKTS_PER_POLL packets each way */
uint32_t cdc_tx_space(const struct usb_cdc *c);
uint32_t cdc_tx(struct usb_cdc *c, const uint8_t *p, uint32_t n);   /* bytes accepted (< n when the ring is full: caller keeps the rest) */
int  cdc_rx_byte(struct usb_cdc *c);                  /* -1 if empty */
uint32_t cdc_epoch(const struct usb_cdc *c);
int  cdc_link_up(const struct usb_cdc *c);            /* configured by the host */
#endif
