/* V10 sampling-parameter derivation: reconstruction of the stock routine at 0x800070F8 (labelled scope_update_timebase_params / "sysParm" debug
 * strings; the later label 0x8000745C is an interior address of the same function, which ends at 0x80007DF4). Evidence: S (full disassembly read),
 * R (this file), H (ARM-model differential, tests/emu_diff_r11.py). NOT hardware validated.
 * Inputs (all from the settings image / RAM words, no arguments): s[0x14] timebase index -> 8-byte table at 0x8002BBE8 (time per division in ns,
 * 1-2-5 sequence, 36 entries 1 ns .. 500 s), s[0x4A]/s[0x8C] volts/div index -> table 0x8002BD08 (14 entries), RAM base 0x8009E2F8 (+4 clock word,
 * +8/+12/+16/+20 mode-dependent constants).
 * Outputs written into the image: s[0x18..0x1F] time/div, per-channel vertical values (0x4C,0x58,0x68,0x70,0x90,0x98,0xA8,0xB0), trigger pixel s16
 * s[0x48], sample rate s64 s[0xD0], s[0xEF]/s[0xF4]/s[0xF0], s[8]/s[0xC]/s[0x10] depths, s[0xD8]/s[0xDC], float multiplier s[0xE4], window s[0xE0]/s[0xE2],
 * s[0x30], s[0x38..0x3F], s[0xED], s[0x157], s[0x138].
 * Deviations from stock: index out of table range is refused before any write (stock reads unrelated rodata); a zero divisor yields quotient 0 exactly like the stock
 * 64-bit divide helper (verified) but is reported as ACQ_DV_ERR_DIV0 so the result is never used as a configuration. The stock UI popups/prints (0x8001D710, 0x80019C18) are reported through `notes`, not executed. */
#ifndef ACQ_DERIVE_H
#define ACQ_DERIVE_H
#include <stdint.h>
#define ACQ_DV_ERR_IDX   (-30)   /* s[0x14] > 35 or s[0x4A]/s[0x8C] > 13 */
#define ACQ_DV_ERR_DIV0  (-31)
struct acq_derive_ram {
    uint32_t clk;        /* RAM word 0x8009E2FC (initial 250,000,000) */
    uint32_t w8, w12, w16, w20;   /* 0x8009E300/E304/E308/E30C; initial 0x10000, 60000, 20000, 13 (decompressed RW image) */
};
struct acq_derive_notes { uint8_t limit_popup; };   /* stock calls 0x80019C18("Limit") when R < 15 */
#define ACQ_RAM_INIT { 250000000u, 0x10000u, 60000u, 20000u, 13u }
int acq_derive(uint8_t *s /* ACQ_SET_IMG bytes */, struct acq_derive_ram *ram, struct acq_derive_notes *n);
#endif
