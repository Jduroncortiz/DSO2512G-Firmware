#!/usr/bin/env python3
"""Decode the ARM-style scatter-load table of a V2.0.x body (startup code @0x8000008C). usage: scatter_table.py BODY.bin
Reads r0=pc+0x2c(=0x800000C0), table = [r0+W[0x800000C0], r0+W[0x800000C4]) of 4-word entries {r0,r1,r2,func} and prints them with the
handler's role (copy 0x80000124 / zero 0x8000014C / thumb decompressor 0x800000C8) — interpretation of the roles is ours."""
import sys,struct
b=open(sys.argv[1],'rb').read();W=lambda a:struct.unpack('<I',b[a-0x80000000:a-0x80000000+4])[0]
base=0x800000C0;s=(base+W(0x800000C0))&0xFFFFFFFF;e=(base+W(0x800000C4))&0xFFFFFFFF
role={0x80000124:'COPY r1<-r0',0x8000014C:'ZERO r1,size r2',0x800000C8:'DECOMPRESS (thumb routine) r1<-r0'}
print('table 0x%08X..0x%08X, image end 0x%08X'%(s,e,0x80000000+len(b)))
for a in range(s,e,16):
    r=struct.unpack('<4I',b[a-0x80000000:a-0x80000000+16]);print('  r0=%08X r1=%08X r2=%08X func=%08X  %s'%(*r,role.get(r[3],'?')))
