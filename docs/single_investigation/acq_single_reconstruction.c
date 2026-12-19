/* Readable reconstruction of the pieces of the panel handler / measurement selector relevant to the SINGLE reference question.
 * Behavioural, NOT proven equivalent. Evidence = disassembly addresses cited per block (V9 = V1.3.0C PCB915, V10 = V2.0.5-III).
 * Credit: hypothesis skysurf; upstream function names/analysis H1BAN. */
#include "sysparm_acq_partial.h"
#include <stdbool.h>
extern SysParmAcqView g_sys;                       /* V9 0x8019D7A8 / V10 0x801B1FB8 */
extern void recompute_vertical_offsets(void);      /* V9 0x80006D30 / V10 0x800070F8 ("Offset recomputation") */

/* ---- reference selection used by the amplitude/mean measurement -------------------------------------------------
 * V9 meas_amplitude_body 0x80006710 (ldrd @0x80006750 [0xC0]/[0x98], @0x80006964 [0x80]/[0x58])
 * V10 meas_amplitude_body 0x80006AD8 (ldrdeq @0x80006B18 [0xC0], ldrdne @0x80006B1C [0x98], ldrdne @0x80006D28 [0x58], ldrdeq @0x80006D2C [0x80])
 * Selector = sysParm[0] (ldrb @0x80006B00 / V9 equivalent): zero => latched pair, non-zero => live pair.  [VERIFIED in V10; V9 same pattern by xref, not re-read line by line] */
static inline Pair64 measurement_reference_a(void) { return g_sys.run_state == ACQ_STOPPED ? g_sys.latched_pair_a : g_sys.live_pair_a; }
static inline Pair64 measurement_reference_b(void) { return g_sys.run_state == ACQ_STOPPED ? g_sys.latched_pair_b : g_sys.live_pair_b; }

/* ---- RUN/STOP toggle (V10 0x800135E0..0x80013688; V9 0x80012784-ish) -------------------------------------------- */
void on_run_stop_pressed(void)
{
    g_sys.run_state = (g_sys.run_state == ACQ_STOPPED) ? ACQ_RUNNING : ACQ_STOPPED;       /* V10 @0x800135EC..0x800135FC */
    if (g_sys.run_state == ACQ_STOPPED) {                                                  /* V10 beq @0x80013608 -> 0x80013668 */
        g_sys.latched_pair_a = g_sys.live_pair_a;                                          /* V10 @0x80013668..74 (preloaded at fn entry); V9 @0x80012794..A0 */
        g_sys.latched_pair_b = g_sys.live_pair_b;
    }
    g_sys.zero_flag_a = g_sys.zero_flag_b = 0;                                             /* V10 @0x80013684/88 */
}

/* ---- SINGLE button entry (V10 0x80013690; V9 0x800127B4) -------------------------------------------------------- */
void on_single_pressed_V10(const Pair64 entry_live_a, const Pair64 entry_live_b)           /* values loaded at function entry: V10 @0x80013560,0x80013578..80 */
{
    g_sys.run_state = ACQ_SINGLE_ARMED;                                                    /* V10 @0x800136A0..A4; V9 @0x800127C0..C4 */
    /* ... trigger-window bookkeeping ([0x20..0x2C], [0x13F], [0xE8]) identical in both versions ... */
    g_sys.zero_flag_a = g_sys.zero_flag_b = 0;                                             /* both versions */
    g_sys.latched_pair_b = entry_live_b;                                                   /* V10 ONLY @0x800136F0/F4 */
    g_sys.latched_pair_a = entry_live_a;                                                   /* V10 ONLY @0x800136F8 */
    recompute_vertical_offsets();                                                          /* both: V10 @0x80013738, V9 @0x8001284C (after the V10-only snapshot) */
}
void on_single_pressed_V9(void)
{
    g_sys.run_state = ACQ_SINGLE_ARMED;
    g_sys.zero_flag_a = g_sys.zero_flag_b = 0;
    /* no snapshot of live -> latched here */
    recompute_vertical_offsets();
}

/* ---- trigger completion (V10 0x8001B314 @0x8001B5A8; V9 0x800198A0 @0x80019B54): if state==SINGLE_ARMED -> STOPPED ---- */
void on_acquisition_complete(void) { if (g_sys.run_state == ACQ_SINGLE_ARMED) g_sys.run_state = ACQ_STOPPED; }
/* Consequence (static inference, I): after a SINGLE capture completes the measurement reads latched_pair_*.
 *  V10: latched = live values at SINGLE entry (matches the armed acquisition).  V9: latched = value from the most recent STOP press (or startup). */
