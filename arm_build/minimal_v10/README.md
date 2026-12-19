# Minimal V10 source-based firmware — plan only (NO code generating hardware sequences yet)
Goal: boot (boot0 → body @0x80000000), show text, read a key, power-latch off, UART diagnostics. Kept separate from recovery candidates and the USB patch.
What must be established **before** writing it (all open, from boot0/app disassembly, none invented):
1. What boot0 already initialises (clocks, SDRAM, LCD? boot0 fills the LCD with 0xFFE0 on lock failure ⇒ it contains LCD access code) vs what stock `firmware_main` 0x800154C0 repeats.
2. LCD controller programming sequence and framebuffer address used by stock (older-generation live FB 0x80172900; Gen-III counterpart unknown).
3. Power-latch GPIO and key-matrix pins (find in stock key-scan 0x80012764 and power-off path).
4. FEL RAM-run: sunxi-fel can write/execute a body at 0x80000000 without flash (boot0 SPI path bypassed, so the lock block is not checked) — hardware step, Operator only.
Entry contract: first word of body executes at 0x80000000 (header `060000EA` branch is in update files only; flash body starts at 0x30020).
