#!/usr/bin/env python3
"""Deterministic software check of the V2.0.5 startup scatter-load semantics (handler behaviour verified from the disassembly:
0x80000124 copy, 0x8000014C zero, 0x800000C8 RW decompress, walker 0x80000094..0xC4 reading entries lazily).
Compares memory after the startup sequence for STOCK vs PATCHED bodies: the original RW/ZI result must be identical and the extension
image must arrive intact at its destination. This is a layout-hazard check, not an execution model of the instrument.
usage: check_scatter_layout.py STOCK_BODY.bin PATCHED_BODY.bin"""
import sys,struct,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','reconstructed_firmware','tools'))
from rw_decompress import dec
def boot(body):
    mem=bytearray(0x1300000);mem[:len(body)]=body
    W=lambda a:struct.unpack('<I',mem[a-0x80000000:a-0x80000000+4])[0]
    s=(0x800000C0+W(0x800000C0))&0xFFFFFFFF;e=(0x800000C0+W(0x800000C4))&0xFFFFFFFF;log=[];a=s
    while a!=e:
        r0,r1,r2,f=[W(a+4*i) for i in range(4)];a+=16;o0,o1=r0-0x80000000,r1-0x80000000
        if f==0x80000124:
            if r1>r0 and r1<r0+r2:sys.exit('overlapping forward copy hazard')
            mem[o1:o1+r2]=mem[o0:o0+r2]
        elif f==0x8000014C:mem[o1:o1+r2]=bytes(r2)
        elif f==0x800000C8:
            out,_=dec(bytes(mem[o0:o0+0x2BC]),r2);mem[o1:o1+r2]=out     # compressed input length: 0x2BC (entry0 copy size, verified)
        else:sys.exit('unknown handler %x'%f)
        log.append((hex(r0),hex(r1),hex(r2),hex(f)))
    return mem,log
st=open(sys.argv[1],'rb').read();pt=open(sys.argv[2],'rb').read()
ms,ls=boot(st);mp,lp=boot(pt)
RW=(0x8009E094-0x80000000,0x812088B0-0x80000000)
same=ms[RW[0]:RW[1]]==mp[RW[0]:RW[1]]
print('stock entries',len(ls),'patched entries',len(lp))
print('RW+ZI region 0x8009E094..0x812088B0 identical after startup:',same)
W=lambda m,a:struct.unpack('<I',m[a-0x80000000:a-0x80000000+4])[0]
s=(0x800000C0+W(pt and bytearray(pt),0x800000C0))&0xFFFFFFFF
t0=[struct.unpack('<4I',pt[s-0x80000000+16*i:s-0x80000000+16*i+16]) for i in range(2)]
n=t0[0][2];ext=bytes(mp[t0[0][1]-0x80000000:t0[0][1]-0x80000000+n]);src=pt[t0[0][0]-0x80000000:t0[0][0]-0x80000000+n]
bs,bl=t0[1][1],t0[1][2]
ok_ext=ext[:bs-t0[0][1]]==src[:bs-t0[0][1]]
print('extension text/rodata intact at 0x%X:'%t0[0][1],ok_ext,'| ext bss zeroed:',all(x==0 for x in mp[bs-0x80000000:bs-0x80000000+bl]))
sys.exit(0 if same and ok_ext else 1)
