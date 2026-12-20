#include "nvm_cal.h"
#include "frontend.h"
int nvm_cal_load(uint8_t *cal, const uint8_t *rec)
{
    for (unsigned i = 0; i < 0x7Eu; i++) cal[i] = rec[i];
    for (unsigned i = 0; i < 8; i++) { cal[0x80 + 2 * i] = rec[0x7E + 2 * i]; cal[0x81 + 2 * i] = rec[0x7F + 2 * i]; }
    uint32_t g = (uint32_t)cal[0x80] | (uint32_t)cal[0x81] << 8 | (uint32_t)cal[0x82] << 16 | (uint32_t)cal[0x83] << 24;
    if (g - 0x1F4u <= 0x3E8u) return NVM_CAL_RECORD_UNVERIFIED;
    uint8_t keep0 = cal[0x7E], keep1 = cal[0x7F];
    fe_cal_defaults(cal); cal[0x7E] = keep0; cal[0x7F] = keep1;
    return NVM_CAL_DEFAULT_INVALID;
}
