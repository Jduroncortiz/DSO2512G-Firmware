/* V2.0.5-III (PCB V10.1.1-III) bindings. Every entry was verified in the stock binary (evidence in comments / maps/symbols_v205.json).
 * Nothing here is shared with V9B4 by assumption; V9B4 was used only to locate the equivalent code, then each item was re-read in V2.0.5. */
#ifndef GEN3_BINDING_H
#define GEN3_BINDING_H
#include <stdint.h>
/* ---- key mailbox (S) ---- 8-byte object at 0x8009E2D8 (initialised-data region, lives for the whole run).
 * byte [5] = pending key event. Producers: key_scan_primary 0x80012764 (stores at 0x80012844/84/D4) and key_scan_secondary 0x8001A1E4
 * (stores 1/0x81 at 0x8001A2A8/D0). Consumer: take_key_event 0x80010DD0 (reads+clears byte[5]; if byte!=0 and sysParm[0x142]!=0 returns 0).
 * Producers only ever store a non-zero event; none clears it. All run in the same main-loop context (no ISR writer found). */
typedef struct Gen3KeyMailbox { uint8_t b0, b1, b2, b3, b4; volatile uint8_t pending; uint8_t b6, b7; } Gen3KeyMailbox;
#ifdef GEN3_HOST_TEST
extern Gen3KeyMailbox g_test_mailbox;
#define GEN3_KEY_MAILBOX (&g_test_mailbox)
#else
#define GEN3_KEY_MAILBOX ((Gen3KeyMailbox *)0x8009E2D8u)

#endif
#define GEN3_SYSPARM_BASE 0x801B1FB8u
/* ---- original ARM-state AAPCS-compatible functions ---- */
extern uint32_t take_key_event(void);                                   /* 0x80010DD0, leaf, clobbers r0-r3 only */
extern void     orig_usb_reset_ack(void);                              /* 0x80004578: writes 0xFF to MUSB reg +0x4C (S); leaf */
extern void     orig_acq_process(void);                                 /* 0x8001747C: acquisition worker, void, called conditionally at 0x8001589C / 0x80015A38 (S) */
extern void     orig_ep0_handler(void);                                 /* 0x800201D8: EP0 setup/status handler called from the ISR at 0x800205C8 (S: read from disassembly) */
extern uint32_t orig_usb_speed(void);                                   /* 0x8000430C: leaf, reads MUSB POWER (0x01C13040) bit4: 3 = high speed, 2 = full speed (S) */
extern int      usb_set_mode(uint32_t mode);                            /* 0x8001FE88: stores mode byte, inits MUSB, registers IRQ 26; mode 1=HID 2=CDC-ACM 3=UVC 4=MSC (S) */
extern int      usb_ep_write(uint32_t ep, const void *buf, uint32_t n); /* 0x80020040: blocking, 0 = ok (S); shares MUSB INDEX register with the ISR */
/* ---- USB state object (S) at 0x8009E590 ---- */
typedef struct Gen3UsbState { volatile uint8_t mode; volatile uint8_t ep0_state; uint8_t b2, b3; volatile uint32_t active; volatile uint32_t w8; } Gen3UsbState;
#ifdef GEN3_HOST_TEST
extern uint32_t g_t_maxp; extern Gen3UsbState g_t_usb; extern uint8_t g_t_index; extern uint16_t g_t_csr; extern uint32_t g_t_intc;
#define GEN3_USB_STATE (&g_t_usb)
#define GEN3_USB_EP1_MAXP g_t_maxp
#else
#define GEN3_USB_STATE ((Gen3UsbState *)0x8009E590u)
/* per-endpoint max packet table at 0x8009E5B0 (+4*ep): ISR sets 0x200 after HS negotiation (0x80020668) or 0x40 for FS (0x800205BC); read by usb_ep_write (S) */
#define GEN3_USB_EP1_MAXP (*(volatile uint32_t *)0x8009E5B4u)
#endif   /* active != 0 after bus reset/resume, 0 after suspend/disconnect (ISR 0x800204A8) */
/* ---- hardware (S from stock accessors 0x800044F8/0x80004708/0x800042xx and the ISR) ---- */
#ifdef GEN3_HOST_TEST
#define GEN3_MUSB_INDEX   g_t_index
#define GEN3_MUSB_CSR_EP1 g_t_csr
#define GEN3_INTC_EN0     g_t_intc
#else
#define GEN3_MUSB_INDEX   (*(volatile uint8_t  *)(0x01C13000u + 0x42u))
#define GEN3_MUSB_CSR_EP1 (*(volatile uint16_t *)(0x01C13000u + 0x82u))  /* with INDEX==1: bit0 = TXPKTRDY */
#define GEN3_INTC_EN0     (*(volatile uint32_t *)0x01C20420u)            /* INTC enable reg 0 (+0x20 from 0x01C20400); bit 26 = USB IRQ (irq_register(1,0x1A) in 0x8001FF24) */
#endif
/* ---- RAM descriptor copies (S: bytes read from the decompressed RW image; endpoints used as listed in gen3_usb.c) ---- */
#ifdef GEN3_HOST_TEST
extern uint8_t g_t_desc[0x430];
#define GEN3_DESC_PTR(a) (g_t_desc + ((a) - 0x8009E400u))
#else
#define GEN3_DESC_PTR(a) ((volatile uint8_t *)(a))
#endif
/* ---- stock acquisition buffers (S: addresses are the destinations passed to 0x8000F7DC at 0x800176A0 / 0x800178B8) ----
 * Buffer 0 receives the first read (flag 0), buffer 1 the second read (flag 1, only when settings[2]==1 && settings word [0x78]!=0).
 * Per-channel point count = word at 0x8009E360 (= struct 0x8009E350 +0x10, stored at 0x80017634). Max 3000 (see acq_plan.h).
 * Samples are the raw bytes of the FPGA burst read; the physical channel behind each buffer is NOT established. */
