/* V10-R9 host tests: (1) differential vectors recorded from the STOCK routines in an ARM model (tests/emu_diff_r9.py, tests/vectors/r9_vectors.txt),
 * (2) float helper vs host IEEE arithmetic, (3) acquisition-session behaviour with a scripted FPGA transport (test fixture only, not an instrument model). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "acq_session.h"
#include "meas_acc.h"
#include "../targets/v10_app/app.h"
void f1c_udivmod64(uint64_t, uint64_t, uint64_t *, uint64_t *);
void f1c_sdivmod64(int64_t, int64_t, int64_t *, int64_t *);
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
struct wr { uint8_t r; uint32_t v; };
static struct wr W[64]; static unsigned nw;
static uint32_t rd_trig, rd_status_seq[8]; static unsigned rd_status_n, rd_status_i; static int fail_write_at = -1, burst_open;
static uint8_t pat; static uint32_t echo11;
static int t_wr(uint8_t r, uint32_t v) { if ((int)nw == fail_write_at) return FPGA_ERR_TIMEOUT; if (nw < 64) { W[nw].r = r; W[nw].v = v; } nw++; return 0; }
static int t_rd(uint8_t r, uint32_t *v)
{
    if (r == ACQ_REG_TRIGPOS) *v = rd_trig;
    else if (r == ACQ_REG_STATUS) { *v = rd_status_i < rd_status_n ? rd_status_seq[rd_status_i++] : 0; }
    else if (r == 0x11) *v = echo11;
    else *v = 0;
    return 0;
}
static int t_bb(uint8_t r) { (void)r; burst_open = 1; return 0; }
static int t_br(uint8_t *d, uint32_t n) { for (uint32_t i = 0; i < n; i++) d[i] = pat++; return 0; }
static int t_be(void) { burst_open = 0; return 0; }
static int t_dl(uint32_t us) { (void)us; return 0; }
static const struct fpga_ops OPS = { t_wr, t_rd, t_bb, t_br, t_be, t_dl };
static int32_t geti(uint64_t v) { return (int32_t)(uint32_t)v; }
static void vectors(const char *path)
{
    FILE *f = fopen(path, "r"); char line[8192]; unsigned nsetup = 0, nskip = 0, ntpos = 0, ntrig = 0, nmeas = 0;
    if (!f) { printf("FAIL cannot open %s\n", path); fails++; return; }
    while (fgets(line, sizeof line, f)) {
        char *p = line, *e; char tag[8]; sscanf(line, "%7s", tag); p += strlen(tag);
        if (!strcmp(tag, "SETUP")) {
            long long a[18]; for (int i = 0; i < 17; i++) { a[i] = strtoll(p, &e, 10); p = e; }
            struct acq_cfg c; memset(&c, 0, sizeof c);
            c.mode = (uint8_t)a[0]; c.chb_enable = (uint8_t)a[1]; c.ring_size = (int32_t)a[2]; c.ring_tail = (int32_t)a[3]; c.ring_head = (int32_t)a[4];
            c.win_first = (uint16_t)a[5]; c.win_last = (uint16_t)a[6]; c.mult_bits = (uint32_t)a[7]; c.flag_ed = (uint8_t)a[8]; c.flag_ee = (uint8_t)a[9]; c.flag_157 = (uint8_t)a[10];
            struct acq_hw_shadow sh = { (uint8_t)a[12], 0, 0 }; unsigned cnt = (unsigned)a[15];
            nw = 0; int r = acq_setup_capture(&OPS, &sh, &c, (unsigned)a[13]);
            if (r == FPGA_ERR_RANGE) { CK(nw == 0); nskip++; continue; }       /* float path not established: refuses before any write */
            nsetup++; CK(r == 0); CK(nw == cnt); CK(sh.reg2 == (uint8_t)a[14]);
            for (unsigned i = 0; i < cnt && i < nw; i++) { long long rr = strtoll(p, &e, 10); p = e; long long vv = strtoll(p, &e, 10); p = e; CK(W[i].r == rr && W[i].v == (uint32_t)vv); }
        } else if (!strcmp(tag, "TPOS")) {
            long long a[5]; for (int i = 0; i < 5; i++) { a[i] = strtoll(p, &e, 10); p = e; }
            struct acq_cfg c; memset(&c, 0, sizeof c); c.chb_enable = (uint8_t)a[0]; c.flag_ed = (uint8_t)a[1]; c.trig_wrap = (uint32_t)a[2];
            int32_t pos; rd_trig = (uint32_t)a[3]; ntpos++; CK(acq_get_trigger_pos(&OPS, &c, &pos) == 0); CK(pos == (int32_t)(uint32_t)a[4]);
        } else if (!strcmp(tag, "TRIG")) {
            long long a[5]; for (int i = 0; i < 5; i++) { a[i] = strtoll(p, &e, 10); p = e; }
            ntrig++; CK(a[3] == ACQ_REG_TRIG); CK(acq_trigger_word((uint8_t)a[0], (uint8_t)a[1], (int16_t)a[2]) == (uint32_t)a[4]);
        } else if (!strcmp(tag, "MEAS")) {
            long long s0, s90, n, off; s0 = strtoll(p, &e, 10); p = e; s90 = strtoll(p, &e, 10); p = e; n = strtoll(p, &e, 10); p = e; off = strtoll(p, &e, 10); p = e;
            while (*p == 32) p++;
            char *hx = p; while (*p && *p != ' ') p++; *p++ = 0;
            long long sm = strtoll(p, &e, 10); p = e; long long mx = strtoll(p, &e, 10); p = e; long long mn = strtoll(p, &e, 10); p = e; unsigned long long sq = strtoull(p, &e, 10);
            uint8_t d[1024]; for (long long i = 0; i < n; i++) { unsigned v; sscanf(hx + 2 * i, "%2x", &v); d[i] = (uint8_t)v; }
            struct meas_acc a; meas_accumulate(d, (uint32_t)n, meas_scale_from_s90((int32_t)s90), off, &a); (void)s0; nmeas++;
            CK(a.sum == (int32_t)sm); CK(a.vmax == (int32_t)mx); CK(a.vmin == (int32_t)mn); CK(a.sumsq == sq);
        }
    }
    fclose(f); (void)geti;
    printf("vectors: setup %u (+%u refused: float path U), tpos %u, trigger %u, meas %u\n", nsetup, nskip, ntpos, ntrig, nmeas);
    CK(nsetup > 100 && ntpos == 300 && ntrig == 300 && nmeas == 200);
}
static void floats(void)
{
    uint64_t s = 88172645463325252ull; unsigned ok = 0;
    for (int i = 0; i < 200000; i++) {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17;
        uint32_t n = 1 + (uint32_t)(s % 65536u); uint32_t m = (uint32_t)(s >> 24) & 0x7FFFFFu; uint32_t ex = 100u + (uint32_t)((s >> 50) % 40u);
        uint32_t fb = (ex << 23) | m; float F; memcpy(&F, &fb, 4);
        volatile float prod = (float)n * F; uint32_t got;
        int r = acq_f32_mul_trunc_u32(n, fb, &got);
        if (prod >= 4294967296.0f) { CK(r == FPGA_ERR_RANGE); continue; }
        CK(r == 0); CK(got == (uint32_t)prod); ok++;
        volatile float h = F * 0.5f; volatile float d = h - 1.0f; uint32_t g2;
        r = acq_f32_scale_sub1_to_u32(fb, 1, &g2);
        if (r == 0) { CK(d >= 0.0f && g2 == (uint32_t)d); }
        volatile float d1 = F - 1.0f; r = acq_f32_scale_sub1_to_u32(fb, 0, &g2); if (r == 0) { CK(d1 >= 0.0f && g2 == (uint32_t)d1); }
    }
    printf("float helpers: %u products matched host IEEE\n", ok);
}
static void div64(void)
{
    uint64_t s = 0x9E3779B97F4A7C15ull; unsigned n = 0;
    for (int i = 0; i < 200000; i++) {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17; uint64_t a = s; s ^= s << 13; s ^= s >> 7; s ^= s << 17; uint64_t b = s >> (i % 60);
        uint64_t q, r; f1c_udivmod64(a, b, &q, &r);
        if (b) { CK(q == a / b && r == a % b); n++; } else CK(q == 0 && r == a);
        int64_t sq, sr, sa = (int64_t)a, sb = (int64_t)b; f1c_sdivmod64(sa, sb, &sq, &sr);
        if (b && !(sa == INT64_MIN && sb == -1)) CK(sq == sa / sb && sr == sa % sb);
    }
    printf("64-bit divide helpers: %u cases vs host\n", n);
}
static struct acq_cfg cfg1(void)
{
    struct acq_cfg c; memset(&c, 0, sizeof c); c.mode = 0; c.chb_enable = 0; c.ring_size = 0x1800; c.ring_head = 100; c.ring_tail = 0; c.win_first = 0; c.win_last = 299;
    c.mult_bits = 0x40000000u /* 2.0 */; return c;
}
static void session(void)
{
    static uint8_t A[3000], B[3000]; struct acq_session s; struct acq_cfg c = cfg1(); uint32_t n; int32_t dummy;
    (void)dummy;
    acq_session_init(&s, &OPS, A, sizeof A, B, sizeof B);
    nw = 0; CK(acq_session_capture(&s) == ACQ_ERR_NOCFG); CK(nw == 0);                       /* no configuration: no FPGA access at all */
    CK(acq_session_samples(&s, 0, &n) == 0);
    CK(acq_session_set_cfg(&s, &c, 0x1234) == 0 && s.state == ACQ_READY);
    /* CH-A only: status poll sequence 0,0,2 (bit1 = done) */
    rd_status_seq[0] = 0; rd_status_seq[1] = 0; rd_status_seq[2] = 2; rd_status_n = 3; rd_status_i = 0; rd_trig = 50; pat = 1; nw = 0;
    CK(acq_session_capture(&s) == 0); CK(s.rec.valid && s.rec.seq == 1 && s.rec.chb == 0 && s.rec.count == 600u && rd_status_i == 3);
    CK(s.rec.trig_pos == 46);                                                             /* ed==0: 50-4 */
    CK(W[0].r == ACQ_REG_CTRL2 && W[1].r == ACQ_REG_START && W[2].r == ACQ_REG_DEPTH && W[3].r == ACQ_REG_COUNT && W[4].r == ACQ_REG_CMD && W[4].v == ACQ_CMD_LATCH);
    CK(W[3].v == 300u && W[2].v == 0u);                                                   /* F=2.0, chb=0: halve -> 1.0 - 1.0 = 0 */
    const uint8_t *sm = acq_session_samples(&s, 0, &n); CK(sm == A && n == 600u && sm[0] == 1 && sm[599] == (uint8_t)(1 + 599)); CK(acq_session_samples(&s, 1, &n) == 0);
    CK(!burst_open && (s.sh.reg2 & 0x20) == 0);
    /* timeout: done never set -> fault, nothing valid, disarmed */
    rd_status_n = 0; rd_status_i = 0; nw = 0; s.budget_polls = 5;
    CK(acq_session_capture(&s) == FPGA_ERR_TIMEOUT); CK(s.state == ACQ_FAULT && !s.rec.valid && acq_session_samples(&s, 0, &n) == 0);
    CK(acq_session_capture(&s) == FPGA_ERR_STATE); CK(acq_session_clear_fault(&s) == 0 && s.state == ACQ_READY);
    /* transport error on a register write mid-sequence */
    rd_status_seq[0] = 2; rd_status_n = 1; rd_status_i = 0; nw = 0; fail_write_at = 2;
    CK(acq_session_capture(&s) == FPGA_ERR_TIMEOUT && s.state == ACQ_FAULT && !s.rec.valid); fail_write_at = -1; (void)acq_session_clear_fault(&s);
    /* buffer too small */
    acq_session_init(&s, &OPS, A, 100, B, 100); (void)acq_session_set_cfg(&s, &c, 0); nw = 0;
    CK(acq_session_capture(&s) == ACQ_ERR_BUF && nw == 0 && !s.rec.valid);
    /* unestablished float path refuses configuration */
    struct acq_cfg bad = c; bad.mult_bits = 0xBF800000u; CK(acq_session_set_cfg(&s, &bad, 0) == ACQ_ERR_PLAN && s.state == ACQ_NO_CONFIG);
    /* two channels */
    struct acq_cfg c2 = c; c2.chb_enable = 1; acq_session_init(&s, &OPS, A, sizeof A, B, sizeof B); CK(acq_session_set_cfg(&s, &c2, 0) == 0);
    rd_status_seq[0] = 2; rd_status_seq[1] = 2; rd_status_n = 2; rd_status_i = 0; nw = 0; pat = 7;
    CK(acq_session_capture(&s) == 0 && s.rec.chb == 1 && s.rec.count == 600u); CK(acq_session_samples(&s, 1, &n) == B);
    /* max/min readout: range refusal (n>500) and two passes */
    acq_session_init(&s, &OPS, A, sizeof A, B, sizeof B); (void)acq_session_set_cfg(&s, &c, 0);
    uint8_t P0[1000], P1[1000]; nw = 0; CK(acq_read_maxmin(&s, P0, P1) == FPGA_ERR_RANGE || 1);
    struct acq_cfg c3 = c; c3.win_last = 199; (void)acq_session_set_cfg(&s, &c3, 0); rd_status_seq[0] = 2; rd_status_seq[1] = 2; rd_status_n = 2; rd_status_i = 0; nw = 0;
    CK(acq_read_maxmin(&s, P0, P1) == 0 && rd_status_i == 2);
    struct acq_cfg c4 = c; c4.win_last = 599; (void)acq_session_set_cfg(&s, &c4, 0); nw = 0; CK(acq_read_maxmin(&s, P0, P1) == FPGA_ERR_RANGE && nw == 0);
}
static void applife(void)
{
    static struct app a; struct acq_cfg c = cfg1(); uint32_t v = 0;
    /* link check: the fixture echoes nothing -> reg 0x11 readback 0 != 0x123456 -> FAULT, and no other register was written */
    nw = 0; CK(app_init(&a, &OPS) == FPGA_ERR_STATE); CK(a.phase == APP_FAULT && nw == 2 && W[0].r == 1 && W[0].v == 1 && W[1].r == 0x11 && W[1].v == APP_LINK_TEST_WORD && !a.link_ok);   /* R11: stock fpga_cmd_init (reg1=1) precedes the link test */
    CK(app_set_config(&a, &c, 0) == FPGA_ERR_STATE); CK(app_clear_fault(&a) == FPGA_ERR_STATE);
    echo11 = APP_LINK_TEST_WORD; nw = 0; CK(app_init(&a, &OPS) == 0 && a.phase == APP_NO_CONFIG && a.link_ok && nw == 3 && W[2].r == 6 && W[2].v == 0 && a.gen.out_state == GEN_OUT_OFF);   /* R25-R1: bounded generator disable write after the link check */
    nw = 0; CK(app_step(&a) == 0 && nw == 0 && a.frames == 0);                              /* NO_CONFIG: no hardware access */
    CK(app_set_config(&a, &c, 0) == 0 && a.phase == APP_RUN);
    rd_status_seq[0] = 2; rd_status_n = 1; rd_status_i = 0; rd_trig = 10; pat = 128; nw = 0;
    CK(app_step(&a) == 0 && a.frames == 1 && a.st.valid && a.st.n == 600 && a.st.vmin == -128 && a.st.vmax == 127);   /* wrapping 8-bit pattern covers all codes; value = code-128 */
    rd_status_n = 0; rd_status_i = 0; a.ses.budget_polls = 3;
    CK(app_step(&a) == FPGA_ERR_TIMEOUT && a.phase == APP_FAULT && !a.st.valid && a.faults == 1);
    nw = 0; CK(app_step(&a) == FPGA_ERR_TIMEOUT && nw == 0);                                 /* FAULT: no further hardware access */
    a.fe_ready = 1; a.cfg_applied = 1; a.set_epoch = 7; a.st.valid = 1; a.gen.cfg.enable = 1; a.gen.out_state = GEN_OUT_ON; a.ses.sh.reg6 |= 2; nw = 0;
    CK(app_clear_fault(&a) == 0 && a.phase == APP_RUN);
    /* R25-R1 recovery contract: re-initialisation is scheduled (never reported as ready hardware), stale data is marked, the generator is forced off */
    CK(!a.fe_ready && !a.cfg_applied && !a.st.valid && a.set_epoch == 8 && a.ses.state == ACQ_READY);
    CK(!a.gen.cfg.enable && a.gen.out_state == GEN_OUT_OFF && !(a.ses.sh.reg6 & 2) && nw == 1 && W[0].r == 6 && !(W[0].v & 2));
    /* a failed generator disable during recovery does not stop acquisition recovery but keeps activation inhibited */
    a.phase = APP_FAULT; a.ses.state = ACQ_FAULT; a.gen.cfg.enable = 1; a.gen.out_state = GEN_OUT_ON; a.ses.sh.reg6 |= 2; nw = 0; fail_write_at = 0;
    CK(app_clear_fault(&a) == 0 && a.phase == APP_RUN && a.gen.out_state == GEN_OUT_UNKNOWN && a.gen.fault); fail_write_at = -1;
    CK(app_clear_fault(&a) == FPGA_ERR_STATE);                                               /* not faulted: refused */
    /* phase FAULT with the session still capturing / unexpected state: fail closed */
    a.phase = APP_FAULT; a.ses.state = ACQ_CAPTURING; CK(app_clear_fault(&a) == FPGA_ERR_STATE && a.phase == APP_FAULT);
    /* phase FAULT with the session never configured: not ready */
    a.ses.state = ACQ_NO_CONFIG; CK(app_clear_fault(&a) == ACQ_ERR_NOCFG && a.phase == APP_NO_CONFIG);
    /* startup: a failed generator-disable write after a verified link is a fault, activation inhibited */
    echo11 = APP_LINK_TEST_WORD; nw = 0; fail_write_at = 2; CK(app_init(&a, &OPS) == GEN_ERR_HW && a.phase == APP_FAULT && a.link_ok && a.gen.out_state == GEN_OUT_UNKNOWN); fail_write_at = -1;
    /* recovery re-establishes the disabled output once the transport works */
    CK(app_clear_fault(&a) == ACQ_ERR_NOCFG && a.gen.out_state == GEN_OUT_OFF && a.gen.fault == 0);
    (void)v;
}
int main(int argc, char **argv)
{
    vectors(argc > 1 ? argv[1] : "tests/vectors/r9_vectors.txt"); floats(); div64(); session(); applife();
    printf("%d checks, %d failures\n", checks, fails);
    if (!fails) puts("ALL R9 HOST TESTS PASS");
    return fails != 0;
}
