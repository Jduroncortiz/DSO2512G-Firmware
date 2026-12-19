/* #WAV3,1: versioned V10 export of the stock acquisition buffers (R7). Evidence classes: S = read from the stock binary, R = reconstructed, H = host-tested,
 * U = unknown. NOTHING here is hardware-validated.
 *
 * Source (S): the two buffers filled by the stock worker 0x8001747C through 0x8000F7DC (binding.h). We never issue FPGA commands.
 * Coherence (R): the worker and this module both run in the cooperative main loop (the ISR only touches the USB rings), so a copy taken immediately after
 * the original call returns cannot race with a refill. The copy is held in our own memory; a response streams from that copy and while one is streaming
 * new snapshots are skipped (not overwritten), so a response is always one coherent refresh.
 * Validity (S/R): a snapshot is taken only if the worker really ran its FPGA-read path: settings run_state != 2, window lo <= hi, mode byte != 1, and the
 * stored point count is 1..3000. Otherwise the previous snapshot is discarded and the reason is reported. While the stock modal USB screen is active
 * acquisition is stopped: the last coherent snapshot is still served but flagged LIVE=0 (REF no longer advances). LIVE=1 only if a refresh was taken since the
 * last time the modal screen serviced us.
 * Three distinct sequences: REF = our count of coherent snapshots (a buffer refresh we observed; NOT a hardware capture), EXP = responses issued,
 * CAP = confirmed hardware capture sequence: NOT AVAILABLE (no completion/ready flag identified in the stock worker), always reported as NA.
 * Not claimed: volts, physical channel mapping, trigger position, sampling frequency (U). ENC=U8OFF128 is how stock statistics code (0x80006AD4) interprets the
 * bytes (S); it is reported as an encoding identifier, not as calibrated data.
 * Frame: "#OK,WAV3,1,ENC=U8OFF128,MASK=<hex>,CNT=<n>,LEN=<n>,RUN=<n>,MODE=<n>,REF=<n>,EXP=<n>,LIVE=<0|1>,CAP=NA,DATA=<hex buffer0>[<hex buffer1>]\n"
 *   MASK bit0 = stock buffer 0 present, bit1 = stock buffer 1 present; payload order = buffer 0 then buffer 1; LEN = payload bytes = CNT * bits(MASK).
 * Errors: "#ERR,UNSUPPORTED" (version != 1), "#ERR" (syntax), "#ERR,UNAVAILABLE,<NODATA|RUNSTATE2|WINDOW|MODE1|COUNT>". */
