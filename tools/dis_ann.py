#!/usr/bin/env python3
"""ARM-mode disassembly with pc-relative literals and nearby ASCII strings annotated.
usage: dis_ann.py --armdis PATH/armdis.py BODY.bin START_HEX NWORDS
BODY.bin = application body (update/flash file minus the 0x20-byte header); runtime base 0x80000000.
armdis.py is the disassembler from the upstream reverse-engineering package (tools/armdis.py);
it can also be given through the ARMDIS environment variable. Needs Python 3.8+, nothing else."""
import sys,os,struct,argparse,importlib.util
ap=argparse.ArgumentParser();ap.add_argument('--armdis',default=os.environ.get('ARMDIS'))
ap.add_argument('body');ap.add_argument('start');ap.add_argument('n',type=int);a=ap.parse_args()
if not a.armdis:sys.exit('need --armdis or $ARMDIS (upstream tools/armdis.py)')
s=importlib.util.spec_from_file_location('armdis',a.armdis);m=importlib.util.module_from_spec(s);s.loader.exec_module(m)
b=open(a.body,'rb').read();st=int(a.start,16)
for k in range(a.n):
    ad=st+4*k;o=ad-0x80000000
    if o+4>len(b):break
    x=struct.unpack('<I',b[o:o+4])[0]
    try:t=m.dis(x,ad,None)[0]
    except Exception:t='?'
    out='%08X %08X %s'%(ad,x,t)
    if (x&0x0F7F0000) in(0x051F0000,0x059F0000):
        p=o+8+((x&0xfff) if (x>>23)&1 else -(x&0xfff))
        if 0<=p<=len(b)-4:
            v=struct.unpack('<I',b[p:p+4])[0];out+='   ; =%08X'%v;q=v-0x80000000
            if 0<=q<len(b)-2 and 32<=b[q]<127:out+=' %r'%b[q:q+20].split(b'\0')[0]
    print(out)
