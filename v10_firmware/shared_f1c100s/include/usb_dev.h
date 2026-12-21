/* V10-R16: portable USB device layer: descriptors, standard requests, CDC-ACM class requests. No hardware access; the controller driver (usb_musb.c) feeds it
 * decoded SETUP packets and applies the events it raises. Evidence: stock mode-2 (CDC-ACM) descriptor set decompressed from the stock RW image (S, 0x8009E400 area),
 * stock request flow (SET_ADDRESS 0x8001D00C, SET_CONFIGURATION 0x8001CFA4); everything else follows USB 2.0 chapter 9 and the CDC PSTN 1.2 ACM subclass. */
#ifndef USB_DEV_H
#define USB_DEV_H
#include <stdint.h>
/* VID/PID: the stock firmware's CDC personality reports 0x0483:0x5740 (S, observed in the stock descriptor; 0x0483 is STMicroelectronics' vendor ID, and 0x5740 is the
 * ST virtual-COM PID). This project does NOT own either value. They are kept as DEFAULT only so that existing host tools/drivers that match them keep working; they are
 * compile-time overridable and MUST be replaced before any distribution. See docs/V10_R16_REPORT.md section 5. */
#ifndef USB_DEV_VID
#define USB_DEV_VID 0x0483u
#endif
#ifndef USB_DEV_PID
#define USB_DEV_PID 0x5740u
#endif
#define USB_EP0_MAXP 64u
#define USB_EP_BULK_IN 0x81u
#define USB_EP_BULK_OUT 0x01u
#define USB_EP_INT_IN 0x82u
#define USB_INT_MAXP 16u
#define USB_CFG_LEN 67u
enum { USB_EV_CONFIG = 1, USB_EV_HALT = 2, USB_EV_ADDR = 4, USB_EV_LINE = 8 };      /* raised by usb_dev_setup, consumed (cleared) by the driver */
enum { USB_CTL_STALL = 0, USB_CTL_STATUS = 1, USB_CTL_IN = 2, USB_CTL_OUT = 3 };
struct usb_ctl { uint8_t action; const uint8_t *data; uint16_t len; };              /* USB_CTL_IN: data/len already clipped to wLength */
struct usb_dev {
    uint8_t configured, addr, new_addr, hs;     /* hs: current speed is high speed (set by the driver once the speed is known) */
    uint8_t halt_in, halt_out, halt_int;
    uint8_t lc[7]; uint16_t ctrl_lines;         /* line coding (dwDTERate LE, stop, parity, bits); bit0 DTR bit1 RTS */
    uint8_t ev; uint8_t out_req; uint16_t out_len;
    uint32_t resets, epoch;                     /* epoch increments on bus reset / configuration change / disconnect: owners drop per-connection state */
    uint8_t buf[96];                            /* config/string scratch (single control transfer at a time) */
};
void usb_dev_reset(struct usb_dev *d);                                       /* bus reset: address 0, unconfigured, halts cleared, default line coding */
int  usb_dev_setup(struct usb_dev *d, const uint8_t s[8], struct usb_ctl *r);  /* 0 handled (see r->action), -1 invalid packet */
int  usb_dev_out_data(struct usb_dev *d, const uint8_t *p, uint32_t n);      /* data stage of an OUT request completed; 0 ok, -1 stall */
unsigned usb_dev_bulk_maxp(const struct usb_dev *d);                         /* 512 high speed, 64 full speed */
unsigned usb_dev_build_config(uint8_t *o, unsigned hs, uint8_t desc_type);   /* writes the 67-byte configuration (desc_type 2) / other-speed (7) descriptor for speed hs; returns length */
extern const uint8_t usb_dev_device_desc[18];
extern const uint8_t usb_dev_qualifier_desc[10];
#endif
