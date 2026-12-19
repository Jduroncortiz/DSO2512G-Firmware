#!/usr/bin/env python3
"""Generate the Generation III (V2.0.5-III) extension payload + hash-validated manifest from the linked ELF.
usage: mk_gen3_patch.py --body STOCK_BODY.bin --elf g3.elf --bin g3_ext_full.bin --nm arm-none-eabi-nm --out-dir DIR
Every edited word is checked against its expected original value (hooks are exact `bl` encodings). Output is a CANDIDATE: NOT physically validated.
Design/evidence: reconstructed_firmware/gen3_pcb1011/PLACEMENT_STATUS.md. Layout (body offsets): new scatter table @TAB, extension image @TAB+0x80."""
import sys,struct,json,hashlib,subprocess,argparse,os
ap=argparse.ArgumentParser();ap.add_argument('--body',required=True);ap.add_argument('--elf',required=True);ap.add_argument('--bin',required=True)
ap.add_argument('--nm',default='arm-none-eabi-nm');ap.add_argument('--out-dir',required=True);a=ap.parse_args()
sha=lambda b:hashlib.sha256(b).hexdigest()
body=open(a.body,'rb').read()
_pin=json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'supported_bodies.json')))['bodies']
if not any(p['sha256']==sha(body) and p['length']==len(body) for p in _pin):sys.exit('REFUSED: body sha256 %s (len %#x) is not in patcher/supported_bodies.json; this tool only generates manifests for pinned bodies'%(sha(body),len(body)))
W=lambda ad:struct.unpack('<I',body[ad-0x80000000:ad-0x80000000+4])[0]
syms={}
for l in subprocess.check_output([a.nm,a.elf],text=True).split('\n'):
    p=l.split()
    if len(p)==3:syms[p[2]]=int(p[0],16)
need=['gen3_usb_bus_reset','gen3_usb_ep0','gen3_acq_refresh','gen3_service_tramp','gen3_usb_rx_isr','gen3_take_key','gen3_screen_enter','gen3_screen_backedge','__ext_image_end','__bss_start','__bss_end','__ext_end']
for n in need:
    if n not in syms:sys.exit('missing symbol '+n)
EXT=0x81209000;TAB=0x9F000;ORIG_LEN=len(body)
assert syms['gen3_service_tramp']==EXT,'trampoline must be the first text'
img=open(a.bin,'rb').read()
assert len(img)==syms['__ext_image_end']-EXT,(len(img),hex(syms['__ext_image_end']))
img+=bytes((-len(img))%16)
bss_len=(syms['__bss_end']-syms['__bss_start']+15)&~15
heap_base=syms['__ext_reserved_end']
if syms['__ext_end']>heap_base:sys.exit('extension exceeds reserved region')
if heap_base&7 or heap_base<=syms['__bss_end']-1:sys.exit('heap base unusable')
# original scatter table
s=(0x800000C0+W(0x800000C0))&0xFFFFFFFF;e=(0x800000C0+W(0x800000C4))&0xFFFFFFFF
orig=[struct.unpack('<4I',body[x-0x80000000:x-0x80000000+16]) for x in range(s,e,16)]
assert len(orig)==3 and [t[3] for t in orig]==[0x80000124,0x800000C8,0x8000014C],orig
src=0x80000000+TAB+0x80
tab=[(src,EXT,len(img),0x80000124),(0,syms['__bss_start'],bss_len,0x8000014C)]+orig
tabb=b''.join(struct.pack('<4I',*t) for t in tab);tabb+=bytes(0x80-len(tabb))
payload=tabb+img
bl=lambda at,to:0xEB000000|(((to-(at+8))>>2)&0xFFFFFF)
def isbl(at,to):return bl(at,to)
hooks=[(0x80015A74,0x80019E7C,syms['gen3_service_tramp'],'main-loop service hook (chains to original callee)'),
 (0x80020698,0x8001FC1C,syms['gen3_usb_rx_isr'],'USB ISR mode-2 RX: stock CDC echo replaced by ring push'),
 (0x8000E72C,0x80010DD0,syms['gen3_take_key'],'key consumer call site 1 (UI loop @0x8000E724)'),
 (0x800157B0,0x80010DD0,syms['gen3_take_key'],'key consumer call site 2 (main loop @0x800157A4)'),
 (0x8001FDFC,0x80010DD0,syms['gen3_take_key_usbscreen'],'key consumer call site 3 (USB-screen loop @0x8001FDF0): services transport, original consumer'),
 (0x8001FDE4,0x8001FE88,syms['gen3_usb_select_mode'],'USB screen: usb_set_mode(4) -> CDC selection'),
 (0x80020524,0x80004578,syms['gen3_usb_bus_reset'],'USB bus-reset branch (ISR): wrapper calls the original 0x80004578 then counts the reset for connection-epoch flushing'),
 (0x800205C8,0x800201D8,syms['gen3_usb_ep0'],'USB ISR EP0 branch: wrapper corrects RAM bulk-endpoint wMaxPacketSize for the live speed, then calls the original EP0 handler'),
 (0x8001589C,0x8001747C,syms['gen3_acq_refresh'],'COND_EQ:main-loop call site 1 of acquisition worker 0x8001747C (bleq): wrapper snapshots the stock buffers right after the call'),
 (0x80015A38,0x8001747C,syms['gen3_acq_refresh'],'COND_EQ:main-loop call site 2 of acquisition worker 0x8001747C (bleq)'),
 (0x8001FE3C,0x8001FE88,syms['gen3_usb_select_mode'],'USB helper (called from 0x8000E64C): usb_set_mode(4) -> CDC selection'),
 (0x80018D7C,0x8001FD7C,syms['gen3_screen_enter'],'B:R8 tail branch into the stock modal USB screen: save lr + settings[0x134], then continue into the original function'),
 (0x8001FE10,0x8001FDF0,syms['gen3_screen_backedge'],'B:R8 USB-screen loop back-edge: exits the screen (non-modal CDC, #MODE,LIVE) only when explicitly requested')]
