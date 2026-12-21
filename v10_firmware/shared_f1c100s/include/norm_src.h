/* V10-R24: stock normal-sample display source 0x8001C42C -> 0x80010720 (s[0xEF]==0 branch, 0x80010850..0x80010934), reconstructed from disassembly (R) and checked against the stock
 * routines in Unicorn (H, tests/emu_diff_r24_norm.py). Used by the column builder 0x80007DF8 when the display record cannot come from the hardware max/min read-out
 * (s[0xEF]==0 && s[0xF4]==1). Pure arithmetic: this module performs no I/O. Not hardware validated. */
#ifndef NORM_SRC_H
#define NORM_SRC_H
#include <stdint.h>
enum { NS_OK = 0, NS_ERR_ARG = -95, NS_ERR_FLOAT = -96, NS_ERR_RANGE = -97 };
#define NS_MAX_COUNT 1536u          /* native buffer bound (F4==1 means R<=1500 samples per screen); larger plans are refused, never truncated */
struct ns_cfg { int64_t s38; int32_t head, size; uint8_t chmode; uint32_t fm_bits; };      /* s64[0x38], s[0x44], s[0x10], s[2], float s[0xE4] bits */
struct ns_plan { int32_t start; uint32_t n, count, param, adj0; };                           /* adj0 = [0x8009E340] */
int ns_plan_make(const struct ns_cfg *c, struct ns_plan *p);
#endif
