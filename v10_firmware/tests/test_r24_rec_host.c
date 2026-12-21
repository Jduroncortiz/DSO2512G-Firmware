/* R24: saved-record parser. The buffers below are FORMAT VECTORS built from the layout recovered from the stock save/load code (NOT recorded instrument data and NOT an instrument model). */
#include <stdio.h>
#include <string.h>
#include "saved_rec.h"
static int checks, fails;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
static uint8_t flash[0x400000], wk[SR_SLOT_LEN]; static int rd_calls, rd_fail, wr_attempt;
static int rd(uint32_t a, uint8_t *b, uint32_t n) { rd_calls++; if (rd_fail || a + n > sizeof flash) return -1; memcpy(b, flash + a, n); return 0; }
static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static void mkrec(unsigned slot, unsigned tb, unsigned seed)
{
    uint8_t *d = flash + SR_DATA_ADDR + slot * SR_SLOT_LEN; memset(d, 0, SR_SLOT_LEN);
    for (unsigned i = 0; i < 4 * SR_COLS; i++) d[i] = (uint8_t)(seed + i * 7u);
    d[0x4B0 + 0x14] = (uint8_t)tb; d[0x4B0 + 0xE2] = 0x2B; d[0x4B0 + 0xE3] = 1; d[0x4B0 + 2] = 1; d[0x608] = 0x5A; d[0x670] = 0xA5;
}
int main(void)
{
    struct sr_index ix; struct sr_rec r, keep; uint32_t slot = 99; (void)wr_attempt;
    memset(flash, 0xFF, sizeof flash);
    CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_ERR_INDEX);                                            /* erased flash: the stock loader would initialise (write) the index; native only reports */
    memset(flash + SR_INDEX_ADDR, 0, SR_INDEX_LEN); put32(flash + SR_INDEX_ADDR + 0x200, 250); put32(flash + SR_INDEX_ADDR + 0x204, 0);
    CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_ERR_EMPTY && ix.count == 0 && ix.cap == 250);
    put32(flash + SR_INDEX_ADDR + 0x204, 2); flash[SR_INDEX_ADDR] = 3; flash[SR_INDEX_ADDR + 2] = 0; mkrec(3, 0x10, 11); mkrec(0, 0x12, 22);
    CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_OK && slot == 3 && r.set[0x14] == 0x10 && r.rows[0][1] == (uint8_t)(11 + 7) && r.rows[3][0] == (uint8_t)(11 + 0x384 * 7u) && r.blk[0][0] == 0x5A && r.blk[1][0] == 0xA5);
    keep = r; CK(sr_load(rd, 1, &ix, &r, &slot, wk) == SR_OK && slot == 0 && r.set[0x14] == 0x12);
    CK(sr_load(rd, 2, &ix, &r, &slot, wk) == SR_ERR_EMPTY);                                           /* n >= count */
    r = keep; rd_fail = 1; CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_ERR_READ && !memcmp(&r, &keep, sizeof r)); rd_fail = 0;   /* failed read leaves the output untouched */
    /* malformed index / records are rejected, never "repaired" */
    flash[SR_INDEX_ADDR + 2] = 3; CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_ERR_MALFORMED);        /* duplicate slot */
    flash[SR_INDEX_ADDR + 2] = 0; flash[SR_INDEX_ADDR + 1] = 1; flash[SR_INDEX_ADDR] = 0xFA; CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_ERR_MALFORMED);   /* slot 0x1FA >= 250 */
    flash[SR_INDEX_ADDR + 1] = 0; flash[SR_INDEX_ADDR] = 3;
    put32(flash + SR_INDEX_ADDR + 0x204, 251); CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_ERR_INDEX);
    put32(flash + SR_INDEX_ADDR + 0x204, 2); put32(flash + SR_INDEX_ADDR + 0x200, 1); CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_ERR_INDEX);   /* count > cap */
    put32(flash + SR_INDEX_ADDR + 0x200, 250);
    memset(flash + SR_DATA_ADDR + 3 * SR_SLOT_LEN, 0xFF, SR_SLOT_LEN); CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_ERR_ERASED);
    mkrec(3, 0x10, 11); flash[SR_DATA_ADDR + 3 * SR_SLOT_LEN + 0x4B0 + 2] = 5; CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_ERR_MALFORMED);
    mkrec(3, 0x10, 11); flash[SR_DATA_ADDR + 3 * SR_SLOT_LEN + 0x4B0 + 0x14] = 0x60; CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_ERR_MALFORMED);
    mkrec(3, 0x10, 11); flash[SR_DATA_ADDR + 3 * SR_SLOT_LEN + 0x4B0 + 0xE2] = 0x2C; flash[SR_DATA_ADDR + 3 * SR_SLOT_LEN + 0x4B0 + 0xE3] = 1; CK(sr_load(rd, 0, &ix, &r, &slot, wk) == SR_ERR_MALFORMED);   /* window end 300 */
    CK(sr_load(0, 0, &ix, &r, &slot, wk) == SR_ERR_ARG && sr_load(rd, -1, &ix, &r, &slot, wk) == SR_ERR_ARG);
    printf("R24 saved record parser: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
