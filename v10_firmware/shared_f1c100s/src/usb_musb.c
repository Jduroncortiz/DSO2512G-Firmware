#include "usb_musb.h"
#include "usb_hw.h"
#include "f1c100s_pio.h"        /* f1c_rd32 / f1c_wr32 / f1c_rd8 / f1c_wr8: the project's single register-access point */
#define CCU_USBPHY_CFG 0x01C200CCu   /* S 0x800207D8: |= 2 then |= 1 */
#define CCU_BUS_GATE0  0x01C20060u   /* S: |= 1<<24 */
#define CCU_BUS_RST0   0x01C202C0u   /* S: |= 1<<24 */
#define SRAM_CTRL1     0x01C00004u   /* S 0x80003F90: [1:0] = 01 */
#define INTC_ENABLE0   0x01C20420u   /* S 0x80001894: IRQ 26 enable bit (not used: polled) */
enum { EP0_IDLE = 0, EP0_IN, EP0_OUT };
static void rmw32(uint32_t a, uint32_t clr, uint32_t set) { f1c_wr32(a, (f1c_rd32(a) & ~clr) | set); }
static void phy_write(uint32_t addr, uint32_t data, uint32_t len)      /* S 0x80020818: same access pattern (32-bit read, byte write) as the stock routine */
{
    for (uint32_t i = 0; i < len; i++) {
        uint32_t v = f1c_rd32(USB_PHYCTL); f1c_wr8(USB_PHYCTL, (uint8_t)v);
        v = f1c_rd32(USB_PHYCTL); v |= (addr + i) << 8; f1c_wr8(USB_PHYCTL, (uint8_t)v);
        v = f1c_rd32(USB_PHYCTL); v &= ~1u; f1c_wr8(USB_PHYCTL, (uint8_t)v);
        v = f1c_rd32(USB_PHYCTL); if (data & 1u) v |= 0x80u; else v &= ~0x80u; f1c_wr8(USB_PHYCTL, (uint8_t)v);
        v = f1c_rd32(USB_PHYCTL); v |= 1u; f1c_wr8(USB_PHYCTL, (uint8_t)v);
        v = f1c_rd32(USB_PHYCTL); v &= ~1u; f1c_wr8(USB_PHYCTL, (uint8_t)v);
        data >>= 1;
    }
}
static void fifo_read(unsigned ep, uint8_t *p, unsigned n)                /* S 0x800046BC: word reads then byte reads */
{
    unsigned i = 0;
    for (; i + 4 <= n; i += 4) { uint32_t w = f1c_rd32(USB_FIFO(ep)); p[i] = (uint8_t)w; p[i + 1] = (uint8_t)(w >> 8); p[i + 2] = (uint8_t)(w >> 16); p[i + 3] = (uint8_t)(w >> 24); }
    for (; i < n; i++) p[i] = f1c_rd8(USB_FIFO(ep));
}
static void fifo_write(unsigned ep, const uint8_t *p, unsigned n)         /* S 0x80004764 */
{
    unsigned i = 0;
    for (; i + 4 <= n; i += 4) f1c_wr32(USB_FIFO(ep), (uint32_t)p[i] | (uint32_t)p[i + 1] << 8 | (uint32_t)p[i + 2] << 16 | (uint32_t)p[i + 3] << 24);
    for (; i < n; i++) f1c_wr8(USB_FIFO(ep), p[i]);
}
static void idx(unsigned ep) { f1c_wr8(USB_INDEX, (uint8_t)ep); }
static unsigned fifosz_code(unsigned bytes) { unsigned c = 0, s = 8; while (s < bytes && c < 13) { s <<= 1; c++; } return c; }   /* size = 8 << c (exact: the stock rounding to 512 at FS is not reproduced) */
int usb_musb_init(struct usb_musb *u)
{
    uint32_t i;
    if (!u) return USB_ERR_RANGE;
    for (i = 0; i < sizeof *u; i++) ((uint8_t *)u)[i] = 0;
    rmw32(CCU_USBPHY_CFG, 0, 2u); rmw32(CCU_USBPHY_CFG, 0, 1u);                 /* PHY reset released, then PHY clock gate (stock order) */
    rmw32(CCU_BUS_GATE0, 0, 1u << 24); rmw32(CCU_BUS_RST0, 0, 1u << 24);        /* OTG bus clock, OTG reset released */
    phy_write(0x0C, 1, 1); phy_write(0x20, 0x14, 5); phy_write(0x2A, 3, 2);     /* PHY tuning exactly as 0x80004650 */
    rmw32(SRAM_CTRL1, 3u, 1u);
    rmw32(USB_ISCR, 0x70u, 0x10C00u);                                           /* 0x80004418 */
    rmw32(USB_ISCR, 0x70u, 0x20000u);                                           /* 0x80004434 */
    rmw32(USB_ISCR, 0x70u, 0xC000u);                                            /* 0x80004450(2): force ID (device) */
    rmw32(USB_ISCR, 0x70u, 0x3000u);                                            /* 0x800044A4(2): force VBUS valid */
    f1c_wr8(USB_VEND0, 0);                                                      /* PIO, no DMA (0x80004718) */
    f1c_wr8(USB_INTRUSBE, 0); usb_wr16(USB_INTRRXE, 0); usb_wr16(USB_INTRTXE, 0);
    usb_wr16(USB_INTRTX, 0xFFFFu); usb_wr16(USB_INTRRX, 0xFFFFu); f1c_wr8(USB_INTRUSB, 0xFFu);
    f1c_wr8(USB_POWER, (uint8_t)(f1c_rd8(USB_POWER) & ~0x40u));                 /* SOFTCONN off */
    u->fifo_next = 64u; u->inited = 1; usb_dev_reset(&u->dev);
    (void)INTC_ENABLE0;
    return USB_OK;
}
int usb_musb_connect(struct usb_musb *u)
{
    if (!u || !u->inited) return USB_ERR_STATE;
    f1c_wr8(USB_POWER, (uint8_t)((f1c_rd8(USB_POWER) & ~0x80u) | 0x20u));       /* 0x80004130(4,3): ISOUPDATE off, HSEN on */
    f1c_wr8(USB_INTRUSBE, (uint8_t)(f1c_rd8(USB_INTRUSBE) | 0x07u | 0x20u));    /* suspend, resume, reset (stock) + disconnect (observed only) */
    usb_wr16(USB_INTRTXE, (uint16_t)(usb_rd16(USB_INTRTXE) | 1u));              /* EP0 */
    f1c_wr8(USB_POWER, (uint8_t)(f1c_rd8(USB_POWER) | 0x40u));                  /* SOFTCONN last (0x8001FF74) */
    u->connected = 1; return USB_OK;
}
void usb_musb_disconnect(struct usb_musb *u)
{
    if (!u || !u->inited) return;
    f1c_wr8(USB_POWER, (uint8_t)(f1c_rd8(USB_POWER) & ~0x40u)); u->connected = 0; u->speed_known = 0; u->bulk_cfg = 0; u->ep0_state = EP0_IDLE; usb_dev_reset(&u->dev);
}
static void bus_reset(struct usb_musb *u)
{
    usb_wr16(USB_INTRTX, 0xFFFFu); usb_wr16(USB_INTRRX, 0xFFFFu); f1c_wr8(USB_INTRUSB, 0xFFu);   /* 0x8002050C..0x80020524 */
    idx(0); f1c_wr8(USB_FADDR, 0);
    usb_wr16(USB_INTRTXE, 1u); usb_wr16(USB_INTRRXE, 0);                        /* only EP0 until SET_CONFIGURATION */
    u->speed_known = 0; u->bulk_cfg = 0; u->ep0_state = EP0_IDLE; u->set_addr_pending = 0; u->bulk_maxp = 0; u->fifo_next = 64u;
    usb_dev_reset(&u->dev); u->n_reset++;
}
static void cfg_endpoints(struct usb_musb *u)
{
    unsigned maxp = usb_dev_bulk_maxp(&u->dev), szc, dpb = 0x10u;
    uint32_t a;
    if (!u->dev.configured) {                                                   /* configuration 0: quiesce the data endpoints */
        usb_wr16(USB_INTRTXE, 1u); usb_wr16(USB_INTRRXE, 0); u->bulk_cfg = 0; u->bulk_maxp = 0; u->fifo_next = 64u; return;
    }
    u->fifo_next = 64u;
    idx(1);                                                                      /* bulk IN: TX side of endpoint 1 */
    usb_wr16(USB_TXMAXP, (uint16_t)maxp);
    usb_wr16(USB_CSR0, TXCSR_MODE | TXCSR_CLRTOG | TXCSR_FLUSH); usb_wr16(USB_CSR0, TXCSR_MODE | TXCSR_CLRTOG | TXCSR_FLUSH);   /* 0x2048 twice (0x80004078) */
    szc = fifosz_code(2u * maxp); a = u->fifo_next;
    f1c_wr8(USB_TXFIFOSZ, (uint8_t)(szc | dpb)); usb_wr16(USB_TXFIFOADD, (uint16_t)(a >> 3)); u->fifo_next = a + (8u << szc);
    usb_wr16(USB_RXMAXP, (uint16_t)maxp);                                        /* bulk OUT: RX side of endpoint 1 */
    usb_wr16(USB_RXCSR, RXCSR_CLRTOG | RXCSR_FLUSH); usb_wr16(USB_RXCSR, RXCSR_CLRTOG | RXCSR_FLUSH);                          /* 0x90 twice */
    a = u->fifo_next;
    f1c_wr8(USB_RXFIFOSZ, (uint8_t)(szc | dpb)); usb_wr16(USB_RXFIFOADD, (uint16_t)(a >> 3)); u->fifo_next = a + (8u << szc);
    idx(2);                                                                      /* notification endpoint: configured so the host's IN polls NAK; no data is ever queued */
    usb_wr16(USB_TXMAXP, USB_INT_MAXP);
    usb_wr16(USB_CSR0, TXCSR_MODE | TXCSR_CLRTOG | TXCSR_FLUSH);
    a = u->fifo_next; f1c_wr8(USB_TXFIFOSZ, (uint8_t)fifosz_code(USB_INT_MAXP)); usb_wr16(USB_TXFIFOADD, (uint16_t)(a >> 3)); u->fifo_next = a + 16u;
    usb_wr16(USB_INTRTXE, (uint16_t)(usb_rd16(USB_INTRTXE) | 0x6u)); usb_wr16(USB_INTRRXE, (uint16_t)(usb_rd16(USB_INTRRXE) | 0x2u));
    idx(0);
    u->bulk_maxp = (uint16_t)maxp; u->bulk_cfg = 1;
}
static void apply_halts(struct usb_musb *u)
{
    if (!u->bulk_cfg) return;
    idx(1);
    { uint16_t c = usb_rd16(USB_CSR0); c = (uint16_t)(c & ~(uint16_t)TXCSR_SENTSTALL);
      if (u->dev.halt_in) c |= TXCSR_SENDSTALL; else { c = (uint16_t)((c & ~(uint16_t)TXCSR_SENDSTALL) | TXCSR_CLRTOG); }
      usb_wr16(USB_CSR0, c); }
    { uint16_t c = usb_rd16(USB_RXCSR); c = (uint16_t)(c & ~(uint16_t)RXCSR_SENTSTALL);
      if (u->dev.halt_out) c |= RXCSR_SENDSTALL; else { c = (uint16_t)((c & ~(uint16_t)RXCSR_SENDSTALL) | RXCSR_CLRTOG); }
      usb_wr16(USB_RXCSR, c); }
    idx(0);
}
static void ep0_send(struct usb_musb *u)                                         /* next chunk of an IN data stage (EP0 selected) */
{
    unsigned n = u->ep0_left > USB_EP0_MAXP ? USB_EP0_MAXP : u->ep0_left; int last;
    fifo_write(0, u->ep0_p, n); u->ep0_p += n; u->ep0_left = (uint16_t)(u->ep0_left - n);
    last = (u->ep0_left == 0);
    if (last && n == USB_EP0_MAXP && u->ep0_total < u->ep0_wlen) { u->need_zlp = 1; last = 0; }       /* short of wLength and a multiple of the packet size: a zero-length packet must follow */
    usb_wr16(USB_CSR0, (uint16_t)(CSR0_TXPKTRDY | (last ? CSR0_DATAEND : 0u)));
    if (u->ep0_left == 0 && !u->need_zlp) u->ep0_state = EP0_IN;     /* stays IN until the final TX-complete event */
}
static void ep0_setup(struct usb_musb *u, const uint8_t *s)
{
    struct usb_ctl r; uint16_t wl = (uint16_t)(s[6] | s[7] << 8);
    if (!u->speed_known) { u->dev.hs = (f1c_rd8(USB_POWER) & 0x10u) ? 1u : 0u; u->speed_known = 1; }      /* S 0x8000430C, read at the first EP0 event after reset like stock */
    u->n_setup++; u->need_zlp = 0;
    if (usb_dev_setup(&u->dev, s, &r) || r.action == USB_CTL_STALL) { usb_wr16(USB_CSR0, CSR0_SVC_RXPKTRDY | CSR0_SENDSTALL); u->n_stall++; u->ep0_state = EP0_IDLE; u->dev.ev = 0; return; }
    if (r.action == USB_CTL_STATUS) {
        usb_wr16(USB_CSR0, CSR0_SVC_RXPKTRDY | CSR0_DATAEND); u->ep0_state = EP0_IDLE;                 /* 0x48 */
        if (u->dev.ev & USB_EV_ADDR) { u->set_addr_pending = 1; u->dev.ev &= (uint8_t)~USB_EV_ADDR; }
        if (u->dev.ev & USB_EV_CONFIG) { cfg_endpoints(u); u->dev.ev &= (uint8_t)~USB_EV_CONFIG; }
        if (u->dev.ev & USB_EV_HALT) { apply_halts(u); u->dev.ev &= (uint8_t)~USB_EV_HALT; }
        u->dev.ev &= (uint8_t)~USB_EV_LINE; return;
    }
    if (r.action == USB_CTL_OUT) { usb_wr16(USB_CSR0, CSR0_SVC_RXPKTRDY); u->ep0_state = EP0_OUT; return; }
    usb_wr16(USB_CSR0, CSR0_SVC_RXPKTRDY);                                                             /* IN data stage */
    u->ep0_p = r.data; u->ep0_left = r.len; u->ep0_total = r.len; u->ep0_wlen = wl; u->ep0_state = EP0_IN;
    ep0_send(u);
}
static void ep0_service(struct usb_musb *u)
{
    uint16_t csr;
    idx(0); csr = usb_rd16(USB_CSR0);
    if (csr & CSR0_SENTSTALL) { usb_wr16(USB_CSR0, (uint16_t)(csr & ~CSR0_SENTSTALL)); u->ep0_state = EP0_IDLE; csr = usb_rd16(USB_CSR0); }
    if (csr & CSR0_SETUPEND) { usb_wr16(USB_CSR0, CSR0_SVC_SETUPEND); u->ep0_state = EP0_IDLE; u->n_setupend++; csr = usb_rd16(USB_CSR0); }
    if (u->set_addr_pending && u->ep0_state == EP0_IDLE && !(csr & CSR0_RXPKTRDY)) {                  /* status stage of SET_ADDRESS done (EP0 event after DATAEND) */
        f1c_wr8(USB_FADDR, u->dev.new_addr); u->dev.addr = u->dev.new_addr; u->set_addr_pending = 0;
    }
    if (u->ep0_state == EP0_IN && !(csr & CSR0_TXPKTRDY) && !(csr & CSR0_RXPKTRDY)) {
        if (u->ep0_left) ep0_send(u);
        else if (u->need_zlp) { u->need_zlp = 0; usb_wr16(USB_CSR0, CSR0_TXPKTRDY | CSR0_DATAEND); }
        else u->ep0_state = EP0_IDLE;
    }
    if (csr & CSR0_RXPKTRDY) {
        unsigned n = usb_rd16(USB_COUNT0); uint8_t b[8];
        if (u->ep0_state == EP0_OUT) {
            if (n > sizeof b) n = sizeof b;
            fifo_read(0, b, n);
            if (usb_dev_out_data(&u->dev, b, n)) { usb_wr16(USB_CSR0, CSR0_SVC_RXPKTRDY | CSR0_SENDSTALL); u->n_stall++; }
            else usb_wr16(USB_CSR0, CSR0_SVC_RXPKTRDY | CSR0_DATAEND);
            u->ep0_state = EP0_IDLE; u->dev.ev = 0;
        } else if (n == 8) { fifo_read(0, b, 8); ep0_setup(u, b); }
        else { while (n--) (void)f1c_rd8(USB_FIFO(0)); usb_wr16(USB_CSR0, CSR0_SVC_RXPKTRDY | CSR0_SENDSTALL); u->n_stall++; u->ep0_state = EP0_IDLE; }
    }
}
void usb_musb_poll(struct usb_musb *u)
{
    uint8_t iu; uint16_t it, ir;
    if (!u || !u->inited || !u->connected) return;
    iu = f1c_rd8(USB_INTRUSB); it = usb_rd16(USB_INTRTX); ir = usb_rd16(USB_INTRRX);
    if (iu & 0x04u) { bus_reset(u); return; }                                   /* reset supersedes everything else */
    if (iu & 0x01u) { f1c_wr8(USB_INTRUSB, 0x01u); u->n_suspend++; }
    if (iu & 0x02u) { f1c_wr8(USB_INTRUSB, 0x02u); u->n_resume++; }
    if (iu & 0x20u) { f1c_wr8(USB_INTRUSB, 0x20u); u->n_disc++; usb_dev_reset(&u->dev); u->bulk_cfg = 0; u->speed_known = 0; u->ep0_state = EP0_IDLE; }
    if (iu & 0xD8u) f1c_wr8(USB_INTRUSB, (uint8_t)(iu & 0xD8u));               /* SOF/connect/session/vbus flags: acknowledged only (stock 0x800204D4..0x800204F4) */
    if (it & 1u) usb_wr16(USB_INTRTX, 1u);
    if (it & 6u) usb_wr16(USB_INTRTX, (uint16_t)(it & 6u));
    if (ir & 6u) usb_wr16(USB_INTRRX, (uint16_t)(ir & 6u));
    ep0_service(u);
}
int usb_bulk_in_ready(struct usb_musb *u)
{
    int r;
    if (!u || !u->bulk_cfg || !u->dev.configured || u->dev.halt_in) return 0;
    idx(1); r = !(usb_rd16(USB_CSR0) & (TXCSR_TXPKTRDY | TXCSR_SENDSTALL)); idx(0); return r;
}
int usb_bulk_in_write(struct usb_musb *u, const uint8_t *p, unsigned n)
{
    uint16_t c;
    if (!u || n > u->bulk_maxp) return USB_ERR_RANGE;
    if (!usb_bulk_in_ready(u)) return USB_ERR_STATE;
    idx(1); fifo_write(1, p, n);
    c = usb_rd16(USB_CSR0); c = (uint16_t)((c & ~(uint16_t)0x04u) | TXCSR_TXPKTRDY); usb_wr16(USB_CSR0, c);       /* 0x800043B8: clear underrun, TXPKTRDY */
    idx(0); return USB_OK;
}
unsigned usb_bulk_out_avail(struct usb_musb *u)
{
    unsigned n = 0;
    if (!u || !u->bulk_cfg || !u->dev.configured || u->dev.halt_out) return 0;
    idx(1); if (usb_rd16(USB_RXCSR) & RXCSR_RXPKTRDY) n = usb_rd16(USB_COUNT0); idx(0); return n;
}
unsigned usb_bulk_out_read(struct usb_musb *u, uint8_t *p, unsigned max)
{
    unsigned n = 0;
    if (!u || !u->bulk_cfg) return 0;
    idx(1);
    if (usb_rd16(USB_RXCSR) & RXCSR_RXPKTRDY) {
        n = usb_rd16(USB_COUNT0);
        if (n <= max) { fifo_read(1, p, n); usb_wr16(USB_RXCSR, (uint16_t)(usb_rd16(USB_RXCSR) & ~0x0Du)); } else n = 0;      /* 0x80004328(3,*): clear RXPKTRDY and sticky bits 2,3; an oversized packet stays queued (NAK backpressure) */
    }
    idx(0); return n;
}
