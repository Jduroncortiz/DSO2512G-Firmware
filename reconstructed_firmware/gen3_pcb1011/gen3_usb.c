/* Generation III USB CDC transport on top of the ORIGINAL stack: descriptors (mode 2, VID 0483 PID 5740, CDC-ACM, EP 0x81 bulk-IN 512 B,
 * 0x01 bulk-OUT, 0x82 interrupt), ep0/class requests (SET/GET_LINE_CODING 0x20/0x21, SET_CONTROL_LINE_STATE 0x22 in 0x80009C20),
 * endpoint set-up and the ISR all exist in the stock V2.0.5-III image (S). We add only: mode selection, an RX hook, and a TX path.
 * TX path follows the V9B4 pattern (disable USB IRQ, usb_ep_write, ZLP when len%512==0) but with Gen-III addresses re-verified. */
#include "binding.h"
#include "gen3_usb.h"
#define RX_LEN 512u       /* power of two */
#define TX_LEN 4096u      /* power of two */
#define TX_CHUNK 512u     /* upper bound; actual packet size = negotiated EP1 max packet (64 FS / 512 HS) */
static uint8_t rxb[RX_LEN]; static volatile uint32_t rxh, rxt, rx_drop;     /* ISR = writer of rxh, main = writer of rxt */
static uint8_t txb[TX_LEN]; static volatile uint32_t txh, txt;              /* main only */
static volatile uint8_t rx_seen;
void gen3_usb_rx_isr(const uint8_t *buf, uint32_t n)
{
    if (n) rx_seen = 1;
    for (uint32_t i = 0; i < n; i++) {
        if (rxh - rxt >= RX_LEN) { rx_drop += n - i; break; }
        rxb[rxh % RX_LEN] = buf[i]; rxh++;
    }
}
int gen3_usb_rx_byte(void)
{
    if (rxh == rxt) return -1;
    int c = rxb[rxt % RX_LEN]; rxt++; return c;
}
uint32_t gen3_usb_rx_dropped(void) { return rx_drop; }
uint32_t gen3_usb_tx(const char *s, uint32_t n)
{
    uint32_t i = 0;
    while (i < n && txh - txt < TX_LEN) { txb[txh % TX_LEN] = (uint8_t)s[i++]; txh++; }
    return i;
}
static int tx_ready(void)       /* port of V9B4 usb_tx_ready (0x800001E4), operands re-verified for V2.0.5 */
{
    if (GEN3_USB_STATE->mode != 2 || GEN3_USB_STATE->active == 0) return 0;
    uint32_t was = GEN3_INTC_EN0 & GEN3_IRQ_USB_BIT;          /* restore the PREVIOUS enable state, never force it on */
    GEN3_INTC_EN0 &= ~GEN3_IRQ_USB_BIT;
    uint8_t idx = GEN3_MUSB_INDEX; GEN3_MUSB_INDEX = 1;
    int ready = !(GEN3_MUSB_CSR_EP1 & 1u);
    GEN3_MUSB_INDEX = idx;
    if (was) GEN3_INTC_EN0 |= GEN3_IRQ_USB_BIT;
    return ready;
}
static int bulk_write(const uint8_t *p, uint32_t n)   /* port of V9B4 usb_bulk_write (0x80000168). One packet (n <= maxp) only. */
{
    /* usb_ep_write polls TXPKTRDY (<=10M iterations) before every packet (S, 0x80020094-0x800200B0). tx_ready() just proved it clear and the
     * USB IRQ is masked, so that wait exits at once; with n <= maxp there is exactly one packet and the routine returns without waiting again. */
    int ok;
    uint32_t was = GEN3_INTC_EN0 & GEN3_IRQ_USB_BIT;
    GEN3_INTC_EN0 &= ~GEN3_IRQ_USB_BIT;
    ok = (usb_ep_write(1, p, n) == 0);
    if (was) GEN3_INTC_EN0 |= GEN3_IRQ_USB_BIT;
    return ok;
}
static uint8_t zlp_pending;
static void tx_flush(void)      /* at most ONE packet per call: never waits for the host */
{
    static uint8_t chunk[TX_CHUNK];
    uint32_t m = GEN3_USB_EP1_MAXP, n;
    if (m != 64u && m != 512u) return;              /* speed not negotiated yet */
    if (txh == txt && !zlp_pending) return;
    if (!tx_ready()) return;
    if (txh == txt) { if (bulk_write(chunk, 0)) zlp_pending = 0; return; }   /* ZLP terminates a transfer that ended on a packet boundary */
    n = txh - txt; if (n > m) n = m;
    for (uint32_t i = 0; i < n; i++) chunk[i] = txb[(txt + i) % TX_LEN];
    if (!bulk_write(chunk, n)) return;              /* keep data, retry next service */
    txt += n; zlp_pending = (n == m);
}
/* Connection epochs: everything queued for/from an earlier connection is discarded. Triggers: bus reset (ISR hook gen3_usb_bus_reset at 0x80020524,
 * inside the stock reset branch), link state change (mode!=2 or active flag 1<->0), and every mode selection. */
