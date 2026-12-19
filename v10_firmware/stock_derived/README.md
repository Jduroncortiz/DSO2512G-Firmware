# Stock-derived LCD initialisation table — NOT included in this archive

**What it is.** The LCD controller initialisation used by stock V2.0.5-III (routine at `0x80014EEC`) is a sequence of **81 events**: command bytes (kind 0), data bytes (kind 1) and millisecond delays (kind 2). `lcd_ctrl.c` replays it through the GPIO bit-bang backend; `tests/test_v10_host.c` checks the replay (80 bus events + 1 delay; first value 0xFE, last 0x29).

**Provenance.** The values are *read from the stock firmware instructions* (`mov r0,#imm` followed by calls to the stock command/data/delay routines) by `tools/extract_lcd_init.py`. They are functional hardware-initialisation facts that independently match the event list published by skysurf (R02). They are **not original project source** and are **not covered by the project's MIT licence proposal**. Redistribution permission for the table (as extracted from a proprietary binary) has not been established, so the public archive does **not** contain it.

**Consequence (Track A stock-input requirement).** Building or host-testing the standalone firmware requires the table, generated locally from your own compatible stock body — the pinned V2.0.5-III application body (648,160 bytes, SHA-256 `34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a`; body = application image minus its 0x20-byte header; how to obtain it: `../COMPATIBILITY.md`). Track B (the R8.1 extension) is unaffected: it compiles with no stock input.

**Regeneration.**
```
make -C v10_firmware XPACK_DIR=... STOCK_BODY=/absolute/path/stock_body.bin
# or explicitly:
python3 -I v10_firmware/tools/extract_lcd_init.py stock_body.bin --c -o v10_firmware/stock_derived/generated/lcd_init_seq.c
```
The tool refuses any body other than the pinned one and writes a complete translation unit: header comment, `#include "lcd_ctrl.h"`, the `lcd_init_seq[]` table of `struct lcd_ev` and `const unsigned lcd_init_seq_len = sizeof lcd_init_seq / sizeof lcd_init_seq[0];` (81 entries). The generated file is private to you: do not publish it. `make` fails with an explanatory message if the file is missing.

**Using a file you are entitled to use.** `make LCD_INIT_SEQ=/path/to/your/lcd_init_seq.c` accepts any translation unit with the same definitions.
