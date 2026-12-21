/* R23: pwrkey.c vs stock 0x8001A1E4 vectors (tests/emu_diff_r23_pwrkey.py). Usage: test_r23_pwrkey_host VECTORS */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "pwrkey.h"
int main(int argc, char **argv)
{
    FILE *f; char line[256]; int n = 0, bad = 0;
    if (argc < 2 || !(f = fopen(argv[1], "r"))) return 2;
    while (fgets(line, sizeof line, f)) {
        int st, cnt, ev, tick, pe, ok, s134, rs, rc, re; char lg[64];
        if (sscanf(line, "%d %d %d %d %d %d %d %63s %d %d %d", &st, &cnt, &ev, &tick, &pe, &ok, &s134, lg, &rs, &rc, &re) != 11) return 3;
        struct pk_state s = { (uint8_t)st, (uint8_t)cnt, (uint8_t)ev }; struct pk_in in; struct pk_out out;
        in.tick = (uint8_t)tick; in.pe11_a = (uint8_t)pe; in.pe11_b = 0; in.other_key = (uint8_t)ok; in.s134 = (uint8_t)s134;
        pk_step(&s, &in, &out); n++;
        /* expected log: T always; then P (state 0/1/3), K (state 1 after P), B<beep>, X... */
        char exp[64] = "T"; if (tick) { if (st == 0 || st == 3) strcat(exp, ",P"); else if (st == 1) strcat(exp, ",P,K"); }
        if (!tick) strcpy(exp, "T");
        if (out.beep) { char b[16]; sprintf(b, ",B%x", out.beep); strcat(exp, b); }
        int ok_state = s.state == rs && s.cnt == rc && s.event == re;
        int ok_log = strncmp(lg, exp, strlen(exp)) == 0 && ((out.shutdown_seq == 0) == (strstr(lg, "X") == NULL)) && ((out.ext_call != 0) == (strstr(lg, "X") && strstr(lg, "Xb708") != NULL));
        if (!ok_state || !ok_log) { if (bad++ < 8) printf("FAIL st=%d cnt=%d tick=%d pe=%d ok=%d s134=%d: native %d/%d/%d stock %d/%d/%d log %s (beep %x sd %d ext %d)\n", st, cnt, tick, pe, ok, s134, s.state, s.cnt, s.event, rs, rc, re, lg, out.beep, out.shutdown_seq, out.ext_call); }
    }
    printf("R23 pwrkey: %d cases, %d failures\n", n, bad);
    return bad != 0;
}