edits=[]
def word(v):return struct.pack('<I',v).hex()
for at,old,new,note in hooks:
    assert abs(new-(at+8))<(1<<25),'bl out of range'
    cond=0xEB000000 if not note.startswith(('COND_EQ:','B:')) else (0x0B000000 if note.startswith('COND_EQ:') else 0xEA000000)   # conditional (bleq) call sites keep their condition
    mk=lambda to:(cond|(((to-(at+8))>>2)&0xFFFFFF))
    edits.append(dict(addr='0x%08X'%at,expect=word(mk(old)),new=word(mk(new)),note=note.replace('COND_EQ:','[conditional bleq, EQ preserved] ').replace('B:','[plain b, no link] ',1)))
newtab_start=0x80000000+TAB-0x800000C0;newtab_end=newtab_start+16*len(tab)
edits.append(dict(addr='0x800000C0',expect=word(W(0x800000C0)),new=word(newtab_start),note='scatter table start (relative to 0x800000C0): new 5-entry table'))
edits.append(dict(addr='0x800000C4',expect=word(W(0x800000C4)),new=word(newtab_end),note='scatter table end'))
assert W(0x80005350)==0x812088B0
edits.append(dict(addr='0x80005350',expect=word(0x812088B0),new=word(heap_base),note='C-library heap base moved above the extension region'))
edits.sort(key=lambda d:int(d['addr'],0))
os.makedirs(a.out_dir,exist_ok=True)
open(os.path.join(a.out_dir,'gen3_append.bin'),'wb').write(payload)
man=dict(format='dso2512g-patch/1',name='gen3-v205III-usb-cdc-key-extension',status='NOT_PHYSICALLY_VALIDATED',
 accepted_base_sha256=[sha(body)],orig_body_len=ORIG_LEN,
 append=dict(body_offset=hex(TAB),payload_file='gen3_append.bin',payload_sha256=sha(payload)),edits=edits,
 layout=dict(ext_end=hex(syms['__ext_end']),ext_reserved_end=hex(heap_base),ext_runtime=hex(EXT),ext_image_bytes=len(img),bss=[hex(syms['__bss_start']),hex(syms['__bss_end'])],heap_base=hex(heap_base),
  symbols={k:hex(v) for k,v in sorted(syms.items()) if k.startswith('gen3_') or k.startswith('__')}))
mp=os.path.join(a.out_dir,'gen3_v205III.manifest.json');json.dump(man,open(mp,'w'),indent=1)
# compute result hash by applying with the patcher itself, then store it
t=os.path.join(a.out_dir,'_tmp_patched.bin');r=os.path.join(a.out_dir,'_tmp_report.json')
here=os.path.dirname(os.path.abspath(__file__))
open(os.path.join(a.out_dir,'_base_body.bin'),'wb').write(body)
subprocess.check_call([sys.executable,'-I',os.path.join(here,'fwpatch.py'),'apply','--base',os.path.join(a.out_dir,'_base_body.bin'),'--manifest',mp,'--payload-dir',a.out_dir,'--out',t,'--report',r])
man['result_sha256']=sha(open(t,'rb').read());json.dump(man,open(mp,'w'),indent=1);print('manifest',mp,'edits',len(edits),'payload',len(payload),'result',man['result_sha256'][:16])
