#include "pwrkey.h"
void pk_step(struct pk_state *st, const struct pk_in *in, struct pk_out *out)
{
    out->beep = 0; out->shutdown_seq = 0; out->ext_call = 0;
    if (!in->tick) return;
    switch (st->state) {
    case 0: if (in->pe11_a) { st->cnt = 0; st->state = 1; } return;
    case 1:
        st->cnt = (uint8_t)(st->cnt + 1u);
        if (!in->pe11_a) {                                   /* released */
            if (st->cnt >= 0x1Eu || in->other_key) { st->state = 2; return; }
            st->state = 2; st->event = 1; out->beep = 0x32; st->cnt = 0; return;     /* short press, no other key */
        }
        if (in->other_key) { st->state = 3; return; }       /* another key while held: wait for release */
        if (st->cnt <= 0x5Au) return;                       /* still counting (stock: bls) */
        st->state = 3; st->event = 0x81; out->beep = 0x50; st->cnt = 0; out->shutdown_seq = 1; if (in->s134 == 0) out->ext_call = 1; return;
    case 2: st->cnt = (uint8_t)(st->cnt + 1u); if (st->cnt <= 2u) return; st->state = 0; return;
    case 3: if (in->pe11_a) return; st->state = 0; return;
    default: return;
    }
}
