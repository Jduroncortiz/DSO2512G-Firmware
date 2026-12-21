#!/usr/bin/env python3
"""Extract the 256-byte stock generator ROM wave (table type 6, stock 0x8002F56A) from the user's own pinned V2.0.5-III application body into a build-time C file.
usage: extract_gen_rom.py BODY.bin OUT.c   The output is stock-derived data: it is generated locally, git-ignored and never distributed (hash-pinned input only)."""
import sys, hashlib
b = open(sys.argv[1], 'rb').read()
if hashlib.sha256(b).hexdigest() != '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a':
    sys.exit('refused: input is not the pinned V2.0.5-III application body (648160 B, SHA-256 34ea72ac...6be9a)')
t = b[0x2F56A:0x2F56A + 256]
with open(sys.argv[2], 'w') as o:
    o.write('/* GENERATED locally from the Operator\'s own stock body; stock-derived, do not commit or distribute. */\n#include <stdint.h>\nconst uint8_t gen_rom_table[256] = {\n')
    for i in range(0, 256, 16): o.write(' ' + ','.join('%d' % x for x in t[i:i + 16]) + ',\n')
    o.write('};\n')
