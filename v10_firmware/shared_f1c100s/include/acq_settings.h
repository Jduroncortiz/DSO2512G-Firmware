/* V10 settings image (stock block at 0x801B1FB8, first 0x159 bytes) handling, reconstructed from:
 *   0x8001ADDC settings loader: reads 345 bytes from flash 0x2B0000 (flash read helper 0x80020C50, cmd 0x03), valid iff byte 344 == 99; copies 344 bytes
 *              into the block and normalises runtime bytes (list in acq_settings.c). Returns 1 if loaded, 0 otherwise.
 *   0x80012EBC default init (used when the loader returns 0): fixed constants only. Side effects NOT reproduced (U/HW): calls to 0x80019C18,
 *              0x8001D710 (debug print), 0x80021AC0(s[264]), 0x8000FCFC(s[256],s[252]), 0x8000FD68(s[250]), 0x8001B708(0x2B0000), 0x8001D714(255).
 *   0x8000F900 apply_config -> acq_apply_config (reg2, timebase reg7, trigger reg5, regs 0x0E/0x08, cmds 2 and 4).
 * Read-only: nothing here writes flash; the flash read itself is a transport the caller supplies. Settings producers that derive s[0xD0] (sample rate)
 * from the timebase index (stock scope_update_timebase_params 0x8000745C and its table at pool 0x80007424) are NOT reconstructed (U): rate_d is taken
 * from the image as stored and flagged `rate_from_image`. NOT hardware validated. */
#ifndef ACQ_SETTINGS_H
#define ACQ_SETTINGS_H
#include "acq_session.h"
#include "acq_timebase.h"
#define ACQ_SET_IMG   0x159u      /* bytes compared/maintained (stock block continues beyond) */
#define ACQ_SET_FLASH 0x2B0000u   /* flash address read by the stock loader */
#define ACQ_SET_BLOB  345u        /* bytes read from flash; blob[344] is the validity marker */
#define ACQ_SET_MARK  99u
struct acq_settings {
    struct acq_cfg cfg;
    int64_t  scale_d0;          /* s[0xD0] */
    uint32_t rate_d;            /* low 32 bits of s[0xD0] (timebase divisor, I: sample rate in Hz) */
    uint8_t  trig_en;           /* s[0x42] */
    uint8_t  trig_b16;          /* s[0x40] */
    int16_t  trig_level;        /* s[0x48] */
    uint8_t  timebase_index;    /* s[0x14] (stock default 16) */
    uint8_t  rate_from_image;   /* always 1 here: s[0xD0] was not derived natively */
};
int  acq_settings_load(uint8_t img[ACQ_SET_IMG], const uint8_t blob[ACQ_SET_BLOB]);   /* 1 loaded, 0 invalid marker (img untouched) */
void acq_settings_defaults(uint8_t img[ACQ_SET_IMG]);                                  /* stock default constants only */
void acq_settings_view(const uint8_t *img /* ACQ_SET_IMG bytes */, struct acq_settings *out);
/* Stock 0x8000F900. Fails before any write if rate_d==0 (stock behaviour unreconstructed). Clock W is the stock RAM word 0x8009E2FC. */
int  acq_apply_config(const struct fpga_ops *o, struct acq_hw_shadow *sh, const struct acq_settings *s, uint32_t clk_w);
/* Stock refresh executed after BOTH the flash loader (0x8001ADDC) and the default init (0x80012EBC): each ends with 0x8001D714(255) -> key handler
 * 0x8001D71C -> (when s[1] is 1, 4 or 5) 0x80013520 (clears s[0x40],s[0x12E] if s[2]==0) ... -> scope parameter derivation 0x800070F8 -> tail that sets
 * s[0xF5], s[0xE8]=1, s[0xEA]=(s[0xED]==0), s[0x133]=1. Differentially verified against the stock chain (tests/emu_diff_r11.py CHAIN vectors).
 * Not reproduced (unidentified FPGA/UI side effects): 0x8000F9B0 (FPGA reg 0x1A), 0x80008BA0, 0x800095FC (channel front-end config), RAM flag 0x8009E314. */
struct acq_derive_ram; struct acq_derive_notes;
int acq_settings_refresh(uint8_t img[ACQ_SET_IMG], struct acq_derive_ram *ram, struct acq_derive_notes *nt);   /* ACQ_DV_* or 0 */
#endif
