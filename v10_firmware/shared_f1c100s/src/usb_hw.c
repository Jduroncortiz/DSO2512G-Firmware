#include "usb_hw.h"
#ifndef F1C_HOST_TEST
uint16_t usb_rd16(uint32_t a) { return *(volatile uint16_t *)(uintptr_t)a; }
void usb_wr16(uint32_t a, uint16_t v) { *(volatile uint16_t *)(uintptr_t)a = v; }
#endif
