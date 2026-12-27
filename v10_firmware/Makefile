# V10 minimal firmware + shared F1C100s layer. Toolchain selection: see ../toolchain.mk (TOOLCHAIN=gcc|clang, CC/LD/OBJCOPY/OBJDUMP/SIZE/NM independent).
include ../toolchain.mk
.DEFAULT_GOAL := all
SH := shared_f1c100s
BD := boards/v10_pcb1011
CFLAGS := -mcpu=arm926ej-s -marm -mfloat-abi=soft -ffreestanding -fno-builtin -fno-common -ffunction-sections -fdata-sections -fno-stack-protector -fstack-usage -Os -Wall -Wextra -Werror -I$(SH)/include -I$(BD)
OUT ?= out
# R25: separately identified diagnostic build:  make OUT=out/diag EXTRA_CFLAGS=-DV10_DIAG all undef-app   (same sources; adds verbose UART2 traces, never changes control flow)
CFLAGS += $(EXTRA_CFLAGS)
# Dependency tracking (Stage 5): the compiler writes one .d file per object listing every header it actually read (-MMD: user headers only; -MP: phony header targets so a
# deleted header cannot break the build). The .d files are included at the end of this file. Objects also depend on $(OUT)/.build_flags, so a change of compiler, CFLAGS or
# EXTRA_CFLAGS (e.g. Standard vs -DV10_DIAG) rebuilds everything in that OUT directory instead of silently reusing stale objects. DEPFLAGS does not change generated code.
DEPFLAGS := -MMD -MP
# Stock-derived LCD init table (NOT shipped in the public archive): generated locally from YOUR compatible stock body, e.g.
#   make STOCK_BODY=/path/stock_body.bin      (or provide your own file: make LCD_INIT_SEQ=/path/lcd_init_seq.c)
STOCK_BODY ?=
LCD_INIT_SEQ ?= stock_derived/generated/lcd_init_seq.c
GEN_ROM ?= stock_derived/generated/gen_rom_table.c   # optional (R18): generator table type 6; built only when STOCK_BODY is given, never distributed
SRCS := $(SH)/src/f1c100s_pio.c $(SH)/src/f1c100s_timer.c $(SH)/src/lcd_ctrl.c $(LCD_INIT_SEQ) $(SH)/src/f1c100s_pwm.c $(SH)/src/f1c100s_uart.c $(SH)/src/f1c100s_spi.c $(SH)/src/fpga_sample.c $(SH)/src/acq_plan.c $(SH)/src/gfx.c $(SH)/src/aeabi_div.c $(BD)/board_lcd.c $(BD)/board_panel.c $(BD)/board_fpga.c targets/lcd_bringup/main.c
OBJS := $(patsubst %.c,$(OUT)/%.o,$(SRCS)) $(OUT)/start.o
all: lcd_bringup v10_app
# R23: fast-timebase sinc table B (stock-derived, generated locally, never distributed). Without it table-B timebases fail closed (weak symbol).
INTERP_TAB ?= stock_derived/generated/interp_tab_b.c
ifneq ($(STOCK_BODY),)
$(INTERP_TAB): $(STOCK_BODY) tools/extract_interp_tab.py
	python3 -I tools/extract_interp_tab.py $(STOCK_BODY) $@
INTERP_OBJ := $(INTERP_TAB)
else
INTERP_OBJ :=
endif
ifneq ($(STOCK_BODY),)
$(GEN_ROM): $(STOCK_BODY) tools/extract_gen_rom.py
	python3 -I tools/extract_gen_rom.py $(STOCK_BODY) $@
GEN_ROM_OBJ := $(GEN_ROM)
else
GEN_ROM_OBJ :=
endif
ifneq ($(STOCK_BODY),)
$(LCD_INIT_SEQ): $(STOCK_BODY) tools/extract_lcd_init.py
	python3 -I tools/extract_lcd_init.py $(STOCK_BODY) --c -o $@
