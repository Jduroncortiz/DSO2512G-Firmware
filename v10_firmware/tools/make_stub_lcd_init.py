#!/usr/bin/env python3
"""Write a SYNTHETIC placeholder for the stock-derived LCD init table (used only by source-only CI compilation).
Usage: make_stub_lcd_init.py OUT.c
The placeholder contains NO stock data (one dummy command event). Any image linked with it is NOT equivalent to the real
firmware, is useless on hardware and must never be flashed, distributed or used as evidence. Real builds generate the
table locally from the Operator's own stock body (make STOCK_BODY=...)."""
import sys, os
SENTINEL = "DSO2512G-SYNTHETIC-LCD-PLACEHOLDER-NOT-FOR-RELEASE"   # embedded in every image linked with this table; the packaging tools refuse such images
# the sentinel shares the input section of lcd_init_seq so that --gc-sections keeps it whenever the table is linked
if len(sys.argv) != 2:
    sys.exit(__doc__)
open(sys.argv[1], 'w').write(
    '/* SYNTHETIC PLACEHOLDER (not stock data). Source-only CI compilation. Images built with this file are NOT equivalent and must never be flashed. */\n'
    '#include "lcd_ctrl.h"\n'
    'const struct lcd_ev lcd_init_seq[] = {\n    {0, 0x00},\n};\n'
    'const unsigned lcd_init_seq_len = sizeof lcd_init_seq / sizeof lcd_init_seq[0];\n'
    '__attribute__((used, section(".rodata.lcd_init_seq"))) const char f1c_synthetic_build_sentinel[] = "' + SENTINEL + '";\n')
open(os.path.join(os.path.dirname(os.path.abspath(sys.argv[1])), 'SYNTHETIC_BUILD_NOT_FOR_RELEASE.txt'), 'w').write(
    'BUILD CLASS: SYNTHETIC_SOURCE_ONLY\nThis directory holds artifacts linked with a synthetic placeholder LCD table (no stock data).\n'
    'They are NOT equivalent to the firmware, are useless on hardware and must never be packaged, released, flashed or used as evidence.\n')
