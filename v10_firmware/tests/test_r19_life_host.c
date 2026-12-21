/* R19: shutdown ordering and refusal rules (hook level only; no hardware, no latch). */
#include <stdio.h>
#include "lifecycle.h"
static int fails, checks, order[16], n, failat = -1;
#define CK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
static int act(int s) { order[n++] = s; return s == failat ? -7 : 0; }
static int a0(void *c) { (void)c; return act(0); } static int a1(void *c) { (void)c; return act(1); } static int a2(void *c) { (void)c; return act(2); }
static int a3(void *c) { (void)c; return act(3); } static int a4(void *c) { (void)c; return act(4); } static int a5(void *c) { (void)c; return act(5); }
int main(void)
{
    struct life l; struct life_hooks h = { { a0, a1, a2, a3, a4, a5 }, 0 };
    life_init(&l); CK(l.state == LIFE_RUN);
    n = 0; CK(life_shutdown(&l, &h, LR_AUTO_OFF) == LIFE_DONE && n == 6); for (int i = 0; i < 6; i++) CK(order[i] == i); CK(l.done_mask == 0x3F);
    n = 0; CK(life_shutdown(&l, &h, LR_AUTO_OFF) == LIFE_DONE && n == 0);                          /* no second run */
    life_init(&l); n = 0; failat = 2; CK(life_shutdown(&l, &h, LR_LOW_BATTERY) == LIFE_FAULT && n == 3 && l.failed_step == 2 && l.last_err == -7 && !(l.done_mask & 0x20)); failat = -1;
    life_init(&l); n = 0; CK(life_shutdown(&l, &h, LR_MANUAL) == LIFE_UNSUPPORTED && n == 0);
    life_init(&l); n = 0; CK(life_shutdown(&l, &h, LR_NONE) == LIFE_UNSUPPORTED && n == 0);
    life_init(&l); n = 0; h.act[LS_LATCH] = 0; CK(life_shutdown(&l, &h, LR_AUTO_OFF) == LIFE_UNSUPPORTED && n == 5 && l.failed_step == LS_LATCH && !(l.done_mask & 0x20));
    life_init(&l); n = 0; h.act[LS_LATCH] = a5; h.act[LS_USB_OFF] = 0; CK(life_shutdown(&l, &h, LR_AUTO_OFF) == LIFE_UNSUPPORTED && n == 2);
    life_init(&l); CK(life_shutdown(&l, 0, LR_AUTO_OFF) == LIFE_UNSUPPORTED);
    printf("R19 lifecycle: %d checks, %d failures\n", checks, fails); return fails != 0;
}