else
$(LCD_INIT_SEQ):
	@echo 'ERROR: $(LCD_INIT_SEQ) is missing. Track A needs the stock-derived LCD init table, which is not distributed.'; \
	 echo '       Generate it from your own compatible V2.0.5-III application body:  make STOCK_BODY=/path/to/stock_body.bin'; \
	 echo '       (see stock_derived/README.md and ../COMPATIBILITY.md)'; false
endif
FORCE:
$(OUT)/.build_flags: FORCE
	@mkdir -p $(OUT)
	@printf '%s\n' '$(CC) $(CFLAGS)' | cmp -s - $@ || printf '%s\n' '$(CC) $(CFLAGS)' > $@
$(OUT)/%.o: %.c $(OUT)/.build_flags
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@
$(OUT)/start.o: targets/lcd_bringup/start.S $(OUT)/.build_flags
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@
# EXPERIMENTAL, NOT physically validated, not a flash image (no .EXE/EXEC header is produced)
lcd_bringup: $(OBJS) targets/lcd_bringup/lcd_bringup.ld
	$(LD) $(LDCOMMON) -T targets/lcd_bringup/lcd_bringup.ld -Map=$(OUT)/lcd_bringup.map $(OBJS) -o $(OUT)/lcd_bringup.elf
	$(SIZE) $(OUT)/lcd_bringup.elf; $(OBJCOPY) -O binary $(OUT)/lcd_bringup.elf $(OUT)/lcd_bringup.bin; $(OBJDUMP) -d $(OUT)/lcd_bringup.elf > $(OUT)/lcd_bringup.dis
undef: lcd_bringup
	@$(NM) -u $(OUT)/lcd_bringup.elf | tee $(OUT)/undefined.txt; test ! -s $(OUT)/undefined.txt && echo 'no undefined symbols'
