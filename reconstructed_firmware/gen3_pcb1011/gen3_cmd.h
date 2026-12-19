#ifndef GEN3_CMD_H
#define GEN3_CMD_H
#include <stdint.h>
#define GEN3_REPLY_MAX 96u
void gen3_cmd_service(void);
void gen3_reply(const char *s);
int  gen3_reply_busy(void);
int  gen3_parse_u32(const char *s, uint32_t *out);
/* gen3_wave.c */
int  gen3_wave_command(const char *cmd, const char *arg1, const char *arg2);   /* returns 1 if handled */
void gen3_wave_pump(void);
int  gen3_wave_busy(void);
void gen3_wave_reset(void);
/* gen3_wav3.c (R7) */
int  gen3_wav3_command(const char *cmd, const char *arg1, const char *arg2);   /* returns 1 if handled */
void gen3_wav3_pump(void);
int  gen3_wav3_busy(void);
void gen3_wav3_reset(void);
void gen3_wav3_modal(void);          /* stock modal USB screen is servicing us: acquisition is stopped, snapshot no longer current */
void gen3_acq_refresh(void);         /* hook for the two `bleq 0x8001747C` call sites */
uint32_t gen3_wav3_refresh_seq(void); uint32_t gen3_wav3_export_seq(void);
#endif
