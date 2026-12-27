/* FW-DEV-02: NATIVE voltage/time cursor subsystem (independent design; no stock equivalent is claimed or required).
 * Cursors live in DISPLAY space: a voltage cursor is a display code c (the trace row is 255 - c, the same mapping wf_rows() uses), a time cursor is a display column x (0..299,
 * 25 columns per division, 12 divisions). Moving a cursor changes only this struct: it never touches the settings image, the FPGA, the acquisition state or the retained capture.
 * Conversions use the existing contracts and are always NOMINAL:
 *   volts  V_in = (vdiv/25) * (c - 128) - pos       (stock engine convention 0x80006AD8, ground-referred, input-referred; probe ratio applied once for the tip value)
 *   time   t    = (x - 150) * tb_ns * 40 ps         (tb_ns = s[0x18], 1/25 division per column; screen-centre referenced, NOT trigger referenced; sample clock not validated)
 * No calibrated accuracy is implied: a value computed here is a geometry conversion of the displayed trace. */
#ifndef CURSOR_H
#define CURSOR_H
#include <stdint.h>
#define CUR_COLS 300u
enum { CUR_V1 = 0, CUR_V2 = 1, CUR_T1 = 2, CUR_T2 = 3 };
enum { CUR_VIS_OFF = 0, CUR_VIS_V = 1, CUR_VIS_T = 2, CUR_VIS_VT = 3 };
enum { CUR_OK = 0, CUR_ERR_LIMIT = -1, CUR_ERR_HIDDEN = -2, CUR_ERR_CH = -3 };
struct cur_state { uint8_t vis, ch, sel, v[2]; uint16_t t[2]; };
struct cur_geom { int32_t vdiv_uv; int64_t pos_uv; uint32_t probe_x; uint64_t tb_ns; uint8_t timing_ok; };   /* timing_ok = 0: display columns do not map to a valid time axis (roll window not full, Limit) */
struct cur_out {
    uint8_t v_ok, t_ok, inv_ok;                       /* individual availability: unavailable is never reported as zero */
    int64_t v_in_uv[2], dv_in_uv;                     /* ADC-input-referred (uV); dV = V2 - V1 */
    int64_t v_tip_uv[2], dv_tip_uv;                   /* x probe ratio, applied exactly once here */
    int64_t t_ps[2], dt_ps;                           /* picoseconds from screen centre; dt = T2 - T1 */
    int64_t inv_mhz;                                  /* 1/|dt| in milli-hertz, defined only for dt != 0 */
};
void cursor_init(struct cur_state *c);
int  cursor_vis(struct cur_state *c, int dir);                        /* cycles off -> V -> T -> V+T */
int  cursor_select(struct cur_state *c, int dir);                     /* next/previous VISIBLE cursor; CUR_ERR_HIDDEN when none */
int  cursor_channel(struct cur_state *c, int dir, int chb_present);   /* 0 = A, 1 = B; CUR_ERR_CH when B is absent */
int  cursor_move(struct cur_state *c, int dir, unsigned step);        /* moves the selected visible cursor; CUR_ERR_LIMIT at the end stops, state unchanged */
int  cursor_eval(const struct cur_state *c, const struct cur_geom *g, struct cur_out *o);   /* 0 ok; individual fields carry validity */
#endif
