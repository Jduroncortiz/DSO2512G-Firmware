#include "usb_dev.h"
const uint8_t usb_dev_device_desc[18] = {
    18, 1, 0x00, 0x02,                 /* bcdUSB 2.00 */
    0x02, 0x00, 0x00, USB_EP0_MAXP,    /* class 2 (CDC) at device level, EP0 64 bytes (mandatory for HS) */
    (uint8_t)(USB_DEV_VID & 0xFF), (uint8_t)(USB_DEV_VID >> 8), (uint8_t)(USB_DEV_PID & 0xFF), (uint8_t)(USB_DEV_PID >> 8),
    0x00, 0x01,                        /* bcdDevice 1.00: native firmware (the stock set reports 2.00) */
    1, 2, 0,                           /* iManufacturer, iProduct, no serial number (no per-unit identifier is exported) */
    1 };
const uint8_t usb_dev_qualifier_desc[10] = { 10, 6, 0x00, 0x02, 0x02, 0x00, 0x00, USB_EP0_MAXP, 1, 0 };
static const char *const str_tab[3] = { 0, "DSO2512G native firmware (experimental, unofficial)", "DSO2512G V10 native CDC" };
unsigned usb_dev_bulk_maxp(const struct usb_dev *d) { return d->hs ? 512u : 64u; }
unsigned usb_dev_build_config(uint8_t *o, unsigned hs, uint8_t t)
{
    unsigned bm = hs ? 512u : 64u, n = 0, i;
    static const uint8_t head[] = {
        9, 2, USB_CFG_LEN, 0, 2, 1, 0, 0xC0, 50,                   /* 2 interfaces, config 1, self-powered, 100 mA (as stock) */
        9, 4, 0, 0, 1, 0x02, 0x02, 0x01, 0,                        /* interface 0: CDC communications, ACM, AT-command protocol (as stock) */
        5, 0x24, 0x00, 0x10, 0x01,                                 /* header, bcdCDC 1.10 */
        5, 0x24, 0x01, 0x00, 1,                                    /* call management: none handled, data interface 1 */
        4, 0x24, 0x02, 0x02,                                       /* ACM: line coding + serial state requests */
        5, 0x24, 0x06, 0, 1,                                       /* union: master 0, slave 1 */
        7, 5, USB_EP_INT_IN, 3, USB_INT_MAXP, 0, 0x0A,             /* notification endpoint, interval 10 (FS ms) */
        9, 4, 1, 0, 2, 0x0A, 0, 0, 0 };                            /* interface 1: CDC data, 2 endpoints */
    for (i = 0; i < sizeof head; i++) o[n++] = head[i];
    o[1] = t;
    o[n++] = 7; o[n++] = 5; o[n++] = USB_EP_BULK_IN; o[n++] = 2; o[n++] = (uint8_t)(bm & 0xFF); o[n++] = (uint8_t)(bm >> 8); o[n++] = 0;
    o[n++] = 7; o[n++] = 5; o[n++] = USB_EP_BULK_OUT; o[n++] = 2; o[n++] = (uint8_t)(bm & 0xFF); o[n++] = (uint8_t)(bm >> 8); o[n++] = 0;
    return n;
}
static void deflc(struct usb_dev *d) { static const uint8_t lc[7] = { 0x00, 0xC2, 0x01, 0x00, 0, 0, 8 }; for (unsigned i = 0; i < 7; i++) d->lc[i] = lc[i]; d->ctrl_lines = 0; }   /* 115200 8N1 */
void usb_dev_reset(struct usb_dev *d)
{
    d->configured = 0; d->addr = 0; d->new_addr = 0; d->halt_in = d->halt_out = d->halt_int = 0; d->ev = 0; d->out_req = 0; d->out_len = 0; deflc(d);
    d->resets++; d->epoch++;
}
static int str_desc(struct usb_dev *d, unsigned idx, struct usb_ctl *r)
{
    unsigned n = 2, i;
    if (idx == 0) { d->buf[0] = 4; d->buf[1] = 3; d->buf[2] = 0x09; d->buf[3] = 0x04; r->data = d->buf; r->len = 4; return 0; }   /* LANGID 0x0409 */
    if (idx > 2) return -1;
    for (i = 0; str_tab[idx][i] && n + 2 <= sizeof d->buf; i++) { d->buf[n++] = (uint8_t)str_tab[idx][i]; d->buf[n++] = 0; }
    d->buf[0] = (uint8_t)n; d->buf[1] = 3; r->data = d->buf; r->len = (uint16_t)n; return 0;
}
static int ep_halt_ptr(struct usb_dev *d, unsigned ep, uint8_t **p)
{
    if (!d->configured) return -1;
    if (ep == USB_EP_BULK_IN) *p = &d->halt_in; else if (ep == USB_EP_BULK_OUT) *p = &d->halt_out; else if (ep == USB_EP_INT_IN) *p = &d->halt_int; else return -1;
    return 0;
}
int usb_dev_setup(struct usb_dev *d, const uint8_t s[8], struct usb_ctl *r)
{
    uint8_t bm = s[0], br = s[1]; uint16_t wv = (uint16_t)(s[2] | s[3] << 8), wi = (uint16_t)(s[4] | s[5] << 8), wl = (uint16_t)(s[6] | s[7] << 8);
    r->action = USB_CTL_STALL; r->data = 0; r->len = 0; d->out_req = 0;
    if ((bm & 0x60u) == 0x00u) {                                                           /* standard */
        unsigned rcp = bm & 0x1Fu, in = bm & 0x80u; uint8_t *h;
        switch (br) {
        case 0: /* GET_STATUS */
            if (!in || wl != 2 || wv) break;
            d->buf[0] = d->buf[1] = 0;
            if (rcp == 0) d->buf[0] = 1;                                                    /* self-powered, no remote wakeup */
            else if (rcp == 1) { if (!d->configured || wi > 1) break; }
            else if (rcp == 2) { if (ep_halt_ptr(d, wi & 0xFFu, &h)) break; d->buf[0] = *h ? 1 : 0; }
            else break;
            r->action = USB_CTL_IN; r->data = d->buf; r->len = 2; break;
        case 1: case 3: /* CLEAR_FEATURE / SET_FEATURE */
            if (in || wl || rcp != 2 || wv != 0) break;                                    /* only ENDPOINT_HALT; remote wakeup / test mode are not supported */
            if (ep_halt_ptr(d, wi & 0xFFu, &h)) break;
            *h = (br == 3); d->ev |= USB_EV_HALT; r->action = USB_CTL_STATUS; break;
        case 5: /* SET_ADDRESS */
            if (in || rcp != 0 || wv > 127 || wl || wi || d->configured) break;
            d->new_addr = (uint8_t)wv; d->ev |= USB_EV_ADDR; r->action = USB_CTL_STATUS; break;
        case 6: /* GET_DESCRIPTOR */
            if (!in || rcp != 0) break;
            switch (wv >> 8) {
            case 1: r->data = usb_dev_device_desc; r->len = 18; break;
            case 2: r->len = (uint16_t)usb_dev_build_config(d->buf, d->hs, 2); r->data = d->buf; break;
            case 7: r->len = (uint16_t)usb_dev_build_config(d->buf, !d->hs, 7); r->data = d->buf; break;
            case 6: r->data = usb_dev_qualifier_desc; r->len = 10; break;
            case 3: if (str_desc(d, wv & 0xFFu, r)) return 0; break;
            default: return 0;
            }
            if (!r->data || (wv >> 8 == 2 && (wv & 0xFF))) { r->data = 0; r->len = 0; return 0; }
            if (r->len > wl) r->len = wl;
            r->action = USB_CTL_IN; break;
        case 8: /* GET_CONFIGURATION */
            if (!in || rcp != 0 || wl != 1) break;
            d->buf[0] = d->configured; r->data = d->buf; r->len = 1; r->action = USB_CTL_IN; break;
        case 9: /* SET_CONFIGURATION */
            if (in || rcp != 0 || wl || wi || (wv & 0xFF00u) || (wv & 0xFFu) > 1) break;
            d->configured = (uint8_t)(wv & 1u); d->halt_in = d->halt_out = d->halt_int = 0; d->ev |= USB_EV_CONFIG | USB_EV_HALT; d->epoch++; r->action = USB_CTL_STATUS; break;
        case 10: /* GET_INTERFACE */
            if (!in || rcp != 1 || wl != 1 || wv || wi > 1 || !d->configured) break;
            d->buf[0] = 0; r->data = d->buf; r->len = 1; r->action = USB_CTL_IN; break;
        case 11: /* SET_INTERFACE */
            if (in || rcp != 1 || wl || wv || wi > 1 || !d->configured) break;
            r->action = USB_CTL_STATUS; break;
        default: break;                                                                      /* SET_DESCRIPTOR, SYNCH_FRAME: not supported */
        }
        return 0;
    }
    if ((bm & 0x60u) == 0x20u && (bm & 0x1Fu) == 1 && wi == 0 && d->configured) {            /* CDC class, interface 0 */
        switch (br) {
        case 0x20: if (bm == 0x21 && wl == 7 && !wv) { d->out_req = br; d->out_len = 7; r->action = USB_CTL_OUT; } break;      /* SET_LINE_CODING */
        case 0x21: if (bm == 0xA1 && wl == 7 && !wv) { r->data = d->lc; r->len = 7; r->action = USB_CTL_IN; } break;           /* GET_LINE_CODING */
        case 0x22: if (bm == 0x21 && !wl && wv <= 3) { d->ctrl_lines = wv; d->ev |= USB_EV_LINE; r->action = USB_CTL_STATUS; } break;   /* SET_CONTROL_LINE_STATE */
        default: break;                                                                      /* SEND_BREAK not advertised: stall */
        }
    }
    return 0;
}
int usb_dev_out_data(struct usb_dev *d, const uint8_t *p, uint32_t n)
{
    unsigned i;
    if (d->out_req != 0x20 || n != 7) { d->out_req = 0; return -1; }
    if ((p[6] < 5 || p[6] > 8) && p[6] != 16) { d->out_req = 0; return -1; }                                 /* bDataBits 5,6,7,8,16 */
    if (p[4] > 2 || p[5] > 4) { d->out_req = 0; return -1; }                                  /* bCharFormat 0..2, bParityType 0..4 */
    for (i = 0; i < 7; i++) d->lc[i] = p[i];
    d->out_req = 0; d->ev |= USB_EV_LINE; return 0;
}
