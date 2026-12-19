/* V2.0.5-III bindings — addresses verified in the stock binary (reconstructed_firmware/gen3_pcb1011/binding.h, maps/symbols_v205.json). */
take_key_event = 0x80010DD0;   /* ARM, leaf */
usb_set_mode   = 0x8001FE88;   /* ARM, AAPCS-compatible (push {r4-r6,lr}) */
usb_ep_write   = 0x80020040;   /* ARM, blocking ep write */
orig_80019E7C  = 0x80019E7C;   /* original callee replaced by the main-loop hook; ARM */
orig_acq_process = 0x8001747C;   /* ARM: acquisition processing worker (called conditionally from two main-loop sites) */
orig_ep0_handler = 0x800201D8;   /* ARM: EP0 handler, called from the ISR */
orig_usb_speed = 0x8000430C;   /* ARM leaf: MUSB POWER bit4 -> 3 (HS) / 2 (FS) */
orig_usb_reset_ack = 0x80004578;   /* ARM leaf: writes 0xFF to MUSB +0x4C */
orig_usb_screen = 0x8001FD7C;   /* ARM: stock modal USB screen function (entered by tail branch at 0x80018D7C, no return in stock) */
orig_usb_screen_loop = 0x8001FDF0;   /* ARM: its polling loop head */
