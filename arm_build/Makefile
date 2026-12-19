# Track B build. Default target: g3 (the R8.1 extension). Targets: g3, minimal, hosttest-g3, clean.
# Toolchain is configurable. Precedence: TC (full prefix) > XPACK_DIR/bin > arm-none-eabi-* on PATH.
# Reference compiler: xPack GNU Arm Embedded GCC 14.2.1-1.1 (see ../BUILD_INSTRUCTIONS.md for download and SHA-256).
include ../toolchain.mk
.DEFAULT_GOAL := g3
.PHONY: g3 minimal hosttest-g3 clean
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
$(OUT)/g3_hooks.o: $(G3)/gen3_hooks.S | $(OUT)
	$(CC) $(G3FLAGS) -c $< -o $@
$(OUT)/g3_%.o: $(G3)/%.c | $(OUT)
	$(CC) $(G3FLAGS) -c $< -o $@
g3: $(G3OBJS)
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
