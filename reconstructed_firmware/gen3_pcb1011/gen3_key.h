#ifndef GEN3_KEY_H
#define GEN3_KEY_H
#include <stdint.h>
/* Remote keys use the PHYSICAL key space produced by the front-panel scanners: matrix codes 1..17 (V10 scan 0x80012698 gives 2..17, direct keys
 * 0x8000979C give 1..2), delivered to the UI as mailbox byte 0x80|code (|0x40 when the PE11 modifier input is active, seed note for 0x80012764).
 * Arbitrary mailbox bytes can NOT be injected. Which codes are allowed is a build-time mask (bit n = code n). DEFAULT = 0: remote keys are
 * disabled until the key map (in particular the signal-generator key(s)) has been established from the UI handlers; build with
 * -DGEN3_KEY_ALLOW_MASK=0x...  to opt in. */
#define GEN3_KEY_CODE_MIN 1u
#define GEN3_KEY_CODE_MAX 17u
#ifndef GEN3_KEY_ALLOW_MASK
#define GEN3_KEY_ALLOW_MASK 0u
#endif
#define GEN3_KEY_QUEUE_LEN 32u
typedef enum { GEN3_KEY_OK = 0, GEN3_KEY_BAD_CODE = 1, GEN3_KEY_FULL = 2, GEN3_KEY_DENIED = 3 } Gen3KeyResult;
Gen3KeyResult gen3_key_inject(uint32_t code, int shift);   /* queue physical key `code` (1..17); shift = PE11 modifier flag */
void gen3_key_clear(void);                       /* drop all queued keys (new USB connection) */
uint32_t gen3_take_key(void);                   /* replaces `bl take_key_event` at the three UI-loop call sites */
uint32_t gen3_key_queued(void);
#endif