#include "binding.h"
#include "gen3_usb.h"
#include "gen3_cmd.h"
#define W3_MAX 3000u
enum { W_OK = 0, W_NODATA, W_RUNSTATE2, W_WINDOW, W_MODE1, W_COUNT };
static const char *const why_name[] = { "OK", "NODATA", "RUNSTATE2", "WINDOW", "MODE1", "COUNT" };
static uint8_t snap[2][W3_MAX];
static uint32_t refseq, expseq, skipped, snap_cnt;
static uint8_t snap_mask, snap_run, snap_mode, snap_live, why = W_NODATA;
static char hdr[160]; static uint32_t hdr_len, out_len, out_idx;
static const char hexd[] = "0123456789ABCDEF";
void gen3_acq_refresh(void)
{
    volatile uint8_t *s = GEN3_SETTINGS; uint32_t lo, hi, mode, run, cnt, mask = 1u, i;
    run = s[0]; mode = s[GEN3_SET_ACQ_MODE];
    lo = (uint32_t)s[GEN3_SET_WINDOW_LO] | ((uint32_t)s[GEN3_SET_WINDOW_LO + 1] << 8);
    hi = (uint32_t)s[GEN3_SET_WINDOW_HI] | ((uint32_t)s[GEN3_SET_WINDOW_HI + 1] << 8);
    if (s[2] == 1u && (s[GEN3_SET_B_READ] | s[GEN3_SET_B_READ + 1] | s[GEN3_SET_B_READ + 2] | s[GEN3_SET_B_READ + 3])) mask |= 2u;
    orig_acq_process();                                    /* unchanged stock behaviour */
    if (run == 2u) { why = W_RUNSTATE2; return; }          /* same early-exit predicates as 0x80017498..0x800174B0 (S) */
    if (lo > hi) { why = W_WINDOW; return; }
    if (mode == 1u) { why = W_MODE1; return; }             /* 300-point path: buffers 0/1 are not filled */
    cnt = GEN3_ACQ_COUNT;
    if (cnt < 1u || cnt > W3_MAX) { why = W_COUNT; return; }
    if (out_idx < out_len) { skipped++; return; }          /* a response is streaming from the current snapshot: keep it coherent */
    for (i = 0; i < cnt; i++) snap[0][i] = GEN3_ACQ_BUF0[i];
    if (mask & 2u) for (i = 0; i < cnt; i++) snap[1][i] = GEN3_ACQ_BUF1[i];
    snap_cnt = cnt; snap_mask = (uint8_t)mask; snap_run = (uint8_t)run; snap_mode = (uint8_t)mode; snap_live = 1; why = W_OK; refseq++;
}
void gen3_wav3_modal(void) { snap_live = 0; }   /* LIVE (R8 meaning) = "the stock acquisition worker is being called by the main loop"; it says NOTHING about capture freshness. 0 while the stock modal USB screen runs (acquisition stopped). */
static uint32_t put_dec(char *p, uint32_t v)       /* no division: libgcc is not linked */
{
    static const uint32_t pw[10] = { 1000000000u, 100000000u, 10000000u, 1000000u, 100000u, 10000u, 1000u, 100u, 10u, 1u };
    uint32_t n = 0, i;
    for (i = 0; i < 10; i++) { char d = '0'; while (v >= pw[i]) { v -= pw[i]; d++; } if (n || d != '0' || i == 9) p[n++] = d; }
    return n;
}
static uint32_t put_str(char *p, const char *s) { uint32_t n = 0; while (s[n]) { p[n] = s[n]; n++; } return n; }
static void build_header(void)
{
    char *p = hdr; uint32_t nb = (snap_mask & 2u) ? 2u : 1u;
    p += put_str(p, "#OK,WAV3,1,ENC=U8OFF128,MASK="); *p++ = hexd[snap_mask & 15u];
    p += put_str(p, ",CNT="); p += put_dec(p, snap_cnt);
    p += put_str(p, ",LEN="); p += put_dec(p, snap_cnt * nb);
    p += put_str(p, ",RUN="); p += put_dec(p, snap_run);
    p += put_str(p, ",MODE="); p += put_dec(p, snap_mode);
    p += put_str(p, ",REF="); p += put_dec(p, refseq);
    p += put_str(p, ",EXP="); p += put_dec(p, expseq);
    p += put_str(p, ",LIVE="); *p++ = (char)('0' + snap_live);
    p += put_str(p, ",CAP=NA,DATA=");
    hdr_len = (uint32_t)(p - hdr);
}
static char out_char(uint32_t p)
{
    uint32_t n, nb = (snap_mask & 2u) ? 2u : 1u; uint8_t v;
    if (p < hdr_len) return hdr[p];
    p -= hdr_len; n = snap_cnt * nb;
    if (p < 2u * n) { uint32_t b = p >> 1; v = (b < snap_cnt) ? snap[0][b] : snap[1][b - snap_cnt]; return hexd[(p & 1u) ? (v & 15u) : (v >> 4)]; }
    return '\n';
}
int gen3_wav3_busy(void) { return out_idx < out_len; }
void gen3_wav3_reset(void) { out_len = out_idx = 0; }
void gen3_wav3_pump(void)
{
    while (out_idx < out_len) {
        char piece[64]; uint32_t room = gen3_usb_tx_space(), n = out_len - out_idx, i;
        if (n > sizeof piece) n = sizeof piece;
        if (n > room) n = room;
        if (!n) return;
        for (i = 0; i < n; i++) piece[i] = out_char(out_idx + i);
        i = gen3_usb_tx(piece, n); out_idx += i;
        if (i < n) return;
    }
}
static int eq(const char *a, const char *b) { for (; *a && *b; a++, b++) { char x = *a, y = *b; if (x >= 'a' && x <= 'z') x -= 32; if (y >= 'a' && y <= 'z') y -= 32; if (x != y) return 0; } return *a == *b; }
int gen3_wav3_command(const char *cmd, const char *a1, const char *a2)
{
    uint32_t v; char rep[40]; uint32_t n;
    if (!eq(cmd, "#WAV3")) return 0;
    if (!a1 || a2 || !gen3_parse_u32(a1, &v)) { gen3_reply("#ERR\n"); return 1; }
    if (v != 1u) { gen3_reply("#ERR,UNSUPPORTED\n"); return 1; }
    if (why != W_OK) { n = put_str(rep, "#ERR,UNAVAILABLE,"); n += put_str(rep + n, why_name[why]); rep[n++] = '\n'; rep[n] = 0; gen3_reply(rep); return 1; }
    expseq++; build_header();
    out_len = hdr_len + 2u * snap_cnt * ((snap_mask & 2u) ? 2u : 1u) + 1u; out_idx = 0;
    gen3_wav3_pump(); return 1;
}
uint32_t gen3_wav3_refresh_seq(void) { return refseq; }
uint32_t gen3_wav3_export_seq(void) { return expseq; }
