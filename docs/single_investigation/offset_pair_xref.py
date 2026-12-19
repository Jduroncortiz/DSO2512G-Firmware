#!/usr/bin/env python3
"""Find every load/store of selected struct offsets relative to a global base in an ARM firmware body.
usage: offset_pair_xref.py BODY.bin BASE_HEX OFF_HEX[,OFF_HEX...]
Per function (push{..lr} prologue to next), tracks registers holding BASE (literal load, mov rX,rY, add rX,rY,#imm).
Reports single (ldr/str/ldrb/strb/ldrh/strh) and double (ldrd/strd) accesses whose resolved offset hits a wanted offset
(a doubleword access also covers off+4). Heuristic: no tracking through memory or calls; misses base passed as an argument.
Stdlib only."""
import sys,struct
b=open(sys.argv[1],'rb').read();base=int(sys.argv[2],16);want=[int(x,16) for x in sys.argv[3].split(',')]
w=struct.unpack('<%dI'%(len(b)//4),b[:len(b)//4*4])
def lit(i):
    x=w[i];o=x&0xfff;t=i*4+8+(o if (x>>23)&1 else -o);return struct.unpack('<I',b[t:t+4])[0] if 0<=t<=len(b)-4 else None
starts=[i for i,x in enumerate(w) if (x&0xFFFF4000)==0xE92D4000 and x&0x4000]+[len(w)]
hits=[]
for a,e in zip(starts,starts[1:]):
    reg={}                      # reg -> offset from base
    for i in range(a,e):
        x=w[i];rd=(x>>12)&15;rn=(x>>16)&15
        if (x&0x0F7F0000)==0x051F0000 and lit(i)==base: reg[rd]=0;continue
        if (x&0x0FEF0000)==0x00800000 and (x&0x02000000) and rn in reg: # add rd,rn,#imm
            imm=((x&0xff)>>(2*((x>>8)&15)))|(((x&0xff)<<(32-2*((x>>8)&15)))&0xffffffff) if (x>>8)&15 else x&0xff
            reg[rd]=reg[rn]+imm;continue
        if (x&0x0FFF0FF0)==0x01A00000 and (x&15) in reg: reg[rd]=reg[x&15];continue   # mov rd,rm
        if (x&0x0E000000)==0x04000000 and rn in reg and (x&0x02000000)==0: # ldr/str imm
            o=x&0xfff;o=o if (x>>23)&1 else -o;off=reg[rn]+o;ld=(x>>20)&1;sz='b' if (x>>22)&1 else 'w'
            if off in want:hits.append((0x80000000+i*4,0x80000000+a*4,'LD' if ld else 'ST',sz,off,rd))
            if ld and rd in reg and rd!=rn:del reg[rd]
        elif (x&0x0E400090)==0x00400090 and rn in reg:      # ldrh/strh/ldrd/strd imm form
            sh=(x>>5)&3;ld=(x>>20)&1;o=((x>>4)&0xf0)|(x&0xf);o=o if (x>>23)&1 else -o;off=reg[rn]+o
            if sh==1:kind=('LD' if ld else 'ST'),'h',off,1
            elif sh in(2,3) and not ld:kind=('LD','d',off,2) if sh==2 else ('ST','d',off,2)
            else:kind=None
            if kind:
                span=range(kind[2],kind[2]+(8 if kind[1]=='d' else 2))
                if any(wo in span for wo in want):hits.append((0x80000000+i*4,0x80000000+a*4,kind[0],kind[1],off,rd))
for h in hits:print('%08X in fn %08X  %s.%s  [base+0x%X]  r%d'%h)
print(len(hits),'hits')
