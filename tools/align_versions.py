#!/usr/bin/env python3
"""Align two ARM firmware bodies (runtime base 0x80000000) on normalized instruction tokens.
usage: align_versions.py [--header-size N] A.bin B.bin A_CODE_END B_CODE_END OUT.json
  Files may be full images (default: first 0x20 bytes skipped) or bodies (--header-size 0). CODE_END = hex runtime address bounding the code area of each file.
Output: matching blocks [(a_addr,b_addr,len_words)], so any function address in A maps to B when covered."""
import sys,struct,json,difflib
def W(b):return struct.unpack('<%dI'%(len(b)//4),b[:len(b)//4*4])
def toks(b,end):
    w=W(b);n=(end-0x80000000)//4;pool=set()
    for i in range(n):
        x=w[i]
        if (x&0x0F7F0000) in(0x051F0000,0x059F0000):
            t=i*4+8+((x&0xfff) if (x>>23)&1 else -(x&0xfff))
            if t%4==0:pool.add(t//4)
    out=[]
    for i in range(n):
        x=w[i]
        if i in pool:out.append(('P',x if x<0x10000 else x>>24))
        elif (x&0x0E000000)==0x0A000000:out.append(x>>24)
        elif (x&0x0F7F0000) in(0x051F0000,0x059F0000):out.append(x&0xFFFFF000)
        else:out.append(x)
    return out
def main(a,b,ea,eb,o,hs=0x20):
    A=toks(open(a,'rb').read()[hs:],ea);B=toks(open(b,'rb').read()[hs:],eb)
    sm=difflib.SequenceMatcher(None,A,B,autojunk=False)
    blocks=[(0x80000000+m.a*4,0x80000000+m.b*4,m.size) for m in sm.get_matching_blocks() if m.size]
    json.dump(blocks,open(o,'w'));cov=sum(l for _,_,l in blocks)
    print('A words %d B words %d matched %d (%.1f%% of A, %.1f%% of B) blocks %d'%(len(A),len(B),cov,100*cov/len(A),100*cov/len(B),len(blocks)))
if __name__=='__main__':
    ar=sys.argv[1:];hs=0x20
    if ar and ar[0]=='--header-size':hs=int(ar[1],0);ar=ar[2:]
    if len(ar)!=5:sys.exit(__doc__)
    main(ar[0],ar[1],int(ar[2],16),int(ar[3],16),ar[4],hs)
