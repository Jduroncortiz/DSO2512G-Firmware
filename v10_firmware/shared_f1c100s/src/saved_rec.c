#include "saved_rec.h"
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
int sr_parse_index(const uint8_t *b, struct sr_index *ix)
{
    if (!b || !ix) return SR_ERR_ARG;
    ix->cap = le32(b + 0x200); ix->count = le32(b + 0x204);
    if (!(ix->count <= SR_SLOTS && ix->cap <= SR_SLOTS && ix->count <= ix->cap)) return SR_ERR_INDEX;          /* stock 0x8001BAC0..0x8001BAD0 */
    for (unsigned i = 0; i < SR_SLOTS; i++) ix->slot[i] = (uint16_t)(b[2 * i] | b[2 * i + 1] << 8);
    for (unsigned i = 0; i < ix->count; i++) {
        if (ix->slot[i] >= SR_SLOTS) return SR_ERR_MALFORMED;                                                  /* stock reader would read beyond the slot area */
        for (unsigned j = 0; j < i; j++) if (ix->slot[j] == ix->slot[i]) return SR_ERR_MALFORMED;               /* the stock allocator never hands out a slot twice */
    }
    return SR_OK;
}
int sr_parse_slot(const uint8_t *b, struct sr_rec *r)
{
    unsigned i, ff = 1;
    if (!b || !r) return SR_ERR_ARG;
    for (i = 0; i < SR_SLOT_LEN && ff; i++) if (b[i] != 0xFFu) ff = 0;
    if (ff) return SR_ERR_ERASED;
    {   const uint8_t *s = b + 0x4B0; unsigned first = (unsigned)(s[0xE0] | s[0xE1] << 8), last = (unsigned)(s[0xE2] | s[0xE3] << 8);
        if (s[2] > 1 || s[0xEF] > 2 || s[0x14] > 0x28 || first > last || last >= SR_COLS) return SR_ERR_MALFORMED;      /* plausibility only (no checksum exists): channel mode, derived mode, timebase index, window */
    }
    for (i = 0; i < SR_COLS; i++) { r->rows[0][i] = b[i]; r->rows[1][i] = b[0x12C + i]; r->rows[2][i] = b[0x258 + i]; r->rows[3][i] = b[0x384 + i]; }
    for (i = 0; i < SR_SET_LEN; i++) r->set[i] = b[0x4B0 + i];
    for (i = 0; i < 0x68; i++) { r->blk[0][i] = b[0x608 + i]; r->blk[1][i] = b[0x670 + i]; }
    return SR_OK;
}
int sr_load(sr_read_fn rd, int n, struct sr_index *ix, struct sr_rec *r, uint32_t *slot, uint8_t *work)
{
    int e; uint32_t s;
    if (!rd || !ix || !r || !work || n < 0) return SR_ERR_ARG;
    if (rd(SR_INDEX_ADDR, work, SR_INDEX_LEN)) return SR_ERR_READ;
    if ((e = sr_parse_index(work, ix))) return e;
    if ((uint32_t)n >= ix->count) return SR_ERR_EMPTY;                                                         /* stock 0x8001EC0C: n >= count -> 0 */
    s = ix->slot[n];
    if (rd(SR_DATA_ADDR + s * SR_SLOT_LEN, work, SR_SLOT_LEN)) return SR_ERR_READ;
    if ((e = sr_parse_slot(work, r))) return e;                                                                /* all validation precedes the first store into r */
    if (slot) *slot = s;
    return SR_OK;
}
