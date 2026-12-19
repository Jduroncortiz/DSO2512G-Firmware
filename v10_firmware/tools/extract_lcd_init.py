#!/usr/bin/env python3
"""Decode the V2.0.5-III LCD controller init (0x80014EEC) from the ARM instructions: tracks `mov r0,#imm` and the calls to
cmd(0x80015220) / data(0x80015250) / delay_ms(0x8000A8DC). Output: list of (kind,value), kind 0=cmd 1=data 2=delay_ms.
usage: extract_lcd_init.py BODY.bin [--c [-o OUT.c]]   (BODY = V2.0.5-III app body loaded at 0x80000000; no firmware is stored in the repository)"""
import sys,struct
import hashlib
b=open(sys.argv[1],'rb').read()
if hashlib.sha256(b).hexdigest()!='34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a':sys.exit('refused: input is not the pinned V2.0.5-III application body (648160 B, SHA-256 34ea72ac...6be9a; body = image minus its 0x20-byte header)')
W=lambda a:struct.unpack('<I',b[a-0x80000000:a-0x80000000+4])[0]
CMD,DAT,DLY=0x80015220,0x80015250,0x8000A8DC
def btarget(a):
    w=W(a)
    if (w>>24)&0xF in (0xA,0xB) and (w>>28)!=0xF:
        off=((w&0xFFFFFF)^0x800000)-0x800000;return a+8+off*4,(w>>24)&1
    return None,0
a=0x80014EEC;r0=None;ev=[]
while True:
    w=W(a)
    if (w&0xFFFFF000)==0xE3A00000:r0=w&0xFF if not (w>>8)&0xF else ((w&0xFF)>>(2*((w>>8)&0xF)))|(((w&0xFF)<<(32-2*((w>>8)&0xF)))&0xFFFFFFFF)
    elif ((w&0xFFFF0000)==0xE8BD0000 and w&0x8000) or w==0xE12FFF1E:break   # pop {..,pc} / bx lr
    t,link=btarget(a)
    if t is not None:
        if link and t in(CMD,DAT,DLY):
            assert r0 is not None,hex(a);ev.append(({CMD:0,DAT:1,DLY:2}[t],r0))
        elif not link:                                                # tail call = end of function
            if t in(CMD,DAT,DLY):ev.append(({CMD:0,DAT:1,DLY:2}[t],r0))
            break
        elif t not in (CMD,DAT,DLY):print('NOTE call to',hex(t),'at',hex(a),file=sys.stderr)
    a+=4
    if a>0x80015190:break
if '--c' in sys.argv:
    # complete translation unit: header, table, and the length definition required by lcd_ctrl.h / lcd_ctrl.c
    out=[]
    out.append('/* GENERATED LOCALLY by tools/extract_lcd_init.py from the V2.0.5-III ARM instructions (0x80014EEC). %d events. */'%len(ev))
    out.append('/* Stock-derived functional hardware initialisation data: NOT original project source; do not redistribute. */')
    out.append('#include "lcd_ctrl.h"')
    out.append('const struct lcd_ev lcd_init_seq[] = {')
    for k,v in ev:out.append('    {%d, 0x%02X},'%(k,v))
    out.append('};')
    out.append('const unsigned lcd_init_seq_len = sizeof lcd_init_seq / sizeof lcd_init_seq[0];')
    text='\n'.join(out)+'\n'
    if '-o' in sys.argv:
        op=sys.argv[sys.argv.index('-o')+1]
        import os
        os.makedirs(os.path.dirname(os.path.abspath(op)),exist_ok=True)
        open(op,'w').write(text)
    else:sys.stdout.write(text)
else:
    print(len(ev),'events;',sum(k==0 for k,_ in ev),'cmds',sum(k==1 for k,_ in ev),'data',sum(k==2 for k,_ in ev),'delays')
    print(' '.join('%d:%02x'%e for e in ev))
