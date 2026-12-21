#include "usb_cdc.h"
void cdc_init(struct usb_cdc *c, struct usb_musb *u, uint32_t (*now)(void), uint32_t stall_ticks)
{
    uint32_t i; for (i = 0; i < sizeof *c; i++) ((uint8_t *)c)[i] = 0;
    c->u = u; c->now = now; c->stall_ticks = stall_ticks;
}
static void drop_state(struct usb_cdc *c) { c->rxh = c->rxt = c->txh = c->txt = 0; c->host_open = 0; c->epoch++; }
uint32_t cdc_epoch(const struct usb_cdc *c) { return c->epoch; }
int cdc_link_up(const struct usb_cdc *c) { return c->u->dev.configured && c->u->bulk_cfg; }
uint32_t cdc_tx_space(const struct usb_cdc *c) { return CDC_TX_LEN - (c->txh - c->txt); }
uint32_t cdc_tx(struct usb_cdc *c, const uint8_t *p, uint32_t n)
{
    uint32_t room = cdc_tx_space(c), i;
    if (!cdc_link_up(c)) return 0;                                              /* nothing is queued for a link that is not up: the caller sees 0 accepted and aborts its reply */
    if (n > room) n = room;
    if (n && c->txh == c->txt && c->now) c->last_progress = c->now();
    for (i = 0; i < n; i++) c->tx[(c->txh + i) & (CDC_TX_LEN - 1u)] = p[i];
    c->txh += n; return n;
}
int cdc_rx_byte(struct usb_cdc *c)
{
    int v; if (c->rxh == c->rxt) return -1;
    v = c->rx[c->rxt & (CDC_RX_LEN - 1u)]; c->rxt++; return v;
}
void cdc_service(struct usb_cdc *c)
{
    unsigned k; uint8_t *pk = c->pk;
    usb_musb_poll(c->u);
    if (c->seen_epoch != c->u->dev.epoch) { c->seen_epoch = c->u->dev.epoch; drop_state(c); }      /* bus reset / configuration change / disconnect */
    c->host_open = (c->u->dev.ctrl_lines & 1u) ? 1u : 0u;
    if (!cdc_link_up(c)) return;
    for (k = 0; k < CDC_MAX_PKTS_PER_POLL; k++) {                               /* RX: take a packet only if the whole of it fits (otherwise the controller NAKs: backpressure) */
        unsigned n = usb_bulk_out_avail(c->u);
        if (!n) break;
        if (n > CDC_RX_LEN - (c->rxh - c->rxt)) { c->rx_full_events++; break; }
        n = usb_bulk_out_read(c->u, pk, sizeof c->pk);
        for (unsigned i = 0; i < n; i++) c->rx[(c->rxh + i) & (CDC_RX_LEN - 1u)] = pk[i];
        c->rxh += n; c->rx_bytes += n;
    }
    for (k = 0; k < CDC_MAX_PKTS_PER_POLL; k++) {                               /* TX: fragment into max-packet-size packets */
        unsigned n = (unsigned)(c->txh - c->txt), mp = c->u->bulk_maxp;
        if (!n) { if (c->now) c->last_progress = c->now(); break; }
        if (!usb_bulk_in_ready(c->u)) {                                         /* host has not collected the previous packet */
            if (c->now && c->stall_ticks && (uint32_t)(c->last_progress - c->now()) > c->stall_ticks) { c->txt = c->txh; c->tx_aborts++; c->last_progress = c->now(); }   /* host not reading for too long: discard (never block) */
            break;
        }
        if (n > mp) n = mp;
        for (unsigned i = 0; i < n; i++) pk[i] = c->tx[(c->txt + i) & (CDC_TX_LEN - 1u)];
        if (usb_bulk_in_write(c->u, pk, n)) break;
        c->txt += n; c->tx_bytes += n; if (c->now) c->last_progress = c->now();
    }
}
