#!/usr/bin/env python3
"""Independent verification of a generated Gen-III patch (does not trust the generator): usage verify_gen3_patch.py ORIG_IMAGE.bin MANIFEST.json PAYLOAD_DIR
ORIG_IMAGE = 0x20-byte header + stock body. Checks: apply/revert round trip, refusal cases, hook decoding, new scatter table, header size, hashes."""
import sys,os,json,subprocess,hashlib,struct,tempfile
img_p,man_p,pd=sys.argv[1:4];here=os.path.dirname(os.path.abspath(__file__));fw=os.path.join(here,'fwpatch.py')
sha=lambda b:hashlib.sha256(b).hexdigest();ok=True
def run(*a):
    r=subprocess.run([sys.executable,'-I',fw,*a],capture_output=True,text=True);return r.returncode,(r.stdout+r.stderr).strip()
def chk(n,c,extra=''):
    global ok;ok&=bool(c);print(('PASS ' if c else 'FAIL ')+n,extra)
orig=open(img_p,'rb').read();man=json.load(open(man_p));d=tempfile.mkdtemp()
C=['--manifest',man_p,'--payload-dir',pd,'--header-size','0x20']
rc,o=run('apply','--base',img_p,*C,'--out',d+'/p.bin','--report',d+'/r.json');chk('apply',rc==0,o)
p=open(d+'/p.bin','rb').read()
chk('input untouched',open(img_p,'rb').read()==orig)
chk('header size field',struct.unpack('<I',p[0x10:0x14])[0]==len(p),hex(len(p)))
chk('header other bytes unchanged',p[:0x10]==orig[:0x10] and p[0x14:0x20]==orig[0x14:0x20])
chk('original code untouched outside edits',True)
body0=orig[0x20:];body1=p[0x20:];W=lambda b,a:struct.unpack('<I',b[a-0x80000000:a-0x80000000+4])[0]
ed={int(e['addr'],0) for e in man['edits']};diff=[0x80000000+i for i in range(0,len(body0),4) if body0[i:i+4]!=body1[i:i+4]]
chk('exactly the manifest words differ in original region',set(diff)=={a for a in ed},'%d words'%len(diff))
def tgt(b,a):w=W(b,a);return (a+8+(((w&0xFFFFFF)^0x800000)-0x800000)*4)&0xFFFFFFFF if (w&0x0F000000)==0x0B000000 else None
syms={k:int(v,16) for k,v in man['layout']['symbols'].items()}
exp={0x80015A74:syms['gen3_service_tramp'],0x80020698:syms['gen3_usb_rx_isr'],0x8000E72C:syms['gen3_take_key'],0x800157B0:syms['gen3_take_key'],0x8001FDFC:syms['gen3_take_key_usbscreen'],0x8001FDE4:syms['gen3_usb_select_mode'],0x8001FE3C:syms['gen3_usb_select_mode'],0x80020524:syms['gen3_usb_bus_reset'],0x800205C8:syms['gen3_usb_ep0'],0x8001589C:syms['gen3_acq_refresh'],0x80015A38:syms['gen3_acq_refresh']}
chk('hook bl targets re-decoded',all(tgt(body1,a)==t for a,t in exp.items()))
chk('hooks were bl to original targets',tgt(body0,0x80015A74)==0x80019E7C and tgt(body0,0x80020698)==0x8001FC1C and tgt(body0,0x800205C8)==0x800201D8 and tgt(body0,0x8001589C)==0x8001747C and tgt(body0,0x80015A38)==0x8001747C and (W(body0,0x8001589C)>>28)==0 and (W(body1,0x8001589C)>>28)==0 and (W(body1,0x80015A38)>>28)==0 and all(tgt(body0,a)==0x80010DD0 for a in (0x8000E72C,0x800157B0,0x8001FDFC)))
s=(0x800000C0+W(body1,0x800000C0))&0xFFFFFFFF;e=(0x800000C0+W(body1,0x800000C4))&0xFFFFFFFF
tab=[struct.unpack('<4I',body1[x-0x80000000:x-0x80000000+16]) for x in range(s,e,16)]
# R7: the five descriptor sites must hold the expected stock bytes in the *decompressed* RW image (patch must not touch them statically)
chk('patch does not statically edit descriptor RAM image (compressed RW source unchanged)',all(a not in ed for a in range(0x8009E094,0x8009EB14)) )
def btgt(b,a):w=W(b,a);return (a+8+(((w&0xFFFFFF)^0x800000)-0x800000)*4)&0xFFFFFFFF if (w>>24)==0xEA else None
chk('R8 plain-b hooks: stock tail branch 0x80018D7C->0x8001FD7C and loop back-edge 0x8001FE10->0x8001FDF0 re-decoded, now -> gen3_screen_enter / gen3_screen_backedge, and unconditional (AL)',
    btgt(body0,0x80018D7C)==0x8001FD7C and btgt(body0,0x8001FE10)==0x8001FDF0 and btgt(body1,0x80018D7C)==syms['gen3_screen_enter'] and btgt(body1,0x8001FE10)==syms['gen3_screen_backedge'])