static volatile uint32_t resets, epoch; static uint32_t seen_resets; static uint8_t was_up;
/* R8: the stock ISR derives the per-endpoint max-packet table (0x8009E5B0) only while state byte [0x8009E591]==0 (ISR 0x80020598-0x800205C4/0x80020668) and clears
 * that byte ONLY in usb_set_mode() (0x8001FF34, S: all writers listed in USB_AUDIT.md). A bus reset that renegotiates the speed (HS<->FS) therefore left a stale
 * table in stock. Clearing the byte here (the value stock init writes) makes the next EP0 event recompute it. Race: ISR context only, same context as the reader. */
void gen3_usb_bus_reset(void) { orig_usb_reset_ack(); GEN3_USB_STATE->ep0_state = 0; resets++; }
/* ---- Runtime full-speed descriptor correction (R7) ----
 * Stock serves RAM descriptor copies whose bulk endpoints always say wMaxPacketSize=0x0200 although the controller's own table (0x8009E5B0) is
 * set to 0x40 at full speed. Five bulk endpoint descriptors (S), three configurations: CDC 0x8009E400 (EP 0x81 @..43D, EP 0x01 @..444),
 * class-0x0E 0x8009E5E8 (EP 0x81 @..65B), MSC 0x8009E7F0 (EP 0x81 @..802, EP 0x01 @..809). Each is `07 05 <addr> 02 <lo> <hi> 00`.
 * Not touched: HID interrupt endpoints at 0x8009E5D7/0x8009E5DE (also 0x200; interrupt FS limit is 64) and the CDC notification endpoint.
 * Called before every EP0 handler invocation (hook 0x800205C8), so it precedes any host GET_DESCRIPTOR; idempotent; follows the live POWER bit
 * on every call so repeated resets and speed changes are tracked. All five sites are verified before any byte is written (all-or-nothing). */
static const struct { uint32_t a; uint8_t ep; } desc_sites[5] = { {0x8009E43Du,0x81u}, {0x8009E444u,0x01u}, {0x8009E65Bu,0x81u}, {0x8009E802u,0x81u}, {0x8009E809u,0x01u} };
static uint32_t desc_writes, desc_refusals;
int gen3_usb_desc_sync(uint32_t speed)
{
    uint32_t want = (speed == 3u) ? 0x0200u : (speed == 2u) ? 0x0040u : 0u, i;
    if (!want) return 0;                                  /* speed unknown: leave stock bytes alone */
    for (i = 0; i < 5; i++) {
        volatile uint8_t *p = GEN3_DESC_PTR(desc_sites[i].a);
        uint32_t cur = (uint32_t)p[4] | ((uint32_t)p[5] << 8);
        if (p[0] != 7 || p[1] != 5 || p[2] != desc_sites[i].ep || p[3] != 2 || p[6] != 0 || (cur != 0x0200u && cur != 0x0040u)) { desc_refusals++; return -1; }
    }
    for (i = 0; i < 5; i++) {
        volatile uint8_t *p = GEN3_DESC_PTR(desc_sites[i].a);
        if ((uint32_t)p[4] != (want & 0xFFu) || (uint32_t)p[5] != (want >> 8)) { p[4] = (uint8_t)want; p[5] = (uint8_t)(want >> 8); desc_writes++; }
    }
    return 0;
}
uint32_t gen3_usb_desc_writes(void) { return desc_writes; }
uint32_t gen3_usb_desc_refusals(void) { return desc_refusals; }
void gen3_usb_ep0(void) { (void)gen3_usb_desc_sync(orig_usb_speed()); orig_ep0_handler(); }
uint32_t gen3_usb_epoch(void) { return epoch; }
uint32_t gen3_usb_tx_space(void) { return TX_LEN - (txh - txt); }
static uint8_t live_req, live_on;      /* R8: see gen3_usb_request_live() */
static void new_epoch(void) { rxt = rxh; txt = txh; zlp_pending = 0; live_req = 0; epoch++; }   /* a pending #MODE,LIVE belongs to the connection that asked: a reset/disconnect/mode change cancels it (R8.1 review) */
static void msc_switch_service(void);
void gen3_usb_service(void)
{
    uint8_t up = (GEN3_USB_STATE->mode == 2 && GEN3_USB_STATE->active != 0);
    if (up != was_up || resets != seen_resets) { was_up = up; seen_resets = resets; new_epoch(); }
    tx_flush();
    msc_switch_service();
}
/* Operating-mode selection (replaces the former 400-pass auto-start): the stock "USB connect" screen and its helper call usb_set_mode(4) (mass
 * storage) at 0x8001FDE4 / 0x8001FE3C (only callers, V). Those two call sites are redirected here: entering the stock USB screen selects CDC. */
