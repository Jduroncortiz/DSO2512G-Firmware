/* V10-R16: F1C100s USB OTG (Mentor-style MUSB core, device mode) register map and accessors. Offsets are those the STOCK driver uses (S): leaf routines
 * 0x80003F90..0x80004764 and ISR 0x800204A8, base 0x01C13000. Names follow the generic MUSB layout where the stock access pattern matches it.
 * Width matters: stock uses halfword access for the CSR/MAXP/FIFO-address registers and byte access for POWER/INDEX/INTRUSB/FADDR (S). NOT physically validated. */
#ifndef USB_HW_H
#define USB_HW_H
#include <stdint.h>
#define USB_BASE      0x01C13000u
#define USB_FIFO(ep)  (USB_BASE + 4u * (ep))         /* 0x80004754: base + 4*ep (byte/word FIFO port) */
#define USB_POWER     (USB_BASE + 0x40u)             /* b: bit4 HSMODE (read, 0x8000430C), bit5 HSEN (0x80004130), bit6 SOFTCONN (0x80004058), bit7 ISOUPDATE (cleared) */
#define USB_INDEX     (USB_BASE + 0x42u)             /* b: endpoint select for the banked registers below (0x80004708) */
#define USB_VEND0     (USB_BASE + 0x43u)             /* b: 0 = PIO (no DMA) written by 0x80004718 */
#define USB_INTRTX    (USB_BASE + 0x44u)             /* h: TX endpoint interrupt flags; stock clears by writing the bit (0x80004508/0x8000453C) */
#define USB_INTRRX    (USB_BASE + 0x46u)             /* h */
#define USB_INTRTXE   (USB_BASE + 0x48u)             /* h */
#define USB_INTRRXE   (USB_BASE + 0x4Au)             /* h */
#define USB_INTRUSB   (USB_BASE + 0x4Cu)             /* b: 0x01 suspend 0x02 resume 0x04 reset 0x08 SOF 0x10 connect 0x20 disconnect 0x40 SESSREQ 0x80 VBUSERR; stock clears by writing 0xFF (0x80004578) */
#define USB_INTRUSBE  (USB_BASE + 0x50u)             /* b */
#define USB_TXMAXP    (USB_BASE + 0x80u)             /* h (banked by INDEX) */
#define USB_CSR0      (USB_BASE + 0x82u)             /* h EP0 CSR / TX CSR (banked) */
#define USB_RXMAXP    (USB_BASE + 0x84u)             /* h */
#define USB_RXCSR     (USB_BASE + 0x86u)             /* h */
#define USB_COUNT0    (USB_BASE + 0x88u)             /* h RX byte count (EP0 and RX endpoints) 0x8000468C */
#define USB_TXFIFOSZ  (USB_BASE + 0x90u)             /* b: bit4 double-buffer, [3:0] log2(size/8) (0x80003FA8) */
#define USB_TXFIFOADD (USB_BASE + 0x92u)             /* h: address / 8 */
#define USB_RXFIFOSZ  (USB_BASE + 0x94u)             /* b */
#define USB_RXFIFOADD (USB_BASE + 0x96u)             /* h */
#define USB_FADDR     (USB_BASE + 0x98u)             /* b (0x80004394 / 0x800043A4) */
#define USB_ISCR      (USB_BASE + 0x400u)            /* w: PHY/OTG routing (0x80004418..0x800044A4) */
#define USB_PHYCTL    (USB_BASE + 0x410u)            /* w read, byte write: PHY tuning bit-bang (0x80020818) */
/* CSR0 bits (stock writes: 0x40, 0x48, 0x0A, 0x02, 0x20, 0x80, 0x100) */
#define CSR0_RXPKTRDY 0x0001u
#define CSR0_TXPKTRDY 0x0002u
#define CSR0_SENTSTALL 0x0004u
#define CSR0_DATAEND  0x0008u
#define CSR0_SETUPEND 0x0010u
#define CSR0_SENDSTALL 0x0020u
#define CSR0_SVC_RXPKTRDY 0x0040u
#define CSR0_SVC_SETUPEND 0x0080u
#define CSR0_FLUSH    0x0100u
/* TXCSR / RXCSR bits (stock: 0x2048 init, 0x4000 ISO, 0x90 RX init, 0x0D mask in 0x80004328, 0x20 stall) */
#define TXCSR_TXPKTRDY 0x0001u
#define TXCSR_FIFONE   0x0002u
#define TXCSR_SENTSTALL 0x0020u
#define TXCSR_SENDSTALL 0x0010u
#define TXCSR_FLUSH    0x0008u
#define TXCSR_CLRTOG   0x0040u
#define TXCSR_MODE     0x2000u
#define TXCSR_ISO      0x4000u
#define RXCSR_RXPKTRDY 0x0001u
#define RXCSR_SENTSTALL 0x0040u
#define RXCSR_SENDSTALL 0x0020u
#define RXCSR_FLUSH    0x0010u
#define RXCSR_CLRTOG   0x0080u
uint16_t usb_rd16(uint32_t a); void usb_wr16(uint32_t a, uint16_t v);
#endif
