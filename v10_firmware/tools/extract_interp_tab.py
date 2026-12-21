#!/usr/bin/env python3
"""Extract the 25x31 int16 sinc coefficient table B (stock 0x8002BFB6) from the user's own pinned V2.0.5-III application body into a build-time C file.
usage: extract_interp_tab.py BODY.bin OUT.c   Stock-derived data: generated locally, git-ignored, never distributed. Table A (linear) is computed in code."""
import sys, hashlib, struct
b = open(sys.argv[1], 'rb').read()
if hashlib.sha256(b).hexdigest() != '34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a':
    sys.exit('refused: input is not the pinned V2.0.5-III application body (648160 B, SHA-256 34ea72ac...6be9a)')
t = struct.unpack_from('<775h', b, 0x2BFB6)
with open(sys.argv[2], 'w') as o:
    o.write("/* GENERATED locally from the Operator's own stock body; stock-derived, do not commit or distribute. */\n#include <stdint.h>\nconst int16_t fi_interp_tab_b[775] = {\n")
    for i in range(0, 775, 31): o.write(' ' + ','.join('%d' % x for x in t[i:i + 31]) + ',\n')
    o.write('};\n')
