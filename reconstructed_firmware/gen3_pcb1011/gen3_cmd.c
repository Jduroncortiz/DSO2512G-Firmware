/* Generation III command path (#VER, #KEY; #WAV2/#FREEZE in gen3_wave.c). Bounded line assembly. Replies are queued ATOMICALLY: a reply is
 * built in a private buffer and streamed into the transport ring by a small state machine; no new command is processed until the previous
 * reply has been fully queued, and nothing is silently truncated. State is dropped on every new USB connection (epoch change). */
#include <stdint.h>
#include "gen3_key.h"
#include "gen3_usb.h"
#include "gen3_cmd.h"
#define GEN3_LINE_MAX 96u
static char line[GEN3_LINE_MAX + 1u]; static uint32_t line_len; static uint8_t line_overflow;
static char rep[GEN3_REPLY_MAX]; static uint32_t rep_len, rep_off; static uint32_t seen_epoch;
int gen3_reply_busy(void) { return rep_off < rep_len; }
void gen3_reply(const char *s)                   /* only when !gen3_reply_busy(); replies longer than the buffer are a programming error and become #ERR */
{
    uint32_t n = 0; while (s[n]) n++;
    if (n >= GEN3_REPLY_MAX) { s = "#ERR,INTERNAL\n"; n = 14; }
    for (uint32_t i = 0; i < n; i++) rep[i] = s[i];
    rep_len = n; rep_off = 0;
}
static void pump(void) { if (rep_off < rep_len) rep_off += gen3_usb_tx(rep + rep_off, rep_len - rep_off); }
int gen3_parse_u32(const char *s, uint32_t *out)   /* decimal, whole string, rejects empty, non-digits and values > 0xFFFFFFFF */
{
    uint32_t v = 0, n = 0;
    for (; *s; s++, n++) {
        uint32_t d;
        if (*s < '0' || *s > '9') return 0;
        d = (uint32_t)(*s - '0');
        if (v > (0xFFFFFFFFu - d) / 10u) return 0;       /* v*10+d would overflow */
        v = v * 10u + d;
    }
    *out = v; return n != 0;
}
static int eq_nocase(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) { char x = *a, y = *b; if (x >= 'a' && x <= 'z') x = (char)(x - 32); if (y >= 'a' && y <= 'z') y = (char)(y - 32); if (x != y) return 0; }
    return *a == *b;
}
static void handle_line(char *l)
{
    char *comma = l, *arg = 0, *arg2 = 0;
    if (l[0] != '#') return;                                       /* not a command: ignored (no reply) */
    while (*comma && *comma != ',') comma++;
    if (*comma == ',') { *comma = 0; arg = comma + 1; for (comma = arg; *comma && *comma != ','; comma++) { } if (*comma == ',') { *comma = 0; arg2 = comma + 1; } }
    if (eq_nocase(l, "#VER") && !arg) { gen3_reply("#OK,V2.0.5-III G3-USB-0.2 EXPERIMENTAL\n"); return; }
    if (eq_nocase(l, "#KEY") && arg) {                              /* #KEY,<1..17>[,S] */
        uint32_t k; int shift = 0; Gen3KeyResult r;
        if (arg2) { if (!(arg2[0] == 'S' || arg2[0] == 's') || arg2[1]) { gen3_reply("#ERR\n"); return; } shift = 1; }
        if (!gen3_parse_u32(arg, &k)) { gen3_reply("#ERR\n"); return; }
        r = gen3_key_inject(k, shift);
        gen3_reply(r == GEN3_KEY_OK ? "#OK\n" : r == GEN3_KEY_DENIED ? "#ERR,DENIED\n" : r == GEN3_KEY_FULL ? "#ERR,BUSY\n" : "#ERR\n");
        return;
    }
    if (eq_nocase(l, "#MODE") && arg && !arg2) {
        if (eq_nocase(arg, "MSC")) { if (gen3_usb_live_active()) { gen3_reply("#ERR,NOTMODAL\n"); return; } gen3_usb_request_msc(); gen3_reply("#OK,MSC\n"); return; }
        if (eq_nocase(arg, "LIVE")) {
            int r = gen3_usb_request_live();
            gen3_reply(r == GEN3_LIVE_OK ? "#OK,LIVE\n" : r == GEN3_LIVE_ALREADY ? "#OK,LIVE,ALREADY\n" : r == GEN3_LIVE_MSC ? "#ERR,MSC\n" : "#ERR,NOSCREEN\n"); return;
        }
        if (eq_nocase(arg, "CDC")) { gen3_reply(gen3_usb_msc_selected() ? "#ERR,POWERCYCLE\n" : "#OK,CDC\n"); return; }
        gen3_reply("#ERR\n"); return;
    }
    if (gen3_wav3_command(l, arg, arg2)) return;                  /* #WAV3 */
    if (gen3_wave_command(l, arg, arg2)) return;                   /* #WAV2 / #FREEZE / #UNFREEZE */
    gen3_reply("#ERR\n");
}
void gen3_cmd_service(void)      /* main-loop / USB-screen-loop context */
{
    int c;
    if (seen_epoch != gen3_usb_epoch()) { seen_epoch = gen3_usb_epoch(); line_len = 0; line_overflow = 0; rep_len = rep_off = 0; gen3_key_clear(); gen3_wave_reset(); gen3_wav3_reset(); }
    pump(); gen3_wave_pump(); gen3_wav3_pump();
    while (!gen3_reply_busy() && !gen3_wave_busy() && !gen3_wav3_busy() && (c = gen3_usb_rx_byte()) >= 0) {
        if (c == '\r' || c == '\n') {
            if (line_overflow) { gen3_reply("#ERR\n"); line_overflow = 0; line_len = 0; }
            else if (line_len) { line[line_len] = 0; line_len = 0; handle_line(line); }
            pump();
        } else if (line_len < GEN3_LINE_MAX) line[line_len++] = (char)c;
        else line_overflow = 1;
    }
}