#ifdef GEN3_HOST_TEST
extern uint8_t g_t_acq0[4096], g_t_acq1[4096]; extern uint32_t g_t_acq_count;
#define GEN3_ACQ_BUF0 ((volatile const uint8_t *)g_t_acq0)
#define GEN3_ACQ_BUF1 ((volatile const uint8_t *)g_t_acq1)
#define GEN3_ACQ_COUNT g_t_acq_count
#else
#define GEN3_ACQ_BUF0 ((volatile const uint8_t *)0x801EDB80u)
#define GEN3_ACQ_BUF1 ((volatile const uint8_t *)0x801EF6D8u)
#define GEN3_ACQ_COUNT (*(volatile uint32_t *)0x8009E360u)
#endif
#define GEN3_SET_WINDOW_LO 0xE0u  /* halfword */
#define GEN3_SET_WINDOW_HI 0xE2u  /* halfword */
#define GEN3_SET_ACQ_MODE  0xEFu  /* byte; ==1: worker does not read the FPGA (300-point path) */
#define GEN3_SET_B_READ    0x78u  /* word; nonzero (with settings[2]==1) => second read is issued */
#define GEN3_IRQ_USB_BIT  (1u << 26)
#define GEN3_USB_RX_BUF   0x801F21C8u    /* stock OUT-endpoint staging buffer passed to the mode handler (ISR 0x80020624, r10) */
/* Display-waveform buffers (S, V2.0.5-III): settings/sysParm base 0x801B1FB8. Block A at +0x608, block B at +0xABE (0x4B6 bytes apart); each block has a
 * 6-byte prefix and two 0x12C-byte arrays (+0x06, +0x132). Computed by 0x80022278 (A always, B only when settings[2]==1) from the raw capture;
 * read by the draw code. Same structure as V9B4 blocks 0x801A1D98/0x801A224E (different base, different layout of the surrounding struct). */
#define GEN3_WAVE_COLS 0x12Cu
#ifdef GEN3_HOST_TEST
extern uint8_t g_t_settings[0xE00];
#define GEN3_SETTINGS ((volatile uint8_t *)g_t_settings)
#else
#define GEN3_SETTINGS ((volatile uint8_t *)0x801B1FB8u)
#endif
#define GEN3_WAVE_A1_OFF 0x60Eu
#define GEN3_WAVE_A2_OFF 0x73Au
#define GEN3_WAVE_B1_OFF 0xAC4u
#define GEN3_WAVE_B2_OFF 0xBF0u
#define GEN3_SET_USBFLAG 0x134u   /* byte; stock USB screen stores 1 (0x8001FD90, 0x8000E668); readers 0x8001A2E4/0x8001B70C/0x8001C3EC; restored on non-modal exit */
#define GEN3_SET_RUNSTATE 0x00u   /* 0 stop, 1 run, 2 single armed (S, SINGLE investigation) */
#define GEN3_SET_CHB_ENABLE 0x02u /* ==1 gates block B in 0x80022278 and the 2nd channel pair (S) */
#endif
