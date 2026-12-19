#!/usr/bin/env python3
"""Compute callers/callees/literal globals/binary offsets for seed symbols and emit a machine-readable map.
usage: gen_symbol_map.py --body BODY.bin --version LABEL --seed seed.json --out symbols.json [--header-size 0x20]
BODY.bin: application body (flash/update image minus its 0x20-byte header), runtime base 0x80000000.
seed.json: [{"addr":"0x80000298","name":"ring_nonempty","sig":"int(ByteRingBuffer*)","cc":"AAPCS","conf":"HIGH","evidence":"...","assumptions":"...","c":"shared/byte_ring.h"}]
Function extent = seed 'end' if given, else first unconditional return (heuristic: undercounts callees for multi-exit functions).
Output keeps upstream-compatible keys: addr,name. Pure stdlib."""
import sys,json,struct,argparse
ap=argparse.ArgumentParser();ap.add_argument('--body');ap.add_argument('--version');ap.add_argument('--seed');ap.add_argument('--out');ap.add_argument('--header-size',default='0x20')
a=ap.parse_args();b=open(a.body,'rb').read();hs=int(a.header_size,0);w=struct.unpack('<%dI'%(len(b)//4),b[:len(b)//4*4]);seed=json.load(open(a.seed))
def tg(i):
    o=w[i]&0xFFFFFF
    if o&0x800000:o-=1<<24
    return 0x80000000+(i+2+o)*4
def isret(x):return x==0xE12FFF1E or ((x&0xFFFF0000)==0xE8BD0000 and bool(x&0x8000)) or (x&0xFFFFF000)==0xE49DF000 or x==0xE1A0F00E
calls={}  # target -> [callsite]
for i,x in enumerate(w):
    if (x&0x0F000000)==0x0B000000:calls.setdefault(tg(i),[]).append(0x80000000+i*4)
addrs=sorted(int(s['addr'],0) for s in seed)
out=[]
for s in seed:
    ad=int(s['addr'],0);i0=(ad-0x80000000)//4;nxt=[x for x in addrs if x>ad];lim=min(((nxt[0] if nxt else 1<<40)-0x80000000)//4,i0+0x400,len(w))
    end=i0
    if 'end' in s:
        end=(int(s['end'],0)-0x80000000)//4
    while end<lim and 'end' not in s:
        end+=1
        if isret(w[end-1]) and not (w[end-1]>>28)<14 and False:break
        # stop at unconditional return, but allow conditional-return epilogues inside
        if isret(w[end-1]) and (w[end-1]>>28)==14:
            # next word may be a literal pool; accept as end
            break
    callees=sorted({'0x%08X'%tg(i) for i in range(i0,end) if (w[i]&0x0F000000)==0x0B000000})
    lits=set()
    for i in range(i0,end+40):
        if i<len(w) and (w[i]&0x0F7F0000)==0x051F0000:
            o=w[i]&0xfff;t=i*4+8+o
            if t+4<=len(b):
                v=struct.unpack('<I',b[t:t+4])[0]
                if 0x80000000<=v<0x90000000 and not(i0<=i<end and False):lits.add('0x%08X'%v)
    e=dict(s);e.update(version=a.version,runtime_addr='0x%08X'%ad,binary_offset_in_image='0x%X'%(ad-0x80000000+hs),extent_words=end-i0,extent_source=('seed' if 'end' in s else 'heuristic_first_unconditional_return'),
           callers=['0x%08X'%c for c in calls.get(ad,[])],callees=callees,referenced_globals_and_pool=sorted(lits)[:24])
    out.append(e)
json.dump(dict(format='dso2512g-symbols/1',version=a.version,body_sha_note='hash the image, see SUPPORTED_FIRMWARE.md',symbols=out),open(a.out,'w'),indent=1)
print('wrote',len(out),'symbols')