static uint8_t msc_sel, msc_pending;
uint32_t gen3_screen_lr; uint8_t gen3_screen_f134, gen3_screen_valid;   /* written by gen3_screen_enter (gen3_hooks.S) when the stock USB screen is entered */
int gen3_usb_select_mode(uint32_t requested)
{
    live_on = 0; live_req = 0;                       /* (re-)entering a stock modal USB screen: acquisition is stopped again */
    new_epoch();
    return usb_set_mode((requested == 4u && !msc_sel) ? 2u : requested);
}
/* #MODE,MSC: restore the ORIGINAL mass-storage behaviour. The selector stays on MSC until power-off (RAM only), so re-entering the USB screen
 * gives stock behaviour; the switch itself happens after the reply has left the FIFO. */
void gen3_usb_request_msc(void) { msc_sel = 1; msc_pending = 1; }
int  gen3_usb_msc_selected(void) { return msc_sel; }
static void msc_switch_service(void)
{
    if (msc_pending && txh == txt && !zlp_pending && tx_ready()) { msc_pending = 0; new_epoch(); (void)usb_set_mode(4); }
}

/* ---- R8: explicitly selected, experimental NON-MODAL CDC ("#MODE,LIVE") ----
 * Evidence (S): the stock USB screen function 0x8001FD7C is entered by a TAIL branch at 0x80018D7C (the key handler has already popped its frame, lr = its caller),
 * it pushes nothing (sp -= 8 only) and its loop 0x8001FDF0..0x8001FE10 has no exit. usb_set_mode(2) there brings up the controller and IRQ 26 by itself; the ISR does
 * not depend on the screen loop. Entry trampoline saves lr and settings[0x134]; the loop back-edge trampoline asks gen3_screen_exit_check(): once #MODE,LIVE was
 * accepted and the reply has left the FIFO it returns the saved lr, restores settings[0x134] (the stock screen sets it to 1) and returns from the screen function
 * (add sp,#8; bx lr) as if the key handler had finished. The stock main loop then runs again (acquisition, display refresh, keys, power-off) with CDC still enumerated.
 * NOT hardware validated: whether the UI repaints completely and whether the host keeps the CDC link across the return are hardware-only questions (HW_EVALUATION_R8.md). */
int gen3_usb_request_live(void)
{
    if (live_on) return GEN3_LIVE_ALREADY;
    if (!gen3_screen_valid) return GEN3_LIVE_NOSCREEN;
    if (msc_sel) return GEN3_LIVE_MSC;
    live_req = 1; return GEN3_LIVE_OK;
}
int gen3_usb_live_active(void) { return live_on; }
uint32_t gen3_screen_exit_check(void)    /* called with the stock screen's sp from the loop back-edge; returns 0 (stay in loop) or the saved return address */
{
    if (!live_req || !gen3_screen_valid || msc_sel) return 0;
    if (txh != txt || zlp_pending || !tx_ready()) return 0;      /* the #OK,LIVE reply must have left the FIFO first */
    live_req = 0; gen3_screen_valid = 0; live_on = 1;
    GEN3_SETTINGS[GEN3_SET_USBFLAG] = gen3_screen_f134;
    return gen3_screen_lr;
}
/* Physical-key fallback to stock mass storage (R8): the USB screen always starts in CDC, so without this the stock MSC would only be reachable through a CDC host.
 * A key pressed in the stock USB screen after GEN3_MSC_KEY_ARM polls without any key (so the key that opened the screen / its release are skipped), while no CDC
 * host byte was ever received, selects MSC. The arm threshold is a poll count, NOT a time: calibration is a hardware question (U). */
#define GEN3_MSC_KEY_ARM 20000u
static uint32_t key_idle;
void gen3_usb_screen_key(uint32_t k)
{
    if (msc_sel || rx_seen) return;
    if (k == 0) { if (key_idle < GEN3_MSC_KEY_ARM) key_idle++; return; }
    if (key_idle >= GEN3_MSC_KEY_ARM) gen3_usb_request_msc(); else key_idle = 0;
}
#ifdef GEN3_HOST_TEST
void gen3_usb_test_reset_selection(void) { msc_sel = msc_pending = live_req = live_on = 0; key_idle = 0; txt = txh; zlp_pending = 0; rx_seen = 0; gen3_screen_valid = 0; }
#endif
