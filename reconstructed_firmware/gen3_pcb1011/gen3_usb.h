#ifndef GEN3_USB_H
#define GEN3_USB_H
#include <stdint.h>
void     gen3_usb_rx_isr(const uint8_t *buf, uint32_t n);   /* replaces `bl 0x8001FC1C` (stock CDC echo) at ISR site 0x80020698; IRQ context */
int      gen3_usb_rx_byte(void);                            /* -1 if empty */
uint32_t gen3_usb_tx(const char *s, uint32_t n);            /* bytes accepted into the TX ring (< n when full) */
void     gen3_usb_service(void);                            /* main/udisk-loop context: flush at most one TX packet; never starts USB */
int      gen3_usb_select_mode(uint32_t requested);          /* replaces `bl usb_set_mode` at 0x8001FDE4 and 0x8001FE3C: MSC(4) request -> CDC(2) */
uint32_t gen3_usb_rx_dropped(void);
void     gen3_usb_bus_reset(void);                          /* replaces `bl 0x80004578` at 0x80020524 (stock bus-reset branch, ISR context) */
uint32_t gen3_usb_epoch(void);                              /* increments on every new connection / mode selection / link change */
uint32_t gen3_usb_tx_space(void);
void     gen3_usb_request_msc(void);                        /* #MODE,MSC */
int      gen3_usb_msc_selected(void);
int gen3_usb_desc_sync(uint32_t speed);   /* R7: 3=HS->512, 2=FS->64; returns -1 (no write) if any of the five sites is not as expected */
uint32_t gen3_usb_desc_writes(void); uint32_t gen3_usb_desc_refusals(void);
void gen3_usb_ep0(void);                  /* hook for `bl 0x800201D8` at 0x800205C8 */
#define GEN3_LIVE_OK 0
#define GEN3_LIVE_ALREADY 1
#define GEN3_LIVE_NOSCREEN 2
#define GEN3_LIVE_MSC 3
int  gen3_usb_request_live(void);                  /* #MODE,LIVE (R8, experimental non-modal CDC) */
int  gen3_usb_live_active(void);
uint32_t gen3_screen_exit_check(void);             /* loop back-edge helper, see gen3_usb.c */
void gen3_usb_screen_key(uint32_t k);              /* physical key seen in the stock USB screen: MSC fallback */
extern uint32_t gen3_screen_lr; extern uint8_t gen3_screen_f134, gen3_screen_valid;
#endif
