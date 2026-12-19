/* Partial reconstruction of the 0x158-byte settings struct ("sysParm") — ONLY fields verified by the SINGLE investigation.
 * Base: V1.3.0C/MOD V9.x 0x8019D7A8; V2.0.5-III 0x801B1FB8. Layouts must NOT be assumed equal across generations:
 * the offsets below were checked in BOTH binaries (same offsets, different base). Everything else is left as padding. */
#include <stdint.h>
typedef enum { ACQ_STOPPED = 0, ACQ_RUNNING = 1, ACQ_SINGLE_ARMED = 2 } AcqRunState;  /* names: ours. 0/1 toggled by RUN/STOP code; 2 written by SINGLE entry; 2->0 on trigger completion (verified writes) */
typedef struct { uint32_t lo, hi; } Pair64;   /* two words; accessed with ldrd/strd (ARM needs 8-byte alignment: offsets are multiples of 8) */
typedef struct SysParmAcqView {
    uint8_t  run_state;            /* +0x00 AcqRunState */
    uint8_t  _u01[0x57];
    Pair64   live_pair_a;          /* +0x58 'vertical-offset reference' of channel block A (meaning I; name neutral) */
    uint8_t  _u60[0x20];
    Pair64   latched_pair_a;       /* +0x80 snapshot of live_pair_a taken at STOP and (V2.0.5 only) at SINGLE entry */
    uint32_t zero_flag_a;          /* +0x88 cleared at SINGLE entry/stop (both versions) */
    uint8_t  _u8c[0x0C];
    Pair64   live_pair_b;          /* +0x98 channel block B counterpart (+0x40 from A) */
    uint8_t  _ua0[0x20];
    Pair64   latched_pair_b;       /* +0xC0 */
    uint32_t zero_flag_b;          /* +0xC8 */
} SysParmAcqView;                  /* only offsets used; total struct is 0x158 B (separate evidence) */
_Static_assert(__builtin_offsetof(SysParmAcqView, live_pair_a)==0x58, "off");
_Static_assert(__builtin_offsetof(SysParmAcqView, latched_pair_a)==0x80, "off");
_Static_assert(__builtin_offsetof(SysParmAcqView, live_pair_b)==0x98, "off");
_Static_assert(__builtin_offsetof(SysParmAcqView, latched_pair_b)==0xC0, "off");
_Static_assert(__builtin_offsetof(SysParmAcqView, zero_flag_b)==0xC8, "off");
