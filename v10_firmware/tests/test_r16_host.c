/* V10-R16 isolated host tests: descriptor consistency, request handling, register-write order/whitelist of the controller driver against a minimal register
 * MODEL (not an oscilloscope: it contains no acquisition source and no waveform generator), CDC ring/backpressure/boundary behaviour, protocol parser and frame formats
 * using FIXED BYTE PATTERNS (format vectors). Nothing here proves behaviour on the real controller or host stack: that stays pending physical validation. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "usb_hw.h"
#include "usb_dev.h"
#include "usb_musb.h"
#include "usb_cdc.h"
#include "dso_snap.h"
#include "dso_proto.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
/* ---------- register model ---------- */
struct wlog { uint32_t a; uint32_t v; uint8_t w; };
static struct wlog wl[4096]; static unsigned nwl;
static uint8_t gen[0x1000], idxr[16][0x10]; static uint8_t other[0x100];
static uint8_t fifo_rx[256]; static unsigned fifo_rx_n, fifo_rx_p; static uint8_t fifo_tx[2048]; static unsigned fifo_tx_n;
static uint8_t bfifo_tx[2048]; static unsigned bfifo_tx_n; static uint8_t bfifo_rx[600]; static unsigned bfifo_rx_n, bfifo_rx_p;
static unsigned reg_hits_outside; static int hs_mode;
static void logw(uint32_t a, uint32_t v, unsigned w) { if (nwl < 4096) { wl[nwl].a = a; wl[nwl].v = v; wl[nwl].w = (uint8_t)w; nwl++; } }
static uint8_t *slot(uint32_t a)
{
    uint32_t o = a - USB_BASE;
    if (a >= USB_BASE && o < 0x1000) { if (o >= 0x80 && o < 0x90) return &idxr[gen[0x42] & 15][o - 0x80]; return &gen[o]; }
    reg_hits_outside++; return &other[a & 0xFF];
}
static int in_usb(uint32_t a) { return a >= USB_BASE && a < USB_BASE + 0x1000; }
static unsigned cur_idx(void) { return gen[0x42] & 15u; }
static uint32_t rdn(uint32_t a, unsigned n)
{
    if (in_usb(a) && a - USB_BASE < 0x20 && (a & 3) == 0) {                         /* FIFO read port */
        uint32_t v = 0; unsigned ep = (a - USB_BASE) / 4, i;
        for (i = 0; i < n; i++) { uint8_t b = 0; if (ep == 0 && fifo_rx_p < fifo_rx_n) b = fifo_rx[fifo_rx_p++]; else if (ep == 1 && bfifo_rx_p < bfifo_rx_n) b = bfifo_rx[bfifo_rx_p++]; v |= (uint32_t)b << (8 * i); }
        return v;
    }
    { uint8_t *p = slot(a); uint32_t v = 0; for (unsigned i = 0; i < n; i++) v |= (uint32_t)p[i] << (8 * i); return v; }
}
static void wrn(uint32_t a, uint32_t v, unsigned n)
{
    unsigned i; logw(a, v, n);
    if (in_usb(a) && a - USB_BASE < 0x20 && (a & 3) == 0) {
        unsigned ep = (a - USB_BASE) / 4;
        for (i = 0; i < n; i++) { if (ep == 0 && fifo_tx_n < sizeof fifo_tx) fifo_tx[fifo_tx_n++] = (uint8_t)(v >> (8 * i)); else if (ep == 1 && bfifo_tx_n < sizeof bfifo_tx) bfifo_tx[bfifo_tx_n++] = (uint8_t)(v >> (8 * i)); }
        return;
    }
    if (in_usb(a)) {
        uint32_t o = a - USB_BASE;
        if (o == 0x4C || o == 0x44 || o == 0x46) { uint8_t *p = slot(a); for (i = 0; i < n; i++) p[i] = (uint8_t)(p[i] & ~(uint8_t)(v >> (8 * i))); return; }   /* write-1-to-clear flags */
        if (o == 0x82 && cur_idx() == 0) {                                          /* EP0 CSR: command bits */
            uint8_t *p = slot(a); uint16_t c = (uint16_t)(p[0] | p[1] << 8);
            if (v & CSR0_SVC_RXPKTRDY) c = (uint16_t)(c & ~CSR0_RXPKTRDY);
            if (v & CSR0_SVC_SETUPEND) c = (uint16_t)(c & ~CSR0_SETUPEND);
            if (v & CSR0_TXPKTRDY) c |= CSR0_TXPKTRDY;
            if (!(v & CSR0_SENDSTALL) && 0) c = c;
            p[0] = (uint8_t)c; p[1] = (uint8_t)(c >> 8); return;
        }
        if (o == 0x82 && cur_idx() == 1) { uint8_t *p = slot(a); uint16_t c = (uint16_t)(v & ~0x0001u); if (v & 1u) c |= 1u; p[0] = (uint8_t)c; p[1] = (uint8_t)(c >> 8); return; }
        if (o == 0x86 && cur_idx() == 1) { uint8_t *p = slot(a); uint16_t c = (uint16_t)(p[0] | p[1] << 8); c = (uint16_t)((c & 1u) & (v & 1u)); p[0] = (uint8_t)c; p[1] = (uint8_t)(c >> 8); if (!(v & 1u)) bfifo_rx_p = bfifo_rx_n; return; }
    }
    { uint8_t *p = slot(a); for (i = 0; i < n; i++) p[i] = (uint8_t)(v >> (8 * i)); }
}
uint32_t f1c_rd32(uint32_t a) { if (a == USB_PHYCTL) return 0; return rdn(a, 4); }
void f1c_wr32(uint32_t a, uint32_t v) { wrn(a, v, 4); }
uint8_t f1c_rd8(uint32_t a) { if (a == USB_POWER && hs_mode) return (uint8_t)(rdn(a, 1) | 0x10u); return (uint8_t)rdn(a, 1); }
void f1c_wr8(uint32_t a, uint8_t v) { wrn(a, v, 1); }
uint16_t usb_rd16(uint32_t a) { return (uint16_t)rdn(a, 2); }
void usb_wr16(uint32_t a, uint16_t v) { wrn(a, v, 2); }
static void model_reset(void) { memset(gen, 0, sizeof gen); memset(idxr, 0, sizeof idxr); fifo_rx_n = fifo_rx_p = fifo_tx_n = bfifo_tx_n = bfifo_rx_n = bfifo_rx_p = 0; nwl = 0; reg_hits_outside = 0; }
/* ---------- helpers ---------- */
static struct usb_musb mu; static uint8_t ctl_out[512]; static unsigned ctl_n;
static void set_csr0(uint16_t c) { uint8_t *p = &idxr[0][2]; p[0] = (uint8_t)c; p[1] = (uint8_t)(c >> 8); }
static uint16_t get_csr0(void) { return (uint16_t)(idxr[0][2] | idxr[0][3] << 8); }
static void host_reset(void) { gen[0x4C] |= 0x04; usb_musb_poll(&mu); }
static void host_setup(const uint8_t *s) { fifo_tx_n = 0; memcpy(fifo_rx, s, 8); fifo_rx_n = 8; fifo_rx_p = 0; idxr[0][8] = 8; idxr[0][9] = 0; set_csr0((uint16_t)(get_csr0() | CSR0_RXPKTRDY)); gen[0x44] |= 1; usb_musb_poll(&mu); }
static unsigned collect_in(void)   /* host reads IN packets until the driver is done; returns total bytes, records packet sizes */
{
    unsigned total = 0, guard = 0, last = 0xFFFF; ctl_n = 0;
    for (;;) {
        unsigned before;
        if (++guard > 64) { CK(0); break; }
        if (!(get_csr0() & CSR0_TXPKTRDY)) break;
        before = fifo_tx_n; (void)before;
        last = fifo_tx_n - total; total = fifo_tx_n; set_csr0((uint16_t)(get_csr0() & ~CSR0_TXPKTRDY)); gen[0x44] |= 1; usb_musb_poll(&mu);
    }
    (void)last; memcpy(ctl_out, fifo_tx, total < sizeof ctl_out ? total : sizeof ctl_out); ctl_n = total; return total;
}
static void req(uint8_t t, uint8_t r, uint16_t v, uint16_t i, uint16_t l, uint8_t *s) { s[0] = t; s[1] = r; s[2] = (uint8_t)v; s[3] = (uint8_t)(v >> 8); s[4] = (uint8_t)i; s[5] = (uint8_t)(i >> 8); s[6] = (uint8_t)l; s[7] = (uint8_t)(l >> 8); }
/* ---------- tests ---------- */
static void t_descriptors(void)
{
    uint8_t c[80]; unsigned hs, n, p, ne, ni; const uint8_t *d = usb_dev_device_desc;
    CK(d[0] == 18 && d[1] == 1 && d[4] == 2 && d[7] == USB_EP0_MAXP && d[17] == 1); CK((d[8] | d[9] << 8) == (int)USB_DEV_VID && (d[10] | d[11] << 8) == (int)USB_DEV_PID); CK(d[16] == 0);   /* no serial string advertised */
    CK(usb_dev_qualifier_desc[0] == 10 && usb_dev_qualifier_desc[1] == 6 && usb_dev_qualifier_desc[7] == USB_EP0_MAXP);
    for (hs = 0; hs < 2; hs++) {
        n = usb_dev_build_config(c, hs, 2); CK(n == USB_CFG_LEN && (c[2] | c[3] << 8) == (int)n && c[1] == 2);
        for (p = 0, ne = 0, ni = 0; p < n;) {
            CK(c[p] >= 2 && p + c[p] <= n);
            if (c[p + 1] == 4) ni++;
            if (c[p + 1] == 5) { unsigned mp = c[p + 4] | c[p + 5] << 8; ne++; if (c[p + 2] == 0x81 || c[p + 2] == 0x01) { CK(c[p + 3] == 2); CK(mp == (hs ? 512u : 64u)); } else { CK(c[p + 2] == 0x82 && c[p + 3] == 3 && mp == USB_INT_MAXP); } }
            p += c[p];
        }
        CK(p == n && ni == c[4] && ni == 2 && ne == 3);
        n = usb_dev_build_config(c, hs, 7); CK(n == USB_CFG_LEN && c[1] == 7);
    }
}
static unsigned get_desc(uint8_t type, uint8_t idx, uint16_t wl) { uint8_t s[8]; req(0x80, 6, (uint16_t)(type << 8 | idx), 0, wl, s); host_setup(s); return collect_in(); }
static void t_enumeration(void)
{
    uint8_t s[8]; unsigned n;
    model_reset(); memset(&mu, 0, sizeof mu);
    CK(usb_musb_init(&mu) == 0); CK(usb_musb_connect(&mu) == 0); host_reset(); CK(mu.n_reset == 1);
    hs_mode = 1;
    n = get_desc(1, 0, 8); CK(n == 8 && ctl_out[0] == 18 && ctl_out[1] == 1); CK(mu.dev.hs == 1);
    host_reset(); hs_mode = 1; n = get_desc(1, 0, 64); CK(n == 18);
    n = get_desc(2, 0, 255); CK(n == 67); CK(ctl_out[2] == 67);
    n = get_desc(2, 0, 9); CK(n == 9);
    n = get_desc(3, 0, 255); CK(n == 4 && ctl_out[1] == 3);
    n = get_desc(3, 1, 255); CK(n > 4 && ctl_out[1] == 3 && ctl_out[0] == n);
    n = get_desc(3, 9, 255); CK(n == 0 && (idxr[0][2] & CSR0_SENDSTALL) == 0); CK(mu.n_stall >= 1);   /* unknown string stalls (stall command was written, model has no persistent bit) */
    n = get_desc(6, 0, 255); CK(n == 10); n = get_desc(7, 0, 255); CK(n == 67 && ctl_out[1] == 7);
    n = get_desc(0x22, 0, 255); CK(n == 0);                                       /* HID report etc.: unsupported */
    req(0x00, 5, 0x15, 0, 0, s); host_setup(s); CK(gen[0x98] == 0); set_csr0(0); usb_musb_poll(&mu); CK(gen[0x98] == 0x15 && mu.dev.addr == 0x15);   /* address applied after the status stage */
    req(0x00, 9, 1, 0, 0, s); host_setup(s); CK(mu.dev.configured && mu.bulk_cfg && mu.bulk_maxp == 512);
    CK(idxr[1][0] == 0x00 && (idxr[1][1] | 0) == 0x02);                           /* TXMAXP(EP1) = 512 */
    req(0x00, 9, 5, 0, 0, s); host_setup(s); CK(mu.dev.configured == 1);          /* invalid configuration value: stalled, state unchanged */
    req(0x80, 8, 0, 0, 1, s); host_setup(s); CK(collect_in() == 1 && ctl_out[0] == 1);
    req(0x82, 0, 0, 0x81, 2, s); host_setup(s); CK(collect_in() == 2 && ctl_out[0] == 0);
    req(0x02, 3, 0, 0x81, 0, s); host_setup(s); CK(mu.dev.halt_in == 1);          /* SET_FEATURE(ENDPOINT_HALT) */
    req(0x82, 0, 0, 0x81, 2, s); host_setup(s); CK(collect_in() == 2 && ctl_out[0] == 1);
    req(0x02, 1, 0, 0x81, 0, s); host_setup(s); CK(mu.dev.halt_in == 0);
    req(0x02, 1, 0, 0x85, 0, s); { uint32_t st = mu.n_stall; host_setup(s); CK(mu.n_stall == st + 1); }   /* nonexistent endpoint */
    req(0x21, 0x22, 3, 0, 0, s); host_setup(s); CK((mu.dev.ctrl_lines & 3) == 3);
    req(0x21, 0x22, 7, 0, 0, s); { uint32_t st = mu.n_stall; host_setup(s); CK(mu.n_stall == st + 1); }
    req(0xA1, 0x21, 0, 0, 7, s); host_setup(s); CK(collect_in() == 7 && ctl_out[0] == 0x00 && ctl_out[1] == 0xC2);          /* default 115200 */
    req(0x21, 0x20, 0, 0, 7, s); host_setup(s);                                   /* SET_LINE_CODING: OUT data stage of 7 bytes */
    { static const uint8_t lc[7] = { 0x80, 0x25, 0, 0, 0, 0, 8 }; memcpy(fifo_rx, lc, 7); fifo_rx_n = 7; fifo_rx_p = 0; idxr[0][8] = 7; set_csr0((uint16_t)(get_csr0() | CSR0_RXPKTRDY)); usb_musb_poll(&mu); CK(mu.dev.lc[0] == 0x80 && mu.dev.lc[1] == 0x25); }
    req(0x21, 0x23, 0, 0, 0, s); { uint32_t st = mu.n_stall; host_setup(s); CK(mu.n_stall == st + 1); }                      /* SEND_BREAK not advertised */
    { uint32_t e = mu.dev.epoch; host_reset(); CK(mu.dev.epoch != e && !mu.dev.configured && !mu.bulk_cfg && gen[0x98] == 0); }
    /* full speed negotiation: packet size 64, FIFO sizes follow */
    hs_mode = 0; host_reset(); n = get_desc(1, 0, 64); CK(n == 18 && mu.dev.hs == 0); req(0x00, 9, 1, 0, 0, s); host_setup(s); CK(mu.bulk_maxp == 64);
    n = get_desc(2, 0, 255); CK(n == 67);
}
static void t_init_log(void)
{
    unsigned i; int soft_idx = -1, last_usb = -1;
    model_reset(); memset(&mu, 0, sizeof mu); CK(usb_musb_init(&mu) == 0); CK(usb_musb_connect(&mu) == 0);
    for (i = 0; i < nwl; i++) {
        uint32_t a = wl[i].a; int ok = in_usb(a) || a == 0x01C200CC || a == 0x01C20060 || a == 0x01C202C0 || a == 0x01C00004;
        CK(ok);                                                                    /* only USB controller, USB clock/reset gates and the USB SRAM map are touched: no SPI0 (flash), no GPIO, no FPGA SPI1 */
        CK(!(a >= 0x01C05000u && a < 0x01C06000u)); CK(!(a >= 0x01C06000u && a < 0x01C07000u));
        if (a == USB_POWER && (wl[i].v & 0x40)) soft_idx = (int)i;
        if (in_usb(a) && a != USB_PHYCTL) last_usb = (int)i;
    }
    CK(soft_idx >= 0 && soft_idx == last_usb);                                     /* SOFTCONN is the last controller write */
    CK(reg_hits_outside > 0);                                                      /* (clock gates are read-modify-write: they land in the 'other' bank) */
    CK(mu.inited && mu.connected);
    CK(usb_musb_init(0) != 0);
    { struct usb_musb x; memset(&x, 0, sizeof x); CK(usb_musb_connect(&x) == USB_ERR_STATE); }
}
/* ---------- CDC ---------- */
static uint32_t fake_t = 3000000; static uint32_t now_fn(void) { return fake_t; }
static struct usb_cdc cdc;
static void cdc_up(void) { uint8_t s[8]; model_reset(); memset(&mu, 0, sizeof mu); usb_musb_init(&mu); usb_musb_connect(&mu); hs_mode = 1; host_reset(); get_desc(1, 0, 64); req(0x00, 5, 3, 0, 0, s); host_setup(s); req(0x00, 9, 1, 0, 0, s); host_setup(s); cdc_init(&cdc, &mu, now_fn, 3000000); cdc_service(&cdc); }
static void host_bulk_out(const uint8_t *p, unsigned n) { memcpy(bfifo_rx, p, n); bfifo_rx_n = n; bfifo_rx_p = 0; idxr[1][8] = (uint8_t)n; idxr[1][9] = (uint8_t)(n >> 8); idxr[1][6] |= 1; }
static void t_cdc(void)
{
    uint8_t buf[600]; unsigned i, n, pk = 0; uint32_t acc;
    cdc_up(); CK(cdc_link_up(&cdc));
    CK(cdc_tx(&cdc, (const uint8_t *)"x", 1) == 1);
    /* RX: packet appears, is consumed into the ring */
    for (i = 0; i < 40; i++) buf[i] = (uint8_t)i; host_bulk_out(buf, 40); cdc_service(&cdc);
    for (i = 0; i < 40; i++) CK(cdc_rx_byte(&cdc) == (int)i); CK(cdc_rx_byte(&cdc) == -1);
    /* RX backpressure: ring (1024) cannot take a 512-byte packet -> left in controller (NAK), nothing lost */
    for (i = 0; i < 512; i++) buf[i] = (uint8_t)(i * 7); for (i = 0; i < 2; i++) { host_bulk_out(buf, 512); cdc_service(&cdc); } CK(cdc.rx_bytes == 40 + 1024);
    host_bulk_out(buf, 512); cdc_service(&cdc); CK(cdc.rx_full_events >= 1 && cdc.rx_bytes == 40 + 1024); CK(idxr[1][6] & 1);        /* third packet not taken */
    for (i = 0; i < 1024; i++) (void)cdc_rx_byte(&cdc); cdc_service(&cdc); CK(cdc.rx_bytes == 40 + 1536 && !(idxr[1][6] & 1));  /* taken once room exists */
    /* TX: 1300 bytes fragment as 512 + 512 + 276; each packet needs the host to collect the previous one */
    cdc_service(&cdc); bfifo_tx_n = 0; idxr[1][2] &= (uint8_t)~1u;
    for (i = 0; i < 600; i++) buf[i] = (uint8_t)i;
    n = cdc_tx(&cdc, buf, 600); CK(n == 600); cdc_tx(&cdc, buf, 600); cdc_tx(&cdc, buf, 100);
    acc = 0; cdc_service(&cdc); CK(bfifo_tx_n == 512 && (idxr[1][2] & 1));
    cdc_service(&cdc); CK(bfifo_tx_n == 512);                                      /* host has not collected: nothing more is written, no blocking */
    while (cdc.txh != cdc.txt && pk < 8) { idxr[1][2] &= (uint8_t)~1u; cdc_service(&cdc); pk++; }
    CK(bfifo_tx_n == 1300 && cdc.tx_bytes == 1301); (void)acc;
    for (i = 0; i < 600; i++) CK(bfifo_tx[i] == (uint8_t)i);
    /* TX ring bound: cannot be overfilled */
    { uint8_t big[600]; unsigned tot = 0; memset(big, 1, sizeof big); idxr[1][2] |= 1; for (i = 0; i < 10; i++) tot += cdc_tx(&cdc, big, 600); CK(tot <= CDC_TX_LEN); CK(cdc_tx_space(&cdc) < 600); }
    /* host not reading: watchdog discards the queued data (never blocks) */
    CK(cdc.tx_aborts == 0); fake_t = 3000000; cdc_service(&cdc); fake_t -= 3000001; cdc_service(&cdc); CK(cdc.tx_aborts == 1 && cdc.txh == cdc.txt);
    /* bus reset: rings dropped, epoch advances, link down until reconfigured */
    cdc_tx(&cdc, (const uint8_t *)"abc", 3); { uint32_t e = cdc_epoch(&cdc); host_reset(); cdc_service(&cdc); CK(cdc_epoch(&cdc) != e && !cdc_link_up(&cdc) && cdc.txh == cdc.txt && cdc_tx(&cdc, (const uint8_t *)"z", 1) == 0); }
}
/* ---------- snapshot + protocol ---------- */
static struct dso_snapctl sc; static struct dso_proto pr;
static struct dso_info g_info; static int ctl_calls, ctl_ret; static unsigned ctl_item; static int ctl_dir;
static void ops_info(void *c, struct dso_info *o) { (void)c; *o = g_info; }
static int ops_ctl(void *c, unsigned it, int d) { (void)c; ctl_calls++; ctl_item = it; ctl_dir = d; return ctl_ret; }
static int rec_calls, rec_ret; static int ops_rec(void *c, int n, struct dso_rec_info *o) { (void)c; rec_calls++; for (unsigned i = 0; i < sizeof *o; i++) ((uint8_t *)o)[i] = 0; if (rec_ret) return rec_ret; o->count = 2; o->cap = 250; if (n >= 0) { o->open = 1; o->open_n = (uint32_t)n; o->slot = 7; o->tb_idx = 16; o->chmode = 1; o->win_last = 299; } return 0; }
static const struct dso_ops ops = { 0, ops_info, ops_ctl, ops_rec };
static char rxq[4096]; static unsigned rxn, rxp; static char txo[16384]; static unsigned txn; static unsigned tx_limit = 0xFFFFFFFFu; static int link_up = 1; static uint32_t ep_n = 1;
static uint32_t x_write(void *c, const uint8_t *p, uint32_t n) { (void)c; if (n > tx_limit) n = tx_limit; if (txn + n > sizeof txo) n = (uint32_t)(sizeof txo - txn); memcpy(txo + txn, p, n); txn += n; return n; }
static int x_rx(void *c) { (void)c; return rxp < rxn ? (unsigned char)rxq[rxp++] : -1; }
static int x_up(void *c) { (void)c; return link_up; }
static uint32_t x_ep(void *c) { (void)c; return ep_n; }
static void send(const char *s) { rxn = rxp = 0; strcpy(rxq, s); rxn = (unsigned)strlen(s); txn = 0; dso_proto_service(&pr); dso_proto_service(&pr); txo[txn] = 0; }
static void fill_snap(uint32_t id_hint, uint8_t mask, uint32_t count)
{
    struct dso_snap *s = dso_snap_begin(&sc); unsigned i; (void)id_hint; CK(s);
    memset(s, 0, sizeof *s); s->acq_seq = 41; s->frames = 7; s->count = count; s->mask = mask; s->run = 1; s->mode = 1; s->tb_idx = 12; s->tb_ns = 1000; s->a_vdiv_uv = 500000; s->b_vdiv_uv = 1000000; s->g14 = 25000; s->timing = 1; s->rec_param = 1; s->rate_hz = 12500000u; s->disp_ok = 1;
    for (i = 0; i < count; i++) { s->a[i] = (uint8_t)(i * 3); s->b[i] = (uint8_t)(255 - i); }                        /* fixed byte pattern, not a signal */
    for (i = 0; i < SNAP_COLS; i++) { s->row_lo[0][i] = (uint8_t)i; s->row_hi[0][i] = (uint8_t)(i + 1); s->row_lo[1][i] = (uint8_t)(i + 2); s->row_hi[1][i] = (uint8_t)(i + 3); }
    s->m[0].valid = 1; s->m[0].tim = 1; s->m[0].v.pp = 123456; s->m[0].fq.freq = 1000000; dso_snap_commit(&sc);
}
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static unsigned hexdec(const char *s, unsigned n, uint8_t *o) { unsigned i; for (i = 0; i + 1 < n + 1 && i < n / 2; i++) { int h = hexv(s[2 * i]), l = hexv(s[2 * i + 1]); if (h < 0 || l < 0) return 0; o[i] = (uint8_t)(h << 4 | l); } return n / 2; }
static const struct dso_tx xp = { 0, x_write, x_rx, x_up, x_ep };
static void t_proto(void)
{
    const char *d; uint8_t b[7000]; unsigned i, n;
    dso_snap_init(&sc); dso_proto_init(&pr, &ops, &xp, &sc); memset(&g_info, 0, sizeof g_info); g_info.phase = 2; g_info.run = 1; g_info.mode = 1; g_info.frames = 9; g_info.link_ok = 1; g_info.fe_ready = 1; g_info.tb_idx = 12; g_info.tb_ns = 1000;
    send("#VER\n"); CK(!strcmp(txo, "#OK,V10-NATIVE R25 PROTO=2 EXPERIMENTAL\n")); CK(!strstr(txo, "V2.0.5"));
    send("#ver\r\n"); CK(!strncmp(txo, "#OK,V10-NATIVE", 14));                    /* case-insensitive, CR accepted */
    send("hello\n"); CK(txn == 0);                                                 /* not a command: ignored */
    send("#CAPS\n"); CK(!strncmp(txo, "#OK,CAPS,PROTO=2", 16) && strstr(txo, "UNSUPPORTED=MODE|MEM|FLASH|FPGA|CAL"));
    send("#STATUS\n"); CK(strstr(txo, "PHASE=RUN") && strstr(txo, "SNAP=0"));
    send("#SET?\n"); CK(strstr(txo, "TB_NS=1000") && strstr(txo, "PHASE=RUN"));
    send("#WAV3,1\n"); CK(!strcmp(txo, "#ERR,UNAVAILABLE,NODATA\n"));
    send("#WAV2,1\n"); CK(!strcmp(txo, "#ERR,UNAVAILABLE,NODATA\n"));
    send("#MEAS\n"); CK(!strcmp(txo, "#ERR,UNAVAILABLE,NODATA\n"));
    send("#FREEZE\n"); CK(!strcmp(txo, "#ERR,UNAVAILABLE,NODATA\n"));
    fill_snap(1, 3, 3000);
    send("#WAV3,1\n");
    CK(!strncmp(txo, "#OK,WAV3,1,ENC=U8OFF128,MASK=3,CNT=3000,LEN=6000,RUN=1,MODE=1,REF=1,EXP=1,LIVE=1,CAP=41,SRC=SAMPLES,STATE=LIVE,AGE=2,", 112));
    d = strstr(txo, ",DATA="); CK(d && strstr(txo, "TIMING=NOMINAL,DT_PS=80000,DEC=1,RATE_HZ=12500000,DT_INF_PS=40000") && strstr(txo, "CAL=STOCKDEFAULT"));
    /* R1 WAV3 timing contract: DT_PS only for param==1 with a valid rate; param>1 is UNSCALED (no absolute interval); rate 0 is NA; legacy inference kept as DT_INF_PS */
    sc.slot[sc.latest].rec_param = 10; send("#WAV3,1\n"); CK(strstr(txo, "TIMING=UNSCALED,DT_PS=NA,DEC=10,") && strstr(txo, "DT_INF_PS=40000"));
    sc.slot[sc.latest].rec_param = 1; sc.slot[sc.latest].rate_hz = 0; send("#WAV3,1\n"); CK(strstr(txo, "TIMING=NA,DT_PS=NA,DEC=1,RATE_HZ=0,"));
    sc.slot[sc.latest].rate_hz = 12500000u; send("#WAV3,1\n"); CK(strstr(txo, "TIMING=NOMINAL,DT_PS=80000"));
    d += 6; n = (unsigned)(txo + txn - d); CK(n == 12001 && d[12000] == '\n');     /* 2*3000 bytes hex + LF, A buffer then B buffer, no separator (R8.1 layout) */
    CK(hexdec(d, 12000, b) == 6000); for (i = 0; i < 3000; i++) { CK(b[i] == (uint8_t)(i * 3)); CK(b[3000 + i] == (uint8_t)(255 - i)); }
    send("#WAV3,2\n"); CK(!strcmp(txo, "#ERR,UNSUPPORTED\n")); send("#WAV3\n"); CK(!strcmp(txo, "#ERR\n")); send("#WAV3,x\n"); CK(!strcmp(txo, "#ERR\n")); send("#WAV3,1,2\n"); CK(!strcmp(txo, "#ERR\n"));
    send("#WAV2,1\n"); CK(!strncmp(txo, "#OK,", 4) && txn == 3047); d = txo + 4;
    { const char *c1 = strchr(d, ','); const char *c2 = c1 ? strchr(c1 + 1, ',') : 0; CK(c1 && c2 && c1 - d == 640 && c2 - c1 - 1 == 1200); CK(strlen(c2 + 1) == 1200 + 1);
      hexdec(d, 640, b); CK(b[0] == 1 && b[2] == 1 && b[1] == 0 && b[319] == 0); hexdec(c1 + 1, 1200, b); CK(b[1] == 1 && b[299] == (uint8_t)299 && b[300] == 1); }
    g_info.run = 0; send("#MEAS,A\n"); CK(strstr(txo, "#OK,MEAS,A,CAP=41,STATE=RETAINED") && strstr(txo, "UNIT=UV,SCALE=NOMINAL") && strstr(txo, "PP=123456") && strstr(txo, "FREQ_UHZ=1000000") && strstr(txo, "TIMING=NOMINAL")); g_info.run = 1;
    send("#MEAS,C\n"); CK(!strcmp(txo, "#ERR\n"));
    send("#MEAS,B\n"); CK(strstr(txo, "VALID=0") != 0);
    send("#KEY,5\n"); CK(!strcmp(txo, "#ERR,DENIED\n")); send("#KEY,18\n"); CK(!strcmp(txo, "#ERR\n")); send("#KEY,3,S\n"); CK(!strcmp(txo, "#ERR,DENIED\n")); send("#KEY,3,X\n"); CK(!strcmp(txo, "#ERR\n"));
    send("#MODE,CDC\n"); CK(!strcmp(txo, "#ERR,UNSUPPORTED\n"));
    send("#RMEM,0,4\n"); CK(!strcmp(txo, "#ERR\n")); send("#WFPGAREG,1,2\n"); CK(!strcmp(txo, "#ERR\n")); send("#WFLASH,0\n"); CK(!strcmp(txo, "#ERR\n")); send("#RFLASH,0\n"); CK(!strcmp(txo, "#ERR\n"));
    /* roll / fault gating: no data is exported */
    g_info.roll = 1; send("#WAV3,1\n"); CK(!strcmp(txo, "#ERR,UNAVAILABLE,ROLL\n")); send("#MEAS\n"); CK(!strcmp(txo, "#ERR,UNAVAILABLE,ROLL\n"));
    send("#WAV2,1\n"); CK(!strcmp(txo, "#ERR,UNAVAILABLE,ROLL\n")); g_info.roll = 0;
    /* R21: roll captures: display + stock-engine measurements exported with ROLL/PARTIAL markers, raw samples never */
    sc.slot[sc.latest].roll = 1; sc.slot[sc.latest].partial = 0; g_info.roll = 1;
    send("#WAV3,1\n"); CK(!strcmp(txo, "#ERR,UNAVAILABLE,ROLL\n"));
    send("#WAV2,1\n"); CK(!strncmp(txo, "#OK,", 4) && txn == 3047);
    send("#MEAS,A\n"); CK(strstr(txo, "#OK,MEAS,A,") && strstr(txo, ",STATE=LIVE,ROLL=1,PARTIAL=0,") && strstr(txo, "TIMING=NOMINAL"));
    sc.slot[sc.latest].partial = 1; sc.slot[sc.latest].m[0].tim = 0; send("#MEAS,A\n"); CK(strstr(txo, "ROLL=1,PARTIAL=1,") && strstr(txo, "TIMING=NA"));
    g_info.roll = 0; send("#MEAS,A\n"); CK(strstr(txo, "STATE=RETAINED,ROLL=1,")); send("#WAV3,1\n"); CK(!strcmp(txo, "#ERR,UNAVAILABLE,ROLLRAW\n"));            /* roll left: the roll capture stays exportable but is never LIVE */
    sc.slot[sc.latest].roll = 0; sc.slot[sc.latest].partial = 0;
    /* R23: resampled (fast-timebase) captures: display columns and stock-engine measurements are exported with explicit provenance, raw samples never */
    sc.slot[sc.latest].interp = 1; g_info.interp = 1;
    send("#WAV3,1\n"); CK(!strcmp(txo, "#ERR,UNAVAILABLE,INTERPRAW\n"));
    /* R24: saved-record browser: read-only metadata, never a live capture, no export of stored rows as samples */
    send("#REC?\n"); CK(!strcmp(txo, "#OK,REC,READONLY=1,STORE=NOR,LIVE=0,COUNT=2,CAP=250,OPEN=NONE\n"));
    send("#REC,1\n"); CK(strstr(txo, ",OPEN=1,SLOT=7,TB_IDX=16,CHMODE=1,") && strstr(txo, "KIND=DISPLAYROWS,RAW=0") && strstr(txo, "LIVE=0"));
    send("#REC,CLOSE\n"); CK(strstr(txo, "#OK,REC") != 0); send("#REC,x\n"); CK(!strcmp(txo, "#ERR\n")); send("#REC,\n"); CK(strstr(txo, "#ERR") != 0);
    rec_ret = -101; send("#REC,0\n"); CK(!strcmp(txo, "#ERR,REC,CODE=-101\n")); rec_ret = 0;
    /* R24: probe metadata: voltage fields are ADC-referred, the ratio is reported (never pre-applied) */
    g_info.a_probe = 1; g_info.b_probe = 2; send("#SET?\n"); CK(strstr(txo, ",A_PROBE_X=10,B_PROBE_X=100,VDIV_REF=ADC") != 0); g_info.a_probe = 0; g_info.b_probe = 0;
    /* R24: #FREQ? is read-only; the unit of RAW is not established and is never presented as Hz; LIMIT in #STATUS */
    g_info.fq_state = 1; g_info.fq_cnt = 5; g_info.fq_gate = 7; g_info.fq_polls = 2; g_info.fq_raw = 123456789ull; send("#FREQ?\n");
    CK(!strncmp(txo, "#OK,FREQ,READONLY=1,SRC=FPGA-REG18-19,STATE=VALID,COUNTER=5,TIMECNT=7,POLLS=2,RAW=123456789,UNIT=UNKNOWN,VALIDATED=0", 108));
    g_info.fq_state = 0; send("#FREQ?\n"); CK(strstr(txo, "STATE=BUSY") && !strstr(txo, "RAW="));
    g_info.fq_state = 3; send("#FREQ?\n"); CK(strstr(txo, "STATE=UNAVAILABLE") != 0);
    g_info.limit = 1; send("#STATUS\n"); CK(strstr(txo, ",LIMIT=1") != 0); g_info.limit = 0; send("#STATUS\n"); CK(!strstr(txo, "LIMIT"));
    send("#FREQ,1\n"); CK(strstr(txo, "#ERR") != 0);
    send("#WAV2,1\n"); CK(!strncmp(txo, "#OK,", 4) && txn == 3047);
    send("#MEAS,A\n"); CK(strstr(txo, "#OK,MEAS,A,") && strstr(txo, ",BASIS=RESAMPLED"));
    send("#STATUS\n"); CK(strstr(txo, ",INTERP=1"));
    sc.slot[sc.latest].interp = 0; g_info.interp = 0; send("#MEAS,A\n"); CK(!strstr(txo, "BASIS=")); send("#STATUS\n"); CK(!strstr(txo, "INTERP="));
    g_info.phase = 3; send("#WAV3,1\n"); CK(!strcmp(txo, "#ERR,UNAVAILABLE,FAULT\n")); g_info.phase = 2;
    /* retained vs live */
    g_info.set_epoch = 5; send("#WAV3,1\n"); CK(strstr(txo, "LIVE=0,") && strstr(txo, "STATE=RETAINED")); g_info.set_epoch = 0;
    /* single channel: LEN = CNT */
    fill_snap(2, 1, 1500); send("#WAV3,1\n"); CK(strstr(txo, "MASK=1,CNT=1500,LEN=1500,") && strstr(txo, "REF=2,") && strstr(txo, "CAP=41")); d = strstr(txo, ",DATA="); CK(d && (unsigned)(txo + txn - (d + 6)) == 3001);
    send("#WAV2,1\n"); { const char *c1 = strchr(txo + 4, ','); CK(c1 && strchr(c1 + 1, ',') == 0 && txn == 1846); }                       /* no CH-B block */
    /* remote configuration goes through the ops hook only */
    ctl_calls = 0; ctl_ret = DSO_RES_OK;
    send("#TB,+\n"); CK(!strcmp(txo, "#OK\n") && ctl_calls == 1 && ctl_item == DSO_CTL_TIMEBASE && ctl_dir == 1);
    send("#RANGE,B,-\n"); CK(ctl_item == DSO_CTL_B_RANGE && ctl_dir == -1); send("#POS,a,+\n"); CK(ctl_item == DSO_CTL_A_POS);
    send("#HPOS,-\n"); CK(ctl_item == DSO_CTL_H_POS && ctl_dir == -1); send("#TRIG,SLOPE\n"); CK(ctl_item == DSO_CTL_TRIG_SLOPE); send("#TRIG,SWEEP\n"); CK(ctl_item == DSO_CTL_TRIG_SWEEP);
    send("#TRIG,SRC\n"); CK(ctl_item == DSO_CTL_TRIG_SRC); send("#TRIG,LVL\n"); CK(ctl_item == DSO_CTL_LEVEL_MODE); send("#CHSEL\n"); CK(ctl_item == DSO_CTL_CHSEL); send("#SINGLE\n"); CK(ctl_item == DSO_CTL_SINGLE);
    send("#CPL,B\n"); CK(ctl_item == DSO_CTL_B_CPL);
    i = (unsigned)ctl_calls; send("#TB\n"); CK(!strcmp(txo, "#ERR\n") && (unsigned)ctl_calls == i); send("#TB,x\n"); CK((unsigned)ctl_calls == i); send("#RANGE,C,+\n"); CK((unsigned)ctl_calls == i); send("#TRIG,FOO\n"); CK((unsigned)ctl_calls == i);
    ctl_ret = DSO_RES_LIMIT; send("#TB,+\n"); CK(!strcmp(txo, "#ERR,LIMIT\n")); ctl_ret = DSO_RES_GATED; send("#TB,+\n"); CK(!strcmp(txo, "#ERR,GATED\n")); ctl_ret = DSO_RES_REFUSED; send("#TB,+\n"); CK(!strcmp(txo, "#ERR,REFUSED\n")); ctl_ret = DSO_RES_OK;
    g_info.run = 1; i = (unsigned)ctl_calls; send("#RUN\n"); CK(!strcmp(txo, "#OK,ALREADY\n") && (unsigned)ctl_calls == i); send("#STOP\n"); CK(ctl_item == DSO_CTL_RUNSTOP && (unsigned)ctl_calls == i + 1);
    g_info.run = 0; send("#STOP\n"); CK(!strcmp(txo, "#OK,ALREADY\n")); g_info.run = 2; send("#RUN\n"); CK(!strcmp(txo, "#ERR,STATE\n")); g_info.run = 1;
    /* line handling: over-long line -> error, parser recovers; parse_u32 */
    { char big[400]; memset(big, 0, sizeof big); memset(big, 0x41, 299); big[0] = 0x23; strcat(big, "\n"); send(big); CK(!strcmp(txo, "#ERR\n")); send("#VER\n"); CK(!strncmp(txo, "#OK,V10", 7)); }
    { uint32_t v; CK(dso_parse_u32("123", &v) && v == 123); CK(!dso_parse_u32("", &v)); CK(!dso_parse_u32("12a", &v)); CK(!dso_parse_u32("4294967296", &v)); CK(dso_parse_u32("4294967295", &v) && v == 0xFFFFFFFFu); }
    /* freeze: pinned snapshot stays exported while new captures arrive */
    send("#UNFREEZE\n"); send("#FREEZE\n"); CK(!strcmp(txo, "#OK\n") && sc.pinned >= 0); { uint32_t pid = sc.slot[sc.pinned].id; fill_snap(3, 1, 1000); fill_snap(4, 1, 900); send("#WAV3,1\n"); CK(strstr(txo, "CNT=1500") != 0); CK(sc.slot[sc.pinned].id == pid); }
    send("#UNFREEZE\n"); send("#WAV3,1\n"); CK(strstr(txo, "CNT=900") != 0);
    /* backpressure: transport accepts 5 bytes per call; reply completes over many service calls and stays intact */
    { unsigned calls = 0, before; tx_limit = 5; rxn = rxp = 0; strcpy(rxq, "#WAV3,1\n"); rxn = (unsigned)strlen(rxq); txn = 0; dso_proto_service(&pr); before = txn; CK(before <= 5);
      while (pr.kind != 0 && calls < 20000) { dso_proto_service(&pr); calls++; } CK(pr.kind == 0 && calls > 100); CK(!strncmp(txo, "#OK,WAV3", 8)); CK(txo[txn - 1] == '\n'); CK(sc.streaming < 0); tx_limit = 0xFFFFFFFFu; }
    /* a new capture published while a reply streams goes to the other slot; the streamed reply is not altered */
    { unsigned calls = 0; uint32_t lid; tx_limit = 64; rxn = rxp = 0; strcpy(rxq, "#WAV3,1\n"); rxn = (unsigned)strlen(rxq); txn = 0; dso_proto_service(&pr); CK(sc.streaming >= 0); lid = sc.slot[sc.streaming].id;
      fill_snap(5, 1, 400); CK(sc.slot[sc.streaming].id == lid); fill_snap(6, 1, 300); 
      while (pr.kind != 0 && calls < 20000) { dso_proto_service(&pr); calls++; } CK(strstr(txo, "CNT=900") != 0); txo[txn] = 0; CK(txn == strlen(txo)); { const char *dd = strstr(txo, ",DATA="); CK(dd && (unsigned)(txo + txn - (dd + 6)) == 1801); } tx_limit = 0xFFFFFFFFu; }
    /* link epoch change mid-reply: reply dropped, snapshot released, protocol state clean */
    { tx_limit = 64; rxn = rxp = 0; strcpy(rxq, "#WAV3,1\n"); rxn = (unsigned)strlen(rxq); txn = 0; dso_proto_service(&pr); CK(pr.kind != 0 && sc.streaming >= 0); ep_n++; tx_limit = 0xFFFFFFFFu; dso_proto_service(&pr); CK(pr.kind == 0 && sc.streaming < 0 && pr.n_abort >= 1); send("#VER\n"); CK(!strncmp(txo, "#OK,V10", 7)); }
    { tx_limit = 64; rxn = rxp = 0; strcpy(rxq, "#WAV3,1\n"); rxn = (unsigned)strlen(rxq); txn = 0; dso_proto_service(&pr); link_up = 0; tx_limit = 0xFFFFFFFFu; dso_proto_service(&pr); CK(pr.kind == 0 && sc.streaming < 0); link_up = 1; }
    /* snapshot slot discipline */
    { struct dso_snapctl c; struct dso_snap *s1, *s2; dso_snap_init(&c); CK(!dso_snap_acquire(&c)); s1 = dso_snap_begin(&c); CK(s1 && !dso_snap_begin(&c)); dso_snap_abort(&c); CK(c.latest < 0 && !dso_snap_acquire(&c));
      s1 = dso_snap_begin(&c); dso_snap_commit(&c); CK(c.latest >= 0 && dso_snap_acquire(&c) == s1); s2 = dso_snap_begin(&c); CK(s2 && s2 != s1); dso_snap_commit(&c);
      CK(dso_snap_acquire(&c) == s2 && s2->id == 2 && s1->id == 1); dso_snap_release(&c); CK(dso_snap_freeze(&c) == 0); CK(dso_snap_acquire(&c) == s2); s1 = dso_snap_begin(&c); CK(s1 && s1 != s2); dso_snap_commit(&c); CK(dso_snap_acquire(&c) == s2); /* pinned stays */
      dso_snap_unfreeze(&c); dso_snap_release(&c); }
}
int main(void)
{
    t_descriptors(); t_enumeration(); t_init_log(); t_cdc(); t_proto();
    printf("R16 host tests: %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
