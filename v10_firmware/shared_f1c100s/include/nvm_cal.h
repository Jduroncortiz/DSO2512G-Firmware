/* V10-R13: instrument calibration record, stock loader 0x8001AEE8 (S; literal pool 0x8001B020 = flash 0x2B1000). Pure function on a 142-byte record.
 * Record layout (stock copy, S): rec[0x00..0x6F] -> cal[0x00..0x6F] = two tables of 14 signed 32-bit offsets (CH-A at 0x00, CH-B at 0x38; one entry per
 * volts/div index, units: micro-volts at the offset-DAC output, full scale 3,300,000, i.e. 990000 = 0.99 V bias, I); rec[0x70..0x7D] -> cal[0x70..0x7D]
 * (14 signed bytes; only cal[0x78] is read, as the reg-0x1A value, S); rec[0x7E..0x8D] = 8 halfwords stored to cal[0x80..0x8F]: four 32-bit gain words (per-mille,
 * 1000 = x1.000) at cal[0x80],[0x84],[0x88],[0x8C] (positive/negative gain of each channel, used by stock 0x80008910/0x80009368 as x/1000, S); cal[0x7E..0x7F] untouched.
 * ONLY validation (S): cal word 0x80 must be in 500..1500; otherwise ALL tables are replaced by the stock defaults. There is NO checksum and no other check, so a
 * record that passes is "plausible, unverified", never "verified". The stock save routine 0x8001B708/0x8001B788 (writes this block) is not reproduced. */
#ifndef V10_NVM_CAL_H
#define V10_NVM_CAL_H
#include <stdint.h>
#define NVM_CAL_FLASH 0x2B1000u
#define NVM_CAL_REC   0x8Eu
enum nvm_cal_state { NVM_CAL_UNREAD = 0, NVM_CAL_DEFAULT_INVALID, NVM_CAL_DEFAULT_SETTINGS, NVM_CAL_RECORD_UNVERIFIED, NVM_CAL_READ_ERROR };
/* cal: 0x90 bytes (in/out; keeps bytes 0x7E,0x7F). Returns NVM_CAL_RECORD_UNVERIFIED when the record passed the single stock range check, else the defaults were installed. */
int nvm_cal_load(uint8_t *cal, const uint8_t *rec);
#endif
