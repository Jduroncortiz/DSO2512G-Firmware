#include "lifecycle.h"
void life_init(struct life *l) { l->state = LIFE_RUN; l->reason = LR_NONE; l->failed_step = 0xFF; l->done_mask = 0; l->last_err = 0; }
unsigned life_shutdown(struct life *l, const struct life_hooks *h, unsigned reason)
{
    if (l->state != LIFE_RUN) return l->state;                         /* one attempt per run: no retry loop that could hide a fault */
    l->reason = (uint8_t)reason;
    if (reason == LR_MANUAL || reason == LR_NONE || reason > LR_MANUAL || !h) { l->state = LIFE_UNSUPPORTED; return l->state; }
    for (unsigned s = 0; s < LS_COUNT; s++) {
        int r;
        if (!h->act[s]) { l->failed_step = (uint8_t)s; l->state = LIFE_UNSUPPORTED; return l->state; }
        r = h->act[s](h->ctx);
        if (r) { l->failed_step = (uint8_t)s; l->last_err = r; l->state = LIFE_FAULT; return l->state; }
        l->done_mask |= (uint8_t)(1u << s);
    }
    l->state = LIFE_DONE;
    return l->state;
}
