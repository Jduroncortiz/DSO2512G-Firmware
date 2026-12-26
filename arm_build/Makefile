# Track B build. Default target: g3 (the R8.1 extension). Targets: g3, minimal, hosttest-g3, clean.
# Toolchain is configurable. Precedence: TC (full prefix) > XPACK_DIR/bin > arm-none-eabi-* on PATH.
# Reference compiler: xPack GNU Arm Embedded GCC 14.2.1-1.1 (see ../BUILD_INSTRUCTIONS.md for download and SHA-256).
include ../toolchain.mk
.DEFAULT_GOAL := g3
.PHONY: g3 minimal hosttest-g3 clean FORCE
OUT := out
$(OUT):
	mkdir -p $(OUT)
clean:
	rm -rf $(OUT)

# ---- Generation III target (V2.0.5-III): extension image placed per PLACEMENT_STATUS.md ----
G3 := ../reconstructed_firmware/gen3_pcb1011
G3C := gen3_key gen3_usb gen3_cmd gen3_wave gen3_wav3 gen3_main
G3OBJS := $(OUT)/g3_hooks.o $(addprefix $(OUT)/g3_,$(addsuffix .o,$(G3C)))
G3FLAGS := -mcpu=arm926ej-s -marm -mfloat-abi=soft -ffreestanding -fno-builtin -fno-common -ffunction-sections -fdata-sections -fno-stack-protector -Os -Wall -Wextra -Werror -I$(G3)
# Dependency tracking (Stage 5): -MMD -MP makes the compiler write a .d file per object listing every user header it read, included at the end of this file; the
# stamp $(OUT)/.g3_flags records compiler + flags, so a changed compiler/flag set rebuilds the objects instead of silently reusing stale ones. Neither changes generated code
# (the frozen R8.1 hashes in verification/verify_package.sh are re-checked for the g3 and minimal outputs). The g3 link also depends on its two linker scripts.
# The `minimal` target is a phony all-in-one recipe that always recompiles, so it cannot go stale and needs no tracking. Track B has no generated or private inputs.
G3DEP := -MMD -MP
$(OUT)/.g3_flags: FORCE | $(OUT)
	@printf '%s\n' '$(CC) $(G3FLAGS)' | cmp -s - $@ || printf '%s\n' '$(CC) $(G3FLAGS)' > $@
FORCE:
$(OUT)/g3_hooks.o: $(G3)/gen3_hooks.S $(OUT)/.g3_flags | $(OUT)
	$(CC) $(G3FLAGS) $(G3DEP) -c $< -o $@
$(OUT)/g3_%.o: $(G3)/%.c $(OUT)/.g3_flags | $(OUT)
	$(CC) $(G3FLAGS) $(G3DEP) -c $< -o $@
-include $(G3OBJS:.o=.d)
g3: $(G3OBJS) ld/gen3_ext.ld ld/v205_symbols.ld
	$(LD) $(LDCOMMON) -T ld/gen3_ext.ld -T ld/v205_symbols.ld -e gen3_service_tramp -u gen3_usb_rx_isr -u gen3_take_key -u gen3_take_key_usbscreen -u gen3_usb_select_mode -u gen3_usb_bus_reset -u gen3_usb_ep0 -u gen3_acq_refresh -u gen3_screen_enter -u gen3_screen_backedge -u gen3_screen_exit_check -Map=$(OUT)/g3.map --cref $(G3OBJS) -o $(OUT)/g3.elf
	$(OBJCOPY) -O binary $(OUT)/g3.elf $(OUT)/g3_ext_full.bin
	$(OBJDUMP) -d $(OUT)/g3.elf > $(OUT)/g3.dis
	$(SIZE) -A $(OUT)/g3.elf > $(OUT)/g3.size

# ---- minimal V10 firmware (separate target; compile/link only, boot NOT claimed) ----
MIN := minimal_v10
minimal: | $(OUT)
	$(CC) -mcpu=arm926ej-s -marm -mfloat-abi=soft -ffreestanding -fno-builtin -Os -Wall -Wextra -c $(MIN)/start.S -o $(OUT)/min_start.o
	$(CC) -mcpu=arm926ej-s -marm -mfloat-abi=soft -ffreestanding -fno-builtin -Os -Wall -Wextra -c $(MIN)/main.c -o $(OUT)/min_main.o
	$(CC) -nostdlib -mcpu=arm926ej-s -marm -T $(MIN)/minimal.ld -Wl,-Map,$(OUT)/minimal.map $(OUT)/min_start.o $(OUT)/min_main.o -o $(OUT)/minimal.elf
	$(OBJCOPY) -O binary $(OUT)/minimal.elf $(OUT)/minimal.bin
	$(OBJDUMP) -d $(OUT)/minimal.elf > $(OUT)/minimal.dis

# Pure host-side command/queue/transport regression tests using fixed test inputs.
# Test-only allow mask; the ARM production build keeps remote keys denied.
.PHONY: hosttest-g3
hosttest-g3: | $(OUT)
	$(or $(HOSTCC),cc) -Wall -Wextra -g -fsanitize=address,undefined -DGEN3_HOST_TEST -DGEN3_KEY_ALLOW_MASK=0x3FFFEu -Dtake_key_event=take_key_event_model $(G3)/tests/test_gen3_host.c $(addprefix $(G3)/,$(addsuffix .c,$(G3C))) -o $(OUT)/test_gen3_host
	$(OUT)/test_gen3_host
