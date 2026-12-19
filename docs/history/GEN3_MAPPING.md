# Generation III (V2.0.5-III) mapping for the command-channel port
Evidence level: **V** = read in the binary (community-reference region, runtime ≤0x800474F0), **I** = inferred, **P** = needs hardware. Address transfer V9B4→V2.0.5 uses normalized-instruction alignment (`tools/align_versions.py` + `tools/mapaddr.py`); it is a lead, never proof.

## Ring/buffer sizes in MOD V9B4 (S) — needed for safe re-implementation
| Object | Address | Size |
|---|---|---|
| TX ring (struct 0x81252868, storage 0x81242804) | | 0x10064 |
| RX ring (struct 0x812427F4, storage 0x81232790) | | 0x10064 |
| Line buffer 0x8122272C (+len word 0x81222728) | | 0x10064 (ends at RX storage) |
| TX staging buffer 0x81221728 | | 0x1000 |
| Key ring (struct 0x81221718, storage 0x812216F8) | | 0x20 |
Init: `ring_init(ring,storage,cap)` = 0x80000260 (stores storage/cap, head=tail=0).
The apparent `0x10063` compare in the line loop is the line-buffer bound, **not** an overflow. Our implementation must size buffers from these constants and bound every handler copy (handlers other than #KEY/#WAV2/#ECHO/#FB are unreviewed, so their copies are not assumed safe).

## Keyboard injection (S)
- Gen-III `take_key_event` = **0x80010DD0**: one-shot mailbox `key = *(u8*)(0x8009E2D8+5); *(u8*)(0x8009E2D8+5)=0; if (key && sysParm[0x142]) {key=0; sysParm[0x142]=0;} return key;` (sysParm = 0x801B1FB8). Producers of the mailbox byte: key-scan 0x80012764 and 0x8001A1E4.
- Callers (bl): **0x8000E72C, 0x800157B0, 0x8001FDFC** — they correspond to the three V9B4 callers (0x8000DF64, 0x80014BF8, 0x8001D41C) that MOD redirects to its wrapper `key_getter` 0x80024BB4 = `k = take_key_event(); if (k) return k; if (ring_nonempty(key_ring)) return ring_get_byte(key_ring); return 0`.
- Plan: same wrapper + same three call-site redirections; key codes 1..255 share the mailbox code space (P: code table per physical key must be mapped from the key-scan routine before exposing names).
- Note the sysParm[0x142] swallow rule: an injected key is also swallowed when that flag is set (inferred from the wrapper ordering; I).

## Main-loop and ISR hooks (I, from alignment)
- V9B4 `bl mod_service` at 0x80014E64 (main loop) → Gen-III candidate 0x80015A74 (inside the main loop around 0x800157A4/0x800154C0 firmware_main); USB OUT ISR state-2 call site 0x8001DCB8 → Gen-III 0x80020698; ISR function 0x8001DAC8 → 0x800204A8; usb_ep_write 0x8001D660 → 0x80020040. **Not yet read instruction-by-instruction in Gen-III.**
- Stock calls at the ISR state-2 site go to a different handler (V1.3.0C 0x8001CDDC/…); how Gen-III's CDC/HID/UVC modes are selected is untraced.

## Acquisition/state structures (S)
- Same settings struct as in stock V1.3.0C but **different layout**: base 0x8019D7A8 (V1.3.0C) vs 0x801B1FB8 (V2.0.5-III); MOD V9B4 relocated the base by +0x4000 (0x801A17A8) because of its code growth. Display-wave blocks: V1.3.0C base+0x5F0 / +0xAA6, V2.0.5 base+0x608 / +0xABE (0x801B25C0 / 0x801B2A76), each 0x4B6 B (S: spacing 0x4B6 in both; the 6-byte prefix then 2×300 samples is inferred from the #WAV2 reader, I).
- #WAV2 'header' = first 0x140 B of the settings struct in V9B4 (S). Gen-III struct is larger (flash record 0x158 B), so a Gen-III header must be defined by field, not copied blindly.
- capture_read_and_process (V2.0.5 0x8001747C ↔ V9B4 0x80016868) references base, dispA, dispB. Raw-sample blobs of #WAV2 modes 2/3 are MOD-added buffers (0x81257A94, 0x812543DC, 0x81252880) filled from hooks in modified capture code (fpga_read_samples V9B4 0x8000EF24 ↔ Gen-III 0x8000F7DC): **hook semantics not yet reconstructed**.

## Open (not done)
Three-way table beyond the anchors above, USB descriptor decoding, CDC init / class requests, full #FREEZE and #WAV2 mode-2/3 sources for Gen-III.
