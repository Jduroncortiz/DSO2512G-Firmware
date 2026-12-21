/* V10-R24: stock saved-waveform record format (flash 0x2F2000 index, 0x2F3000 + slot*0x800 data), reconstructed from the stock save path 0x8001B854, index loader 0x8001BA7C and
 * reader 0x8001EC04 (S, R). READ-ONLY: this module parses buffers; it never writes. Evidence summary:
 *  index (0x208 bytes at 0x2F2000): u16 slot[250] at +0x000, u32 cap at +0x200, u32 count at +0x204. Stock validity: count <= 250 && cap <= 250 && count <= cap; otherwise the stock loader
 *  REINITIALISES the index by writing (cap = 250, count = 0, slot[] = 0): native never does that and reports the index as invalid/uninitialised instead.
 *  record n (list position) = slot[n] (n < count); data at 0x2F3000 + slot * 0x800 (0x800 bytes): +0x000 / +0x12C CH-A display rows (stock records 0x801B25C6 / 0x801B26F2, 300 bytes each),
 *  +0x258 / +0x384 CH-B display rows (0x801B2A7C / 0x801B2BA8), +0x4B0 settings s[0..0x157] (0x158 bytes), +0x608 and +0x670 two 0x68-byte blocks copied from RAM 0x801F1230 / 0x801F1298
 *  (content U), remainder of the 0x800 bytes is unused by the writer (stale stack bytes). No checksum or magic exists in the format (S): integrity can only be checked by plausibility.
 *  The stock reader copies the settings over the LIVE settings and sets s[1]=3; the native viewer never does (a stored record is never merged into live state).
 * Content is the display-row representation (rows 0..255 per column), NOT raw ADC samples. NOT hardware validated: no flash access was ever performed. */
#ifndef SAVED_REC_H
#define SAVED_REC_H
#include <stdint.h>
#define SR_SLOTS 250u
#define SR_INDEX_ADDR 0x2F2000u
#define SR_INDEX_LEN 0x208u
#define SR_DATA_ADDR 0x2F3000u
#define SR_SLOT_LEN 0x800u
#define SR_COLS 300u
#define SR_SET_LEN 0x158u
enum { SR_OK = 0, SR_ERR_ARG = -100, SR_ERR_INDEX = -101, SR_ERR_EMPTY = -102, SR_ERR_SLOT = -103, SR_ERR_ERASED = -104, SR_ERR_MALFORMED = -105, SR_ERR_READ = -106 };
struct sr_index { uint16_t slot[SR_SLOTS]; uint32_t cap, count; };
struct sr_rec { uint8_t rows[4][SR_COLS]; uint8_t set[SR_SET_LEN]; uint8_t blk[2][0x68]; };       /* rows: 0 A hi-array (+0x000), 1 A (+0x12C), 2 B (+0x258), 3 B (+0x384) */
typedef int (*sr_read_fn)(uint32_t addr, uint8_t *buf, uint32_t len);
int sr_parse_index(const uint8_t *blob, struct sr_index *ix);            /* SR_ERR_INDEX if the stock validity test fails (stock would rewrite: native never writes); SR_ERR_MALFORMED for slot numbers >= 250 or duplicates among the first `count` entries */
int sr_parse_slot(const uint8_t *blob, struct sr_rec *r);               /* SR_ERR_ERASED (all 0xFF) / SR_ERR_MALFORMED (implausible settings) */
int sr_load(sr_read_fn rd, int n, struct sr_index *ix, struct sr_rec *r, uint32_t *slot, uint8_t *work);   /* index + record n; `work` = caller scratch of SR_SLOT_LEN bytes (no large stack frames); read errors -> SR_ERR_READ; r untouched on error (ix may be updated: informational) */
#endif
