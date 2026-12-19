#include "gen3_usb.h"
void gen3_cmd_service(void);
void gen3_service(void) { gen3_usb_service(); gen3_cmd_service(); }
/* Replaces `bl take_key_event` inside the stock USB-screen loop (0x8001FDFC). That loop never reaches the main-loop hook, so it services the
 * transport here; it uses the ORIGINAL consumer (the loop discards the result, so queued injected keys must not be spent here). */
extern uint32_t take_key_event(void);
#include "gen3_cmd.h"
uint32_t gen3_take_key_usbscreen(void) { uint32_t k; gen3_wav3_modal(); gen3_service(); k = take_key_event(); gen3_usb_screen_key(k); return k; }
