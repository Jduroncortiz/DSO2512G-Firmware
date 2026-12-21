/* R17 generator page (stock 0x80021584 key map). Local controls only; output disabled until the Operator enables it; no remote activation. */
#include "app.h"
extern const uint8_t gen_rom_table[256] __attribute__((weak));   /* R18: provided only by a locally generated stock-derived file (tools/extract_gen_rom.py); absent -> type 6 unsupported */
void app_gen_reset(struct app *a) { gen_init(&a->gen, gen_rom_table); a->gen_ui = 100; a->gen_unit = 1; a->gen_cursor = 2; a->gen_page = 0; a->gen_err = 0; }
static uint32_t ui_to_f01(uint32_t v, uint8_t u) { return u == 0 ? (v + 5) / 10 : u == 1 ? v * 100u : v * 100000u; }
static int gen_hw_ok(const struct app *a) { return a->phase == APP_RUN && a->ses.ops && a->ses.state == ACQ_READY; }
static int apply(struct app *a, int reload)
{
    struct gen_cfg *c = &a->gen.cfg; uint32_t f = ui_to_f01(a->gen_ui, a->gen_unit);
    if (f > gen_max_freq01(c->type) || f == 0) return APP_ERR_CTL_LIMIT;
    c->freq01 = f;
    if (reload && c->enable) { if (!gen_hw_ok(a)) return APP_ERR_GATED; return gen_enable(a->ses.ops, &a->ses.sh, &a->gen); }
    return 0;
}
int app_gen_key(struct app *a, uint32_t ev)
{
    struct gen_cfg *c = &a->gen.cfg; static const uint32_t w[5] = { 10000, 1000, 100, 10, 1 }; int r = 0;
    switch (ev) {
    case 9: a->gen_page = 0; return 1;                                                   /* stock key 9: exit page */
    case 6: a->gen_cursor = a->gen_cursor ? (uint8_t)(a->gen_cursor - 1) : 8; return 1;
    case 8: a->gen_cursor = a->gen_cursor < 8 ? (uint8_t)(a->gen_cursor + 1) : 0; return 1;
    case 0x10: case 0x11: {
        int up = ev == 0x10; uint32_t ov = a->gen_ui, od = c->duty; uint8_t ou = a->gen_unit;
        if (a->gen_cursor < 5) { uint32_t v = a->gen_ui; if (up) { if (v + w[a->gen_cursor] > 99999) return 1; v += w[a->gen_cursor]; } else { if (v < w[a->gen_cursor]) return 1; v -= w[a->gen_cursor]; } a->gen_ui = v; }
        else if (a->gen_cursor == 5) a->gen_unit = (uint8_t)(up ? (a->gen_unit + 1) % 3 : (a->gen_unit + 2) % 3);
        else { static const uint32_t ds[3] = { 100, 10, 1 }; uint32_t d = ds[a->gen_cursor - 6]; if (up) { if (c->duty + d > 990) return 1; c->duty += d; } else { if (c->duty < 10 + d) return 1; c->duty -= d; } }
        r = apply(a, 1);
        if (r) { a->gen_ui = ov; c->duty = od; a->gen_unit = ou; }
        a->gen_err = r; return 1; }
    case 3: a->gen_ui = 100; a->gen_unit = 1; c->duty = 500; r = apply(a, 1); a->gen_err = r; return 1;     /* stock key 3: defaults (1.00 kHz, 500) */
    case 0xB: case 4: {
        uint8_t ot = c->type, nt = (uint8_t)(ev == 0xB ? (ot + 1) % 8 : (ot + 7) % 8);
        if (nt == 6 && !a->gen.rom) nt = (uint8_t)(ev == 0xB ? 7 : 5);                                  /* type 6 needs the locally extracted stock ROM table; skipped when absent */
        c->type = nt; r = apply(a, 1); if (r) c->type = ot; a->gen_err = r; return 1; }
    case 0xF:
        if (c->enable) r = gen_hw_ok(a) ? gen_disable(a->ses.ops, &a->ses.sh, &a->gen) : APP_ERR_GATED;
        else { r = gen_hw_ok(a) ? apply(a, 0) : APP_ERR_GATED; if (!r) r = gen_enable(a->ses.ops, &a->ses.sh, &a->gen); }
        a->gen_err = r; return 1;
    default: return 1;                                                                    /* page open: other keys do nothing (no main keys behind the page) */
    }
}
/* R18 power model glue: 3 MHz down counter, one sample per second (stock timer 1,000,000 us). Idle counter reset by any key event (I). */
void app_power_poll(struct app *a)
{
    if (!a->bat_read || !a->now) return;
    if (!a->pw_run) { power_init(&a->pw, a->img[0x10B]); a->pw_t0 = a->now(); a->pw_run = 1; return; }
    if ((uint32_t)(a->pw_t0 - a->now()) < 3000000u) return;
    a->pw_t0 = a->now(); a->pw.autooff_en = a->img[0x10B] != 0; power_tick(&a->pw, a->bat_read());
}
