#!/usr/bin/env python3
"""V10-R19 application-level image tool (OFFLINE CANDIDATE ONLY).
Builds the 32-byte stock '.EXE' application header + flat body that boot0 reads from flash 0x30000 (layout verified against the stock image, see docs/V10_BOOT_AND_MEMORY_LAYOUT.md).
NOT HARDWARE VALIDATED, NOT AUTHORIZED FOR INSTALLATION. Produces NO full-flash image, touches NO bootloader/lock block, writes NO programmer script.
Modes:
  make_app_image.py build BODY.bin OUTDIR [--elf X.elf] --local-stock-derived   write OUTDIR/app_candidate.bin + manifest (OUTDIR name must contain LOCAL_ONLY)
  make_app_image.py verify IMAGE.bin [--body BODY.bin]                           re-check an image (header, size, extent, alignment)
  make_app_image.py selftest STOCK_BODY STOCK_IMAGE                              rebuild the stock header from the stock body and compare byte-for-byte (local only)
"""
import sys, os, struct, hashlib, json, subprocess
HDR = 0x20; MAX_IMAGE = 0x140000          # primary slot 0x030000..0x170000 (secondary slot starts at 0x170000); stock image is 0x9E400
LOAD = 0x80000000; DRAM = 0x02000000; STOCK_FIELD_0C = 3   # u32 at +0x0C: ignored by boot0 (stock value 3)
BANNER = "NOT HARDWARE VALIDATED / NOT AUTHORIZED FOR INSTALLATION"
SYNTHETIC_SENTINEL = b"DSO2512G-SYNTHETIC-LCD-PLACEHOLDER-NOT-FOR-RELEASE"   # see tools/make_stub_lcd_init.py
REFUSE_SYNTHETIC = "refusing: image/body was linked with the SYNTHETIC placeholder LCD table (source-only CI build); it can never be packaged or verified as a candidate"
def header(body_len):
    return b'\xff' * 8 + b'.EXE' + struct.pack('<II', STOCK_FIELD_0C, body_len + HDR) + b'EXEC' + b'\0' * 8
def check_header(img):
    errs = []
    if len(img) < HDR + 4: return ['image too short']
    if img[:8] != b'\xff' * 8: errs.append('bytes 0..7 must be FF')
    if img[8:12] != b'.EXE': errs.append('magic .EXE missing')
    if img[4:12] == b'eGON.EXE': errs.append('header bytes 4..11 == eGON.EXE: boot0 (0x1F8..0x24C) takes its lock-block PROGRAMMING path for this magic; refused')
    if img[0x14:0x18] != b'EXEC': errs.append('magic EXEC missing')
    if img[0x18:0x20] != b'\0' * 8: errs.append('reserved bytes 0x18..0x1F not zero')
    size = struct.unpack_from('<I', img, 0x10)[0]
    if size != len(img): errs.append('size field %#x != image length %#x' % (size, len(img)))
    if len(img) > MAX_IMAGE: errs.append('image %#x exceeds primary slot extent %#x' % (len(img), MAX_IMAGE))
    if len(img) % 4: errs.append('image length not word aligned')
    if len(img) - HDR > DRAM: errs.append('body larger than 32 MiB DRAM')
    return errs
def elf_checks(elf):
    out = subprocess.run(['arm-none-eabi-nm', elf], capture_output=True, text=True, check=True).stdout
    sym = {l.split()[2]: int(l.split()[0], 16) for l in out.splitlines() if len(l.split()) == 3}
    errs = []
    if sym.get('_start') != LOAD: errs.append('_start is %s, boot0 jumps to %#x' % (hex(sym.get('_start', 0)), LOAD))
    if sym.get('__image_end', 1 << 40) > sym.get('__exc_stacks_low', 0): errs.append('image/bss/ttb overlaps stacks')
    if sym.get('__ttb', 1) & 0x3FFF: errs.append('TTB not 16 KiB aligned')
    return errs, sym
def main(a):
    if len(a) < 2 or a[0] not in ('build', 'verify', 'selftest'): print(__doc__); return 2
    if a[0] == 'selftest':
        body = open(a[1], 'rb').read(); img = open(a[2], 'rb').read()
        ok = header(len(body)) + body == img; print('selftest: header+body %s stock image' % ('==' if ok else '!=')); return 0 if ok else 1
    if a[0] == 'verify':
        img = open(a[1], 'rb').read()
        if SYNTHETIC_SENTINEL in img: print(REFUSE_SYNTHETIC); return 3
        e = check_header(img)
        if '--body' in a and img[HDR:] != open(a[a.index('--body') + 1], 'rb').read(): e.append('body differs')
        print('\n'.join(e) if e else 'verify OK (%d bytes) -- ' % len(img) + BANNER); return 1 if e else 0
    if '--local-stock-derived' not in a: print('refusing: pass --local-stock-derived (the body embeds stock-derived tables; output is local-only)'); return 2
    body = open(a[1], 'rb').read(); out = a[2]
    if SYNTHETIC_SENTINEL in body: print(REFUSE_SYNTHETIC); return 3
    if 'LOCAL_ONLY' not in os.path.basename(os.path.abspath(out)): print('refusing: OUTDIR name must contain LOCAL_ONLY'); return 2
    body += b'\0' * (-len(body) % 4); img = header(len(body)) + body; errs = check_header(img); extra = {}
    if '--elf' in a:
        e2, sym = elf_checks(a[a.index('--elf') + 1]); errs += e2; extra = {k: hex(v) for k, v in sym.items() if k in ('_start', '__bss_start', '__bss_end', '__ttb', '__image_end', '__exc_stacks_low', '__stack_top')}
    if errs: print('\n'.join(errs)); return 1
    os.makedirs(out, exist_ok=True); p = os.path.join(out, 'app_candidate.bin'); open(p, 'wb').write(img)
    m = {'status': BANNER, 'contains_stock_derived_tables': True, 'distributable': False, 'bytes': len(img), 'body_bytes': len(body), 'flash_offset': '0x30000', 'flash_extent_max': hex(MAX_IMAGE),
         'load_entry': hex(LOAD), 'sha256': hashlib.sha256(img).hexdigest(), 'body_sha256': hashlib.sha256(body).hexdigest(), 'symbols': extra,
         'note': 'application-level region only; boot0, lock block (0x00F000), settings 0x2B0000, calibration 0x2B1000 and saved-image area are NOT part of it'}
    json.dump(m, open(os.path.join(out, 'app_candidate.manifest.json'), 'w'), indent=1); open(os.path.join(out, 'README_NOT_FOR_INSTALLATION.txt'), 'w').write(BANNER + '\nLocal only: embeds stock-derived tables. Do not distribute. No flashing script is provided.\n')
    print('wrote', p, len(img), 'bytes -- ' + BANNER); return 0
sys.exit(main(sys.argv[1:]))