hosttest: $(LCD_INIT_SEQ)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -DF1C_HOST_TEST -I$(SH)/include -I$(BD) tests/test_v10_host.c $(SH)/src/*.c $(LCD_INIT_SEQ) $(BD)/*.c -o $(OUT)/test_v10_host 2>&1 && $(OUT)/test_v10_host
clean:
	rm -rf $(OUT)
hosttest-r5: $(LCD_INIT_SEQ)
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -DF1C_HOST_TEST -I$(SH)/include -I$(BD) tests/test_r5_host.c $(SH)/src/f1c100s_pio.c $(SH)/src/f1c100s_timer.c $(SH)/src/f1c100s_spi.c $(SH)/src/f1c100s_uart.c $(SH)/src/f1c100s_pwm.c $(SH)/src/fpga_sample.c $(SH)/src/acq_plan.c $(SH)/src/gfx.c $(SH)/src/lcd_ctrl.c $(LCD_INIT_SEQ) $(SH)/src/aeabi_div.c $(BD)/board_fpga.c -o $(OUT)/test_r5_host && $(OUT)/test_r5_host

# ---- R9 native application (EXPERIMENTAL, NOT physically validated; no flash image) ----
APP_SRCS := $(SH)/src/nor_ro.c $(SH)/src/keypad.c $(SH)/src/ctl_keys.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c $(SH)/src/f1c100s_pio.c $(SH)/src/f1c100s_timer.c $(SH)/src/lcd_ctrl.c $(LCD_INIT_SEQ) $(SH)/src/f1c100s_pwm.c $(SH)/src/f1c100s_uart.c $(SH)/src/f1c100s_spi.c $(SH)/src/fpga_sample.c $(SH)/src/acq_plan.c $(SH)/src/acq_ctrl.c $(SH)/src/acq_session.c $(SH)/src/acq_settings.c $(SH)/src/acq_derive.c $(SH)/src/acq_timebase.c $(SH)/src/acq_trig.c $(SH)/src/frontend.c $(SH)/src/nvm_cal.c $(SH)/src/wf.c $(SH)/src/meas_acc.c $(SH)/src/meas_stock.c $(SH)/src/gfx.c $(SH)/src/aeabi_div.c $(SH)/src/usb_hw.c $(SH)/src/usb_dev.c $(SH)/src/usb_musb.c $(SH)/src/usb_cdc.c $(SH)/src/dso_snap.c $(SH)/src/dso_proto.c $(BD)/board_lcd.c $(BD)/board_panel.c $(BD)/board_fpga.c targets/v10_app/app.c targets/v10_app/app_dsp.c $(SH)/src/dsp.c targets/v10_app/app_gen.c $(SH)/src/gen.c $(SH)/src/platform.c $(SH)/src/lifecycle.c $(SH)/src/zoom_auto.c $(SH)/src/auto_setup.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_OBJ) $(GEN_ROM_OBJ) $(SH)/src/power.c targets/v10_app/app_usb.c targets/v10_app/app_view.c targets/v10_app/main.c
APP_OBJS := $(patsubst %.c,$(OUT)/%.o,$(APP_SRCS)) $(OUT)/app_start.o
$(OUT)/app_start.o: targets/v10_app/start.S $(OUT)/.build_flags
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@
# header / generated-source dependencies recorded by the compiler (first build: files do not exist yet, hence -include)
-include $(OBJS:.o=.d) $(APP_OBJS:.o=.d)
LIBGCC := $(shell $(CC) -mcpu=arm926ej-s -marm -mfloat-abi=soft -print-libgcc-file-name)   # GCC runtime (soft-float IEEE helpers used by acq_derive.c); linked only into v10_app
v10_app: $(APP_OBJS) targets/v10_app/v10_app.ld
	$(LD) $(LDCOMMON) -T targets/v10_app/v10_app.ld -Map=$(OUT)/v10_app.map $(APP_OBJS) $(LIBGCC) -o $(OUT)/v10_app.elf
	$(SIZE) $(OUT)/v10_app.elf; $(OBJCOPY) -O binary $(OUT)/v10_app.elf $(OUT)/v10_app.bin; $(OBJDUMP) -d $(OUT)/v10_app.elf > $(OUT)/v10_app.dis
undef-app: v10_app
	@$(NM) -u $(OUT)/v10_app.elf | tee $(OUT)/undefined_app.txt; test ! -s $(OUT)/undefined_app.txt && echo 'no undefined symbols'
hosttest-r12:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r12_host.c $(SH)/src/frontend.c $(SH)/src/nvm_cal.c -o $(OUT)/test_r12_host && $(OUT)/test_r12_host
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r12_trig_host.c $(SH)/src/acq_trig.c $(SH)/src/acq_ctrl.c $(SH)/src/acq_settings.c $(SH)/src/acq_derive.c $(SH)/src/acq_timebase.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c $(SH)/src/aeabi_div.c -o $(OUT)/test_r12_trig_host && $(OUT)/test_r12_trig_host
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include -I$(BD) -Itargets/v10_app tests/test_r12_app_host.c targets/v10_app/app.c targets/v10_app/app_dsp.c $(SH)/src/dsp.c targets/v10_app/app_gen.c $(SH)/src/gen.c $(SH)/src/power.c $(SH)/src/acq_session.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c $(SH)/src/meas_acc.c $(SH)/src/meas_stock.c $(SH)/src/acq_settings.c $(SH)/src/acq_derive.c $(SH)/src/acq_timebase.c $(SH)/src/acq_trig.c $(SH)/src/auto_setup.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_OBJ) $(SH)/src/zoom_auto.c $(SH)/src/frontend.c $(SH)/src/keypad.c $(SH)/src/ctl_keys.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c $(SH)/src/nvm_cal.c $(SH)/src/wf.c $(SH)/src/acq_ctrl.c $(SH)/src/aeabi_div.c -o $(OUT)/test_r12_app_host && $(OUT)/test_r12_app_host

hosttest-r13:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -DF1C_HOST_TEST -I$(SH)/include tests/test_r13_nvm_host.c $(SH)/src/nor_ro.c $(SH)/src/keypad.c $(SH)/src/ctl_keys.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c $(SH)/src/frontend.c $(SH)/src/nvm_cal.c $(SH)/src/f1c100s_spi.c $(SH)/src/f1c100s_pio.c -o $(OUT)/test_r13_nvm_host && $(OUT)/test_r13_nvm_host

hosttest-r14key:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r14_key_host.c $(SH)/src/keypad.c $(SH)/src/frontend.c -o $(OUT)/test_r14_key_host && $(OUT)/test_r14_key_host

hosttest-r15key:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r15_mainkey_host.c $(SH)/src/ctl_keys.c -o $(OUT)/test_r15_mainkey_host && $(OUT)/test_r15_mainkey_host

hosttest-r15meas:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r15_meas_host.c $(SH)/src/meas_stock.c -lm -o $(OUT)/test_r15_meas_host && $(OUT)/test_r15_meas_host

hosttest-r14meas:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r14_meas_host.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c -lm -o $(OUT)/test_r14_meas_host && $(OUT)/test_r14_meas_host

hosttest-r13wf:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r13_wf_host.c $(SH)/src/wf.c $(SH)/src/acq_ctrl.c -o $(OUT)/test_r13_wf_host && $(OUT)/test_r13_wf_host

hosttest-r21-roll:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r21_roll_host.c $(SH)/src/acq_session.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c $(SH)/src/acq_ctrl.c $(SH)/src/aeabi_div.c -o $(OUT)/test_r21_roll_host && $(OUT)/test_r21_roll_host

hosttest-r21-app:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -DF1C_HOST_TEST -I$(SH)/include -I$(BD) -Itargets/v10_app tests/test_r21_app_host.c targets/v10_app/app.c targets/v10_app/app_dsp.c $(SH)/src/dsp.c targets/v10_app/app_gen.c $(SH)/src/gen.c $(SH)/src/power.c targets/v10_app/app_usb.c $(SH)/src/dso_snap.c $(SH)/src/dso_proto.c $(SH)/src/usb_dev.c $(SH)/src/usb_musb.c $(SH)/src/usb_cdc.c $(SH)/src/acq_session.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c $(SH)/src/meas_acc.c $(SH)/src/meas_stock.c $(SH)/src/acq_settings.c $(SH)/src/acq_derive.c $(SH)/src/acq_timebase.c $(SH)/src/acq_trig.c $(SH)/src/auto_setup.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_OBJ) $(SH)/src/zoom_auto.c $(SH)/src/frontend.c $(SH)/src/keypad.c $(SH)/src/ctl_keys.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c $(SH)/src/nvm_cal.c $(SH)/src/wf.c $(SH)/src/acq_ctrl.c $(SH)/src/aeabi_div.c -o $(OUT)/test_r21_app_host && $(OUT)/test_r21_app_host

hosttest-r22-app:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -DF1C_HOST_TEST -I$(SH)/include -I$(BD) -Itargets/v10_app tests/test_r22_app_host.c targets/v10_app/app.c targets/v10_app/app_dsp.c $(SH)/src/dsp.c targets/v10_app/app_gen.c $(SH)/src/gen.c $(SH)/src/power.c targets/v10_app/app_usb.c $(SH)/src/dso_snap.c $(SH)/src/dso_proto.c $(SH)/src/usb_dev.c $(SH)/src/usb_musb.c $(SH)/src/usb_cdc.c $(SH)/src/acq_session.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c $(SH)/src/meas_acc.c $(SH)/src/meas_stock.c $(SH)/src/acq_settings.c $(SH)/src/acq_derive.c $(SH)/src/acq_timebase.c $(SH)/src/acq_trig.c $(SH)/src/auto_setup.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_OBJ) $(SH)/src/zoom_auto.c $(SH)/src/frontend.c $(SH)/src/keypad.c $(SH)/src/ctl_keys.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c $(SH)/src/nvm_cal.c $(SH)/src/wf.c $(SH)/src/acq_ctrl.c $(SH)/src/aeabi_div.c -o $(OUT)/test_r22_app_host && $(OUT)/test_r22_app_host

hosttest-dsp:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_dsp_host.c $(SH)/src/dsp.c $(SH)/src/meas_time.c -lm -o $(OUT)/test_dsp
	$(OUT)/test_dsp

hosttest-wfdiff:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_wf_diff_host.c $(SH)/src/wf.c $(SH)/src/acq_ctrl.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c -o $(OUT)/test_wfdiff
	$(OUT)/test_wfdiff

hosttest-r25-nav:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -DF1C_HOST_TEST -I$(SH)/include -I$(BD) -Itargets/v10_app tests/test_r25_nav_host.c targets/v10_app/app.c targets/v10_app/app_dsp.c $(SH)/src/dsp.c targets/v10_app/app_gen.c $(SH)/src/gen.c $(SH)/src/power.c targets/v10_app/app_usb.c targets/v10_app/app_view.c $(SH)/src/gfx.c $(SH)/src/lcd_ctrl.c $(SH)/src/dso_snap.c $(SH)/src/dso_proto.c $(SH)/src/usb_dev.c $(SH)/src/usb_musb.c $(SH)/src/usb_cdc.c $(SH)/src/acq_session.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c $(SH)/src/meas_acc.c $(SH)/src/meas_stock.c $(SH)/src/acq_settings.c $(SH)/src/acq_derive.c $(SH)/src/acq_timebase.c $(SH)/src/acq_trig.c $(SH)/src/auto_setup.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_OBJ) $(SH)/src/zoom_auto.c $(SH)/src/frontend.c $(SH)/src/keypad.c $(SH)/src/ctl_keys.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c $(SH)/src/nvm_cal.c $(SH)/src/wf.c $(SH)/src/acq_ctrl.c $(SH)/src/aeabi_div.c -lm -o $(OUT)/test_r25_nav_host && $(OUT)/test_r25_nav_host

hosttest-r23-app: $(LCD_INIT_SEQ)
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -DF1C_HOST_TEST -I$(SH)/include -I$(BD) -Itargets/v10_app tests/test_r23_app_host.c targets/v10_app/app_view.c $(SH)/src/gfx.c $(SH)/src/lcd_ctrl.c $(LCD_INIT_SEQ) targets/v10_app/app.c targets/v10_app/app_dsp.c $(SH)/src/dsp.c targets/v10_app/app_gen.c $(SH)/src/gen.c $(SH)/src/power.c targets/v10_app/app_usb.c $(SH)/src/dso_snap.c $(SH)/src/dso_proto.c $(SH)/src/usb_dev.c $(SH)/src/usb_musb.c $(SH)/src/usb_cdc.c $(SH)/src/acq_session.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c $(SH)/src/meas_acc.c $(SH)/src/meas_stock.c $(SH)/src/acq_settings.c $(SH)/src/acq_derive.c $(SH)/src/acq_timebase.c $(SH)/src/acq_trig.c $(SH)/src/auto_setup.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_OBJ) $(SH)/src/zoom_auto.c $(SH)/src/frontend.c $(SH)/src/keypad.c $(SH)/src/ctl_keys.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c $(SH)/src/nvm_cal.c $(SH)/src/wf.c $(SH)/src/acq_ctrl.c $(SH)/src/aeabi_div.c -o $(OUT)/test_r23_app_host && $(OUT)/test_r23_app_host

hosttest-r13app:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include -I$(BD) -Itargets/v10_app tests/test_r13_app_host.c targets/v10_app/app.c targets/v10_app/app_dsp.c $(SH)/src/dsp.c targets/v10_app/app_gen.c $(SH)/src/gen.c $(SH)/src/power.c targets/v10_app/app_view.c $(SH)/src/gfx.c $(SH)/src/lcd_ctrl.c $(LCD_INIT_SEQ) $(SH)/src/acq_session.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c $(SH)/src/meas_acc.c $(SH)/src/meas_stock.c $(SH)/src/acq_settings.c $(SH)/src/acq_derive.c $(SH)/src/acq_timebase.c $(SH)/src/acq_trig.c $(SH)/src/auto_setup.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_OBJ) $(SH)/src/zoom_auto.c $(SH)/src/frontend.c $(SH)/src/keypad.c $(SH)/src/ctl_keys.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c $(SH)/src/nvm_cal.c $(SH)/src/wf.c $(SH)/src/acq_ctrl.c $(SH)/src/aeabi_div.c -o $(OUT)/test_r13_app_host && $(OUT)/test_r13_app_host

hosttest-r10:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include -I$(BD) -Itargets/v10_app tests/test_r10_host.c targets/v10_app/app.c targets/v10_app/app_dsp.c $(SH)/src/dsp.c targets/v10_app/app_gen.c $(SH)/src/gen.c $(SH)/src/power.c $(SH)/src/acq_session.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c $(SH)/src/meas_acc.c $(SH)/src/meas_stock.c $(SH)/src/acq_settings.c $(SH)/src/acq_derive.c $(SH)/src/acq_timebase.c $(SH)/src/acq_trig.c $(SH)/src/auto_setup.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_OBJ) $(SH)/src/zoom_auto.c $(SH)/src/frontend.c $(SH)/src/keypad.c $(SH)/src/ctl_keys.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c $(SH)/src/nvm_cal.c $(SH)/src/wf.c $(SH)/src/acq_ctrl.c $(SH)/src/aeabi_div.c -o $(OUT)/test_r10_host && $(OUT)/test_r10_host && $(OUT)/test_r10_host tests/vectors/r11_vectors.txt

hosttest-r9:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include -I$(BD) -Itargets/v10_app tests/test_r9_host.c targets/v10_app/app.c targets/v10_app/app_dsp.c $(SH)/src/dsp.c targets/v10_app/app_gen.c $(SH)/src/gen.c $(SH)/src/power.c $(SH)/src/acq_settings.c $(SH)/src/acq_derive.c $(SH)/src/acq_timebase.c $(SH)/src/acq_trig.c $(SH)/src/auto_setup.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_OBJ) $(SH)/src/zoom_auto.c $(SH)/src/frontend.c $(SH)/src/keypad.c $(SH)/src/ctl_keys.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c $(SH)/src/nvm_cal.c $(SH)/src/wf.c $(SH)/src/acq_ctrl.c $(SH)/src/acq_session.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c $(SH)/src/meas_acc.c $(SH)/src/meas_stock.c $(SH)/src/aeabi_div.c -o $(OUT)/test_r9_host && $(OUT)/test_r9_host

# ---- R16 native USB: isolated host tests (register MODEL, fixed byte patterns; no simulated instrument) ----
hosttest-r19:
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -DF1C_HOST_TEST -DF1C_HOST_TEST -I$(SH)/include tests/test_r19_platform_host.c $(SH)/src/platform.c $(SH)/src/f1c100s_pio.c -o $(OUT)/test_r19_platform_host && $(OUT)/test_r19_platform_host

hosttest-r19-life:
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r19_life_host.c $(SH)/src/lifecycle.c -o $(OUT)/test_r19_life_host && $(OUT)/test_r19_life_host

hosttest-r22-auto:
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r22_auto_host.c $(SH)/src/auto_setup.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_OBJ) $(SH)/src/zoom_auto.c -o $(OUT)/test_r22_auto_host && $(OUT)/test_r22_auto_host

hosttest-r20-zoomauto:
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r20_zoomauto_host.c $(SH)/src/zoom_auto.c -o $(OUT)/test_r20_zoomauto_host && $(OUT)/test_r20_zoomauto_host

stack-check: v10_app
	python3 tools/stack_report.py $(OUT)/v10_app.elf $(OUT) --limit $$($(NM) $(OUT)/v10_app.elf | awk '/ __stack_top/{t=strtonum("0x"$$1)} / __stack_bottom/{b=strtonum("0x"$$1)} END{print t-b}')

hosttest-r18:
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r18_power_host.c $(SH)/src/power.c -o $(OUT)/test_r18_power_host && $(OUT)/test_r18_power_host

hosttest-r17:
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r17_gen_host.c $(SH)/src/gen.c $(SH)/src/acq_ctrl.c $(SH)/src/power.c -o $(OUT)/test_r17_gen_host && $(OUT)/test_r17_gen_host

hosttest-r16:
	@mkdir -p $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wno-misleading-indentation -DF1C_HOST_TEST -I$(SH)/include tests/test_r16_host.c $(SH)/src/usb_dev.c $(SH)/src/usb_musb.c $(SH)/src/usb_cdc.c $(SH)/src/dso_snap.c $(SH)/src/dso_proto.c $(SH)/src/dsp.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_time.c -o $(OUT)/test_r16_host && $(OUT)/test_r16_host
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -DF1C_HOST_TEST -I$(SH)/include -I$(BD) -Itargets/v10_app tests/test_r16_app_host.c targets/v10_app/app.c targets/v10_app/app_dsp.c $(SH)/src/dsp.c targets/v10_app/app_gen.c $(SH)/src/gen.c $(SH)/src/power.c targets/v10_app/app_usb.c $(SH)/src/dso_snap.c $(SH)/src/dso_proto.c $(SH)/src/usb_dev.c $(SH)/src/usb_musb.c $(SH)/src/usb_cdc.c $(SH)/src/acq_session.c $(SH)/src/acq_plan.c $(SH)/src/fpga_sample.c $(SH)/src/meas_acc.c $(SH)/src/meas_stock.c $(SH)/src/acq_settings.c $(SH)/src/acq_derive.c $(SH)/src/acq_timebase.c $(SH)/src/acq_trig.c $(SH)/src/auto_setup.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_OBJ) $(SH)/src/zoom_auto.c $(SH)/src/frontend.c $(SH)/src/keypad.c $(SH)/src/ctl_keys.c $(SH)/src/meas_time.c $(SH)/src/cursor.c $(SH)/src/meas_native.c $(SH)/src/meas_fmt.c $(SH)/src/nvm_cal.c $(SH)/src/wf.c $(SH)/src/acq_ctrl.c $(SH)/src/aeabi_div.c -o $(OUT)/test_r16_app_host && $(OUT)/test_r16_app_host

# ---- R23 fast-timebase interpolation equivalence (needs STOCK_BODY + python3 unicorn; vectors are generated locally and never committed) ----
hosttest-r23-interp: $(INTERP_TAB)
	@mkdir -p $(OUT)
	python3 tests/emu_diff_r23_interp.py $(STOCK_BODY) $(OUT)/r23_interp_vec.txt
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r23_interp_host.c $(SH)/src/fast_interp.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c $(INTERP_TAB) -o $(OUT)/test_r23_interp_host && $(OUT)/test_r23_interp_host $(OUT)/r23_interp_vec.txt

hosttest-r23-pwrkey:
	@mkdir -p $(OUT)
	python3 tests/emu_diff_r23_pwrkey.py $(STOCK_BODY) $(OUT)/r23_pwrkey_vec.txt
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r23_pwrkey_host.c $(SH)/src/pwrkey.c -o $(OUT)/test_r23_pwrkey_host && $(OUT)/test_r23_pwrkey_host $(OUT)/r23_pwrkey_vec.txt

hosttest-r24-norm: $(STOCK_BODY)
	python3 tests/emu_diff_r24_norm.py $(STOCK_BODY) $(OUT)/r24_norm_vec.txt
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r24_norm_host.c $(SH)/src/norm_src.c $(SH)/src/freq_cnt.c $(SH)/src/saved_rec.c $(SH)/src/pwrkey.c -o $(OUT)/test_r24_norm_host && $(OUT)/test_r24_norm_host $(OUT)/r24_norm_vec.txt

hosttest-r24-freq: $(STOCK_BODY)
	python3 tests/emu_diff_r24_freq.py $(STOCK_BODY) $(OUT)/r24_freq_vec.txt
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r24_freq_host.c $(SH)/src/freq_cnt.c -o $(OUT)/test_r24_freq_host && $(OUT)/test_r24_freq_host $(OUT)/r24_freq_vec.txt

hosttest-r24-rec:
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(SH)/include tests/test_r24_rec_host.c $(SH)/src/saved_rec.c -o $(OUT)/test_r24_rec_host && $(OUT)/test_r24_rec_host

audit-ro:
	python3 tools/audit_ro.py