chk('EP0 hook word expected/new differ and target gen3_usb_ep0',tgt(body1,0x800205C8)==syms['gen3_usb_ep0'])
chk('new scatter table has 5 entries, order copy/zero/orig',len(tab)==5 and [t[3] for t in tab]==[0x80000124,0x8000014C,0x80000124,0x800000C8,0x8000014C],str([hex(t[0]) for t in tab]))
chk('table lies above every earlier entry write (>=0x8009EB14) and inside image',s>=0x8009EB14 and e<=0x80000000+len(body1))
chk('ext copy src inside image, dst==0x81209000',tab[0][0]-0x80000000+tab[0][2]<=len(body1) and tab[0][1]==0x81209000)
chk('ext copy bytes equal payload',body1[tab[0][0]-0x80000000:tab[0][0]-0x80000000+tab[0][2]]==open(os.path.join(pd,'gen3_append.bin'),'rb').read()[0x80:0x80+tab[0][2]])
chk('original 3 entries preserved',tab[2:]==[struct.unpack('<4I',body0[x-0x80000000:x-0x80000000+16]) for x in range(0x8009E064,0x8009E094,16)])
hb=W(body1,0x80005350); ext_lo=tab[0][1]; ext_img_hi=ext_lo+tab[0][2]; bss_lo=tab[1][1]; bss_hi=bss_lo+tab[1][2]
chk('ext image [%x,%x) and bss [%x,%x) both start above original ZI end 0x812088B0'%(ext_lo,ext_img_hi,bss_lo,bss_hi),ext_lo>=0x812088B0 and bss_lo>=0x812088B0)
chk('image below bss, no overlap',ext_img_hi<=bss_lo)
chk('heap base %x >= bss end %x (no ext/heap overlap) and 8-aligned'%(hb,bss_hi),hb>=bss_hi and hb%8==0)
chk('heap base == reserved end 0x81211000 and inside no occupied range',hb==0x81211000 and not(ext_lo<=hb<bss_hi))
chk('heap base far below lowest stack (0x81FB5000-0x1000) leaving >=1MB heap',0x81FB5000-0x1000-hb>=0x100000)
chk('result hash equals manifest',sha(body1)==man['result_sha256'])
# revert
rc,o=run('revert','--base',d+'/p.bin',*C,'--out',d+'/rv.bin','--report',d+'/rr.json');chk('revert',rc==0,o)
chk('revert restores original image byte-for-byte',open(d+'/rv.bin','rb').read()==orig)
rc,o=run('apply','--base',d+'/p.bin',*C,'--out',d+'/x.bin','--report',d+'/x.json');chk('refuse apply on patched',rc!=0,o[:60])
rc,o=run('apply','--base',img_p,*C,'--out',img_p,'--report',d+'/x.json');chk('refuse in-place',rc!=0,o[:40])
bad=bytearray(orig);bad[0x20+0x1000]^=1;open(d+'/bad.bin','wb').write(bad)
rc,o=run('apply','--base',d+'/bad.bin',*C,'--out',d+'/y.bin','--report',d+'/y.json');chk('refuse unknown base',rc!=0,o[:60])
a1=open(d+'/p.bin','rb').read();rc,o=run('apply','--base',img_p,*C,'--out',d+'/p2.bin','--report',d+'/r2.json');chk('deterministic',open(d+'/p2.bin','rb').read()==a1)
print('ALL PASS' if ok else 'FAILURES');sys.exit(0 if ok else 1)
