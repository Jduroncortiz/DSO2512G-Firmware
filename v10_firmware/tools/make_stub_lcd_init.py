#!/usr/bin/env python3
"""Write a SYNTHETIC placeholder for the stock-derived LCD init table (used only by source-only CI compilation).
Usage: make_stub_lcd_init.py OUT.c
The placeholder contains NO stock data (one dummy command event). Any image linked with it is NOT equivalent to the real
firmware, is useless on hardware and must never be flashed, distributed or used as evidence. Real builds generate the
table locally from the Operator's own stock body (make STOCK_BODY=...)."""
import sys
if len(sys.argv) != 2:
    sys.exit(__doc__)
open(sys.argv[1], 'w').write(
    '/* SYNTHETIC PLACEHOLDER (not stock data). Source-only CI compilation. Images built with this file are NOT equivalent and must never be flashed. */\n'
    '#include "lcd_ctrl.h"\n'
    'const struct lcd_ev lcd_init_seq[] = {\n    {0, 0x00},\n};\n'
    'const unsigned lcd_init_seq_len = sizeof lcd_init_seq / sizeof lcd_init_seq[0];\n')
