/* R18: power model vs stock (Unicorn vectors of 0x8001A044 for all 64 raw values) and state transitions. No hardware, no latch hook. */
#include <stdio.h>
#include "power.h"
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "tests/vectors/r18_power.txt", "r"); int raw, exp; uint8_t bar = 0; struct power_state p; int n = 0;
    CK(f != 0);
    while (f && fscanf(f, "%d %d", &raw, &exp) == 2) { int low = power_bar_from_raw((uint8_t)raw, &bar); n++; if (exp < 0) CK(low == 1); else CK(low == 0 && bar == exp); }
    CK(n == 64);
    power_init(&p, 1); CK(!p.valid && !p.shutdown_req);
    power_tick(&p, 10); power_tick(&p, 10); CK(!p.valid && !p.shutdown_req && !p.low);            /* warm-up: even a low raw value is ignored */
    power_tick(&p, 50); CK(p.valid && !p.low && p.bar == 16 && p.idle_s == 3);
    power_tick(&p, 10); power_tick(&p, 10); CK(p.low && !p.low_conf && !p.shutdown_req && p.bar == 16);
    power_tick(&p, 10); CK(p.low_conf && p.shutdown_req);
    power_tick(&p, 50); CK(!p.low_conf && !p.shutdown_req);
    power_init(&p, 1); for (int i = 0; i < 899; i++) power_tick(&p, 50); CK(!p.autooff_due && !p.shutdown_req);
    power_tick(&p, 50); CK(p.autooff_due && p.shutdown_req); power_activity(&p); CK(!p.autooff_due && !p.shutdown_req && p.idle_s == 0);
    power_init(&p, 0); for (int i = 0; i < 1000; i++) power_tick(&p, 50); CK(!p.autooff_due && !p.shutdown_req);
    printf("R18 power: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
