#!/usr/bin/env python3
"""Decode the compressed RW-data block of a V2.0.x body (scatter entry1, handler 0x800000C8, thumb).
Format (S: derived instruction by instruction from the handler): loop until dst reaches size:
 tag=u8; n=tag&7 (0 => next byte); k=tag>>4 (0 => next byte); copy n-1 literal bytes;
 if tag bit3==0: append k zero bytes else: d=u8; copy k+2 bytes from dst-d (byte-wise, overlap allowed).
usage: rw_decompress.py BODY.bin [out.bin]   (uses table entries 0 (src,size) and 1 (dst,size))"""
import sys,struct
def dec(src,size):
    o=bytearray();p=0
    while len(o)<size:
        t=src[p];p+=1;n=t&7
        if n==0:n=src[p];p+=1
        k=t>>4
        if k==0:k=src[p];p+=1
        for _ in range(n-1):o.append(src[p]);p+=1
        if not t&8:o.extend(b'\0'*k)
        else:
            d=src[p];p+=1
            for _ in range(k+2):o.append(o[-d])
    return bytes(o),p
if __name__=='__main__':
    b=open(sys.argv[1],'rb').read();W=lambda a:struct.unpack('<I',b[a-0x80000000:a-0x80000000+4])[0]
    s=(0x800000C0+W(0x800000C0))&0xFFFFFFFF
    e0=[W(s+4*i) for i in range(4)];e1=[W(s+16+4*i) for i in range(4)]
    src=b[e0[0]-0x80000000:e0[0]-0x80000000+e0[2]];out,used=dec(src,e1[2])
    print('src %08X len %X used %X -> dst %08X size %X'%(e0[0],e0[2],used,e1[1],len(out)),file=sys.stderr)
    if len(sys.argv)>2:open(sys.argv[2],'wb').write(out)
    else:sys.stdout.buffer.write(out)
