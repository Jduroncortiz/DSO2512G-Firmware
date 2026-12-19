#!/usr/bin/env python3
"""Inspect/verify DSO2512G Gen-III images. Read-only; no hardware access.
  fw_header.py update FILE     check a 0x20-byte update/app header (060000EA | 0 | 0 | 00 02 00 <hwid> | size | ...)
  fw_header.py boot0 FILE      verify the Allwinner BROM checksum of an 'eGON.BT0' image (first 0x3000 bytes of a flash dump)
  fw_header.py flash FILE      4 MiB dump: report boot0 checksum, app header @0x30000, body size
Prints hashes (SHA-256) so results can be compared across machines."""
import sys,struct,hashlib
def sha(b):return hashlib.sha256(b).hexdigest()
def boot0(b):
    if b[4:12]!=b'eGON.BT0':return 'no eGON.BT0 magic'
    L=struct.unpack_from('<I',b,0x10)[0];w=list(struct.unpack('<%dI'%(L//4),b[:L]));st=w[3];w[3]=0x5F0A6C39
    s=sum(w)&0xFFFFFFFF;return 'len=0x%X stored=%08X computed=%08X %s'%(L,st,s,'OK' if st==s else 'MISMATCH')
def upd(h):
    ok=h[:4]==b'\x06\x00\x00\xea';return 'branch=%s hwid(byte 0x0F)=%d size_field=%d'%('ok' if ok else 'bad',h[0x0F],struct.unpack_from('<I',h,0x10)[0])
def main():
    k,f=sys.argv[1:3];b=open(f,'rb').read()
    if k=='update':print(upd(b[:0x20]),'file_len=%d'%len(b),'sha256=',sha(b))
    elif k=='boot0':print(boot0(b))
    elif k=='flash':
        print('boot0:',boot0(b));h=b[0x30000:0x30020];print('app hdr @0x30000:',h.hex())
        print('  magic ".EXE" present' if h[8:12]==b'.EXE' else '  no .EXE magic', 'size_field(+0x10)=0x%X'%struct.unpack_from('<I',h,0x10)[0], 'EXEC' if h[0x14:0x18]==b'EXEC' else '')
        print('NOTE: 0xF000 unit-lock block intentionally not printed; never publish it.')
main()
