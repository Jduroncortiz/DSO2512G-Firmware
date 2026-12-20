/* V10-R13 host test: read-only SPI0 NOR driver MMIO trace == stock 0x8001C9E8 / 0x80020C50 trace (Unicorn-model vectors), structural read-only checks,
 * calibration loader == stock 0x8001AEE8. NOT hardware validated. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "nor_ro.h"
#include "nvm_cal.h"
#include "f1c100s_pio.h"
#include "f1c100s_spi.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
struct ev { uint32_t a, v; int sz; };
static struct ev tr[4096]; static int ntr, stuck; static uint32_t bc, rxi; static struct { uint32_t a, v; } mem[256]; static int nmem;
static uint32_t pat(uint32_t j) { return (j * 37u + 11u) & 0xFFu; }
uint32_t f1c_rd32(uint32_t a)
{
    if (a == F1C_SPI0_BASE + F1C_SPI_GCR) return 3;
    if (a == F1C_SPI0_BASE + F1C_SPI_FSR) return stuck ? 0 : (bc & 0xFF);
    for (int i = 0; i < nmem; i++) if (mem[i].a == a) return mem[i].v;
    return 0;
}
void f1c_wr32(uint32_t a, uint32_t v)
{
    int i; for (i = 0; i < nmem && mem[i].a != a; i++) ;
    if (i == nmem) mem[nmem++].a = a;
    mem[i].v = v; if (a == F1C_SPI0_BASE + F1C_SPI_MBC) bc = v;
    tr[ntr].a = a; tr[ntr].v = v; tr[ntr++].sz = 4;
}
uint8_t f1c_rd8(uint32_t a) { return a == F1C_SPI0_BASE + F1C_SPI_RXD ? (uint8_t)pat(rxi++) : 0; }
void f1c_wr8(uint32_t a, uint8_t v) { tr[ntr].a = a; tr[ntr].v = v; tr[ntr++].sz = 1; }
static void reset(void) { ntr = nmem = 0; bc = rxi = 0; stuck = 0; }
static int hexb(const char *s, uint8_t *o, int n) { for (int i = 0; i < n; i++) { unsigned v; if (sscanf(s + 2 * i, "%2x", &v) != 1) return -1; o[i] = (uint8_t)v; } return 0; }
static int cmp_trace(const char *p, int n)
{
    if (n != ntr) return 0;
    for (int i = 0; i < n; i++) { unsigned a, v; int sz, k; if (sscanf(p, "%x:%x:%d%n", &a, &v, &sz, &k) != 3) return 0; p += k; if (a != tr[i].a || v != tr[i].v || sz != tr[i].sz) return 0; }
    return 1;
}
int main(void)
{
    static char ln[400000]; FILE *f = fopen("tests/vectors/r13_nvm_vectors.txt", "r"); int ninit = 0, nread = 0, ncal = 0; static uint8_t buf[4096];
    if (!f) { puts("no vectors"); return 1; }
    while (fgets(ln, sizeof ln, f)) {
        if (!strncmp(ln, "INIT ", 5)) { int n, k; reset(); CK(nor_ro_init() == NOR_RO_OK); sscanf(ln + 5, "%d%n", &n, &k); CK(cmp_trace(ln + 5 + k, n)); ninit++; }
        else if (!strncmp(ln, "READ ", 5)) {
            unsigned a, l; int n, k; reset(); CK(nor_ro_init() == NOR_RO_OK); ntr = 0; bc = rxi = 0;
            sscanf(ln + 5, "%u %u %d%n", &a, &l, &n, &k); memset(buf, 0xEE, sizeof buf);
            CK(nor_ro_read(a, buf, l) == NOR_RO_OK);
            CK(cmp_trace(ln + 5 + k, n));
            for (unsigned j = 0; j < l; j++) if (buf[j] != pat(4 + j)) { CK(0); break; }
            { int tx = 0; for (int i = 0; i < ntr; i++) if (tr[i].a == F1C_SPI0_BASE + F1C_SPI_TXD) { /* structural: only 0x03 + the 3 address bytes ever reach the TX FIFO */
                if (tx == 0) { CK(tr[i].v == NOR_RO_OP_READ); } else if (tx == 1) { CK(tr[i].v == ((a >> 16) & 0xFF)); } else if (tx == 2) { CK(tr[i].v == ((a >> 8) & 0xFF)); } else if (tx == 3) { CK(tr[i].v == (a & 0xFF)); } tx++; }
              CK(tx == 4); }
            nread++;
        } else if (!strncmp(ln, "CAL ", 4)) {
            uint8_t prior[0x90], rec[0x8E], exp[0x90], got[0x90]; char *p = ln + 4; hexb(p, prior, 0x90); p += 0x120 + 1; hexb(p, rec, 0x8E); p += 0x11C + 1; hexb(p, exp, 0x90);
            memcpy(got, prior, 0x90); int r = nvm_cal_load(got, rec); CK(!memcmp(got, exp, 0x90));
            uint32_t g = rec[0x7E] | rec[0x7F] << 8 | rec[0x80] << 16 | (uint32_t)rec[0x81] << 24; CK((r == NVM_CAL_RECORD_UNVERIFIED) == (g >= 500 && g <= 1500));
            ncal++;
        }
    }
    fclose(f);
    /* argument bounds, explicit failures, chip select always released, nothing transmitted on a range error */
    reset(); (void)nor_ro_init(); ntr = 0;
    CK(nor_ro_read(0, 0, 4) == NOR_RO_ERR_RANGE); CK(nor_ro_read(0, buf, 0) == NOR_RO_ERR_RANGE); CK(nor_ro_read(NOR_RO_SIZE, buf, 1) == NOR_RO_ERR_RANGE);
    CK(nor_ro_read(NOR_RO_SIZE - 1, buf, 2) == NOR_RO_ERR_RANGE); CK(nor_ro_read(0xFFFFFFFFu, buf, 2) == NOR_RO_ERR_RANGE); CK(nor_ro_read(4, buf, 0xFFFFFFFFu) == NOR_RO_ERR_RANGE); CK(ntr == 0);
    CK(nor_ro_read(NOR_RO_SIZE - 1, buf, 1) == NOR_RO_OK);
    ntr = 0; stuck = 1; CK(nor_ro_read(0x2B0000, buf, 345) == NOR_RO_ERR_XFER);
    { uint32_t last = 0; for (int i = 0; i < ntr; i++) if (tr[i].a == F1C_SPI0_BASE + F1C_SPI_TCR) last = tr[i].v; CK(last & 0x80u); }
    printf("R13 nvm: %d init, %d read, %d cal vectors; %d checks, %d failures\n", ninit, nread, ncal, checks, fails);
    return fails != 0;
}
