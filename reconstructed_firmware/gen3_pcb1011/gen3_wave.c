/* #WAV2,1 / #FREEZE / #UNFREEZE for Generation III. Mode 1 only: the display-waveform blocks (see binding.h). Modes 2/3 of V9B4 export MOD-added raw
 * buffers that do not exist in the stock V2.0.5-III image -> #ERR,UNSUPPORTED (no invented data).
 * Output (legacy framing): "#OK," hex(header 320 B) "," hex(A1 300 B A2 300 B) ["," hex(B1 B2) if channel B enabled] "\n".
 * Memory: one coherent snapshot (<= 320+1200 B) taken in main-loop context, then streamed through the TX ring in <=64-character pieces
 * (bounded memory, nothing truncated: the pump only advances as the ring accepts bytes). */
#include "binding.h"
#include "gen3_usb.h"
#include "gen3_cmd.h"
#define HDR_LEN 320u
static uint8_t snap[HDR_LEN + 4u * GEN3_WAVE_COLS]; static uint8_t snap_chb, have_snap, frozen;
static uint32_t seq, out_len, out_idx;                   /* out_len>0 while a response is streaming */
static const char hexd[] = "0123456789ABCDEF";
/* Explicit serialization of the 320-byte legacy header. Only fields with direct evidence are filled; everything else is 0 (documented in GEN3_WAV2.md).
 * It is NOT a copy of the settings struct. */
void gen3_wave_header(uint8_t *h, const volatile uint8_t *settings)
{
    for (uint32_t i = 0; i < HDR_LEN; i++) h[i] = 0;
    h[0] = settings[GEN3_SET_RUNSTATE];
    h[2] = (settings[GEN3_SET_CHB_ENABLE] == 1u) ? 1u : 0u;
}
static void take_snapshot(void)
{
    volatile const uint8_t *s = GEN3_SETTINGS; uint32_t o = HDR_LEN;
    gen3_wave_header(snap, s);
    snap_chb = snap[2];
    for (uint32_t i = 0; i < GEN3_WAVE_COLS; i++) snap[o + i] = s[GEN3_WAVE_A1_OFF + i];
    o += GEN3_WAVE_COLS;
    for (uint32_t i = 0; i < GEN3_WAVE_COLS; i++) snap[o + i] = s[GEN3_WAVE_A2_OFF + i];
    o += GEN3_WAVE_COLS;
    if (snap_chb) {
        for (uint32_t i = 0; i < GEN3_WAVE_COLS; i++) snap[o + i] = s[GEN3_WAVE_B1_OFF + i];
        o += GEN3_WAVE_COLS;
        for (uint32_t i = 0; i < GEN3_WAVE_COLS; i++) snap[o + i] = s[GEN3_WAVE_B2_OFF + i];
    }
    have_snap = 1; seq++;
}
/* character at output position p of the response */
static char out_char(uint32_t p)
{
    uint32_t a_end, chb_start;
    if (p < 4u) return "#OK,"[p];
    p -= 4u;
    if (p < 2u * HDR_LEN) { uint8_t v = snap[p >> 1]; return hexd[(p & 1u) ? (v & 15u) : (v >> 4)]; }
    p -= 2u * HDR_LEN;
    if (p == 0) return ',';
    p--;
    a_end = 4u * GEN3_WAVE_COLS;                          /* chars for channel A: 2 arrays * 300 B * 2 */
    if (p < a_end) { uint8_t v = snap[HDR_LEN + (p >> 1)]; return hexd[(p & 1u) ? (v & 15u) : (v >> 4)]; }
    p -= a_end;
    if (snap_chb) {
        if (p == 0) return ',';
        p--;
        chb_start = HDR_LEN + 2u * GEN3_WAVE_COLS;
        if (p < a_end) { uint8_t v = snap[chb_start + (p >> 1)]; return hexd[(p & 1u) ? (v & 15u) : (v >> 4)]; }
    }
    return '\n';
}
int gen3_wave_busy(void) { return out_idx < out_len; }
void gen3_wave_reset(void) { out_len = out_idx = 0; frozen = 0; have_snap = 0; }      /* new connection: no stale snapshot / freeze */
void gen3_wave_pump(void)
{
    while (out_idx < out_len) {
        char piece[64]; uint32_t room = gen3_usb_tx_space(), n = out_len - out_idx, i;
        if (n > sizeof piece) n = sizeof piece;
        if (n > room) n = room;
        if (!n) return;
        for (i = 0; i < n; i++) piece[i] = out_char(out_idx + i);
        i = gen3_usb_tx(piece, n); out_idx += i;           /* ring space was checked: i == n */
        if (i < n) return;
    }
}
static int eq(const char *a, const char *b) { for (; *a && *b; a++, b++) { char x = *a, y = *b; if (x >= 'a' && x <= 'z') x -= 32; if (y >= 'a' && y <= 'z') y -= 32; if (x != y) return 0; } return *a == *b; }
int gen3_wave_command(const char *cmd, const char *a1, const char *a2)
{
    uint32_t m;
    if (eq(cmd, "#WAV2")) {
        if (!a1 || a2 || !gen3_parse_u32(a1, &m)) { gen3_reply("#ERR\n"); return 1; }
        if (m != 1u) { gen3_reply("#ERR,UNSUPPORTED\n"); return 1; }
        if (!frozen || !have_snap) take_snapshot();
        out_len = 4u + 2u * HDR_LEN + 1u + 4u * GEN3_WAVE_COLS + (snap_chb ? 1u + 4u * GEN3_WAVE_COLS : 0u) + 1u; out_idx = 0;
        gen3_wave_pump(); return 1;
    }
    if (eq(cmd, "#FREEZE")) {                              /* #FREEZE: take a snapshot now and keep serving it until #UNFREEZE */
        if (a1) { gen3_reply("#ERR\n"); return 1; }
        take_snapshot(); frozen = 1; gen3_reply("#OK\n"); return 1;
    }
    if (eq(cmd, "#UNFREEZE")) { if (a1) { gen3_reply("#ERR\n"); return 1; } frozen = 0; gen3_reply("#OK\n"); return 1; }
    return 0;
}
uint32_t gen3_wave_seq(void) { return seq; }
