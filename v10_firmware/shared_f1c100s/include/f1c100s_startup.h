/* Shared startup / clock / DRAM interface (declarations only; no implementation yet).
 * Upstream evidence: skysurf DSO_V914_offline_R04 (static analysis of eGON.BT0 DRAM/clock path). No third-party code is included here.
 * Distinctions kept explicit:
 *  - boot0 entry: DRAM + clocks are already initialised by stock boot0 before the app runs -> startup_init_boot0() must NOT touch them.
 *  - FEL entry: independent startup must initialise clocks and DRAM itself (future driver); success is mandatory.
 *  - nominal memory size (what a board config says) vs detected capacity (what a probe measured) are separate fields.
 *  - clock values are tagged INFERRED (from literals) or MEASURED (from a counter/timer measurement).
 */
#ifndef F1C100S_STARTUP_H
#define F1C100S_STARTUP_H
#include <stdint.h>
typedef enum { STARTUP_OK = 0, STARTUP_ERR_CLOCK = -1, STARTUP_ERR_DRAM_INIT = -2, STARTUP_ERR_DRAM_PROBE = -3, STARTUP_ERR_DRAM_MISMATCH = -4 } startup_status_t;
typedef enum { FREQ_UNKNOWN = 0, FREQ_INFERRED = 1, FREQ_MEASURED = 2 } freq_source_t;
typedef struct { uint32_t hz; freq_source_t source; } clock_value_t;
typedef struct {
  uint32_t nominal_bytes;     /* from board config; NOT evidence of presence */
  uint32_t detected_bytes;    /* 0 until a probe has run and succeeded */
  uint8_t  detected_valid;
} dram_info_t;
/* Board configuration (board code supplies it; processor layer consumes it). */
typedef struct { clock_value_t cpu_target; uint32_t dram_nominal_bytes; } startup_board_cfg_t;
/* Stock boot0 entry: only record state (stacks, interrupts, optional memory-size sanity check). */
startup_status_t startup_init_boot0(const startup_board_cfg_t *cfg, dram_info_t *out);
/* FEL entry: must program clocks/DRAM; any failure returns an error and the caller MUST halt (startup_fatal), never continue. */
startup_status_t startup_init_fel(const startup_board_cfg_t *cfg, dram_info_t *out);
/* Terminal handler: masks interrupts and parks the core; board may override to show a code. */
void startup_fatal(startup_status_t why) __attribute__((noreturn));
#endif
