#!/usr/bin/env python3
"""Deterministic, hash-validated firmware patcher (stdlib only). Operates on COPIES; never modifies its input.
  fwpatch.py apply  --base BODY.bin --manifest M.json --out OUT.bin --report R.json [--header-size 0]
  fwpatch.py revert --base PATCHED.bin --manifest M.json --out OUT.bin --report R.json
  fwpatch.py check  --base FILE.bin --manifest M.json            (prints which state the file is in)
Manifest (JSON): {"format":"dso2512g-patch/1","name":..,"status":"NOT_PHYSICALLY_VALIDATED",
  "accepted_base_sha256":[body hashes], "result_sha256":"..." (optional but required for 'revert' acceptance),
  "edits":[{"addr":"0x8001xxxx","expect":"hex","new":"hex","note":".."}]}
Optional "append":{"body_offset":"0x9E3E0","payload_file":"x.bin","payload_sha256":".."}: body is zero-padded to body_offset and the payload appended
(manifest "orig_body_len" must equal the input body length); with --header-size N the u32 at header+0x10 is rewritten to N+len(new body) (original
value must equal N+orig_body_len). 'revert' removes the appended bytes again and restores the header field.
Addresses are runtime (0x80000000 + offset into the BODY). --header-size N skips an N-byte image header and hashes/patches only the body.
Refuses: unknown base hash, expect-bytes mismatch, overlapping/out-of-range edits, out path equal to base, already-patched input. Output is byte-reproducible."""
import sys,json,hashlib,argparse,os
def sha(b):return hashlib.sha256(b).hexdigest()
def load_manifest(p):
    m=json.load(open(p))
    if m.get('format')!='dso2512g-patch/1':sys.exit('bad manifest format')
    ed=[]
    for e in m['edits']:
        a=int(e['addr'],0)-0x80000000;x=bytes.fromhex(e['expect']);n=bytes.fromhex(e['new'])
        if len(x)!=len(n) or not x:sys.exit('edit %s: expect/new length mismatch or empty'%e['addr'])
        ed.append((a,x,n,e))
    ed.sort(key=lambda t:t[0])
    for (a,x,_,_),(b,_,_,_) in zip(ed,ed[1:]):
        if a+len(x)>b:sys.exit('overlapping edits at 0x%X'%(a+0x80000000))
    return m,ed
def main():
    ap=argparse.ArgumentParser();ap.add_argument('cmd',choices=['apply','revert','check']);ap.add_argument('--base',required=True);ap.add_argument('--manifest',required=True)
    ap.add_argument('--out');ap.add_argument('--payload-dir',default='.');ap.add_argument('--report');ap.add_argument('--header-size',type=lambda s:int(s,0),default=0);a=ap.parse_args()
    ap2=a  # noqa
    m,ed=load_manifest(a.manifest);raw=open(a.base,'rb').read();hs=a.header_size;hdr,body=raw[:hs],bytearray(raw[hs:]);h=sha(bytes(body))
    for (o,x,n,e) in ed:
        if o+len(x)>len(body):sys.exit('edit 0x%X beyond body (%d bytes)'%(o+0x80000000,len(body)))
    app=m.get('append');ob=m.get('orig_body_len')
    state_orig=all(bytes(body[o:o+len(x)])==x for o,x,n,e in ed);state_new=all(bytes(body[o:o+len(n)])==n for o,x,n,e in ed)
    if a.cmd=='check':
        print('sha256(body)=%s base_accepted=%s state=%s'%(h,h in m['accepted_base_sha256'],'ORIGINAL' if state_orig else 'PATCHED' if state_new else 'UNKNOWN'));return
    if not a.out or not a.report:sys.exit('--out and --report required')
    if os.path.abspath(a.out)==os.path.abspath(a.base):sys.exit('refusing in-place modification')
    if a.cmd=='apply':
        if h not in m['accepted_base_sha256']:sys.exit('REFUSED: base body sha256 %s not in accepted list'%h)
        if not state_orig:sys.exit('REFUSED: expected original bytes not present (already patched or different build)')
        for o,x,n,e in ed:body[o:o+len(n)]=n
    else:
        if not state_new:sys.exit('REFUSED: patched bytes not present')
        if m.get('result_sha256') and h!=m['result_sha256']:sys.exit('REFUSED: patched body hash differs from manifest result_sha256')
        for o,x,n,e in ed:body[o:o+len(x)]=x
    if app:
        bo=int(app['body_offset'],0);pl=open(os.path.join(a.payload_dir,app['payload_file']),'rb').read()
        if sha(pl)!=app['payload_sha256']:sys.exit('REFUSED: payload sha256 mismatch')
        if hs:
            osz=int.from_bytes(hdr[0x10:0x14],'little')
            if a.cmd=='apply':
                if osz!=hs+ob:sys.exit('REFUSED: header size field %#x != %#x'%(osz,hs+ob))
            elif osz!=hs+bo+len(pl):sys.exit('REFUSED: header size field does not match patched layout')
        if a.cmd=='apply':
            if len(body)!=ob:sys.exit('REFUSED: body length %d != orig_body_len %d'%(len(body),ob))
            body+=bytes(bo-len(body))+pl
            if hs:hdr=hdr[:0x10]+(hs+len(body)).to_bytes(4,'little')+hdr[0x14:]
        else:
            if bytes(body[bo:bo+len(pl)])!=pl or len(body)!=bo+len(pl):sys.exit('REFUSED: appended payload not present as expected')
            del body[ob:]
            if hs:hdr=hdr[:0x10]+(hs+ob).to_bytes(4,'little')+hdr[0x14:]
    out=hdr+bytes(body);open(a.out,'wb').write(out)
    rep=dict(tool='fwpatch/1',command=a.cmd,manifest=os.path.basename(a.manifest),manifest_sha256=sha(open(a.manifest,'rb').read()),input_body_sha256=h,output_body_sha256=sha(bytes(body)),
        header_bytes_preserved=hs,edits=[dict(addr=e['addr'],expect=e['expect'],new=e['new'],note=e.get('note','')) for _,_,_,e in ed],
        status=m.get('status','NOT_PHYSICALLY_VALIDATED'),warning='Generated candidate: NOT physically validated, NOT flash-ready.')
    json.dump(rep,open(a.report,'w'),indent=1);print(a.cmd,'ok',h[:12],'->',rep['output_body_sha256'][:12])
main()
