# DSP ARM bench (FW-DEV-03)
Executes the ARM-compiled `dsp.c` (same flags as the firmware: `-mcpu=arm926ej-s -marm -mfloat-abi=soft -Os`) in the Unicorn ARM model, counts executed instructions (NOT cycles, NOT hardware) and compares result checksums with a host build of the same code.
```
export XPACK=<xpack-arm-none-eabi-gcc>; SRC=v10_firmware
gcc -O2 -I$SRC/shared_f1c100s/include bench.c hostmain.c $SRC/shared_f1c100s/src/dsp.c $SRC/shared_f1c100s/src/meas_time.c -o hostbench && ./hostbench > host.txt
$XPACK/bin/arm-none-eabi-gcc -mcpu=arm926ej-s -marm -mfloat-abi=soft -ffreestanding -fno-builtin -Os -I$SRC/shared_f1c100s/include -c bench.c $SRC/shared_f1c100s/src/dsp.c $SRC/shared_f1c100s/src/meas_time.c
$XPACK/bin/arm-none-eabi-ld -T bench.ld bench.o dsp.o meas_time.o $($XPACK/bin/arm-none-eabi-gcc -mcpu=arm926ej-s -print-libgcc-file-name) -o bench.elf
$XPACK/bin/arm-none-eabi-objcopy -O binary bench.elf bench.bin && python3 run.py
```
