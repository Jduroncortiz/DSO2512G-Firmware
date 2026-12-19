/* Generation III remote-key injection.
 * Ordering rule (verified against producers/consumer, see binding.h): both key producers run BEFORE take_key_event in the same loop
 * iteration and only store non-zero events. So the only race-free place to deposit an injected event is immediately before the consumer
 * call, after both producers have run. gen3_take_key() is substituted for `bl take_key_event` at the three call sites
 * (0x8000E72C, 0x800157B0, 0x8001FDFC): if the mailbox is empty it deposits the oldest queued key, then calls the ORIGINAL consumer,
 * which clears the mailbox and applies its own sysParm[0x142] rule. A physical event already pending always wins and the injected key
 * simply stays queued for the next iteration (never overwritten, never lost). Same context as the producers; no interrupt access. */
#include "binding.h"
#include "gen3_key.h"
#ifdef GEN3_HOST_TEST
extern uint32_t take_key_event_model(void);
#define ORIG_TAKE take_key_event_model
#else
#define ORIG_TAKE take_key_event
#endif
static uint8_t q[GEN3_KEY_QUEUE_LEN]; static volatile uint32_t qh, qt;     /* qh=write, qt=read (free-running, power-of-two length) */
uint32_t gen3_key_queued(void) { return qh - qt; }
void gen3_key_clear(void) { qt = qh; }
Gen3KeyResult gen3_key_inject(uint32_t code, int shift)
{
    if (code < GEN3_KEY_CODE_MIN || code > GEN3_KEY_CODE_MAX) return GEN3_KEY_BAD_CODE;
    if (!((GEN3_KEY_ALLOW_MASK >> code) & 1u)) return GEN3_KEY_DENIED;
    if (qh - qt >= GEN3_KEY_QUEUE_LEN) return GEN3_KEY_FULL;
    q[qh % GEN3_KEY_QUEUE_LEN] = (uint8_t)(0x80u | code | (shift ? 0x40u : 0u)); qh++;
    return GEN3_KEY_OK;
}
uint32_t gen3_take_key(void)
{
    if (GEN3_KEY_MAILBOX->pending == 0 && qh != qt) { GEN3_KEY_MAILBOX->pending = q[qt % GEN3_KEY_QUEUE_LEN]; qt++; }
    return ORIG_TAKE();
}
