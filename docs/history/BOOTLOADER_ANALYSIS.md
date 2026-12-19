# boot0 flow (V; from disassembly of the 0x3000-byte boot image)
1. Read 32 B @0x30000. If hdr[4..11]=="eGON.EXE" (factory-fresh image) provisioning runs: lock[i]=UID[i]^"Dso_seed"[i] (UID = SPI flash 64-bit unique ID, cmd 0x4B + 4 dummy bytes, 8 bytes in order), lock[8..10]={0,0x28,0}; write 11 B to 0xF000 and FF*8 over hdr[0..7].
2. Always: read lock @0xF000 and require lock[0..7]==UID[i]^key[i]; mismatch → LCD filled 0xFFE0 and hang. ⇒ images are bound to the flash chip; donor flash images need their own lock block.
3. fn 0x270C==0x46 clears lock[8]. If lock[8]==0x5D boot from 0x170000 else 0x30000.
4. Copy (hdr size − 0x20) bytes from header+0x20 to 0x80000000, clean caches, jump.
**No checksum, signature or decryption of the application** (header fields +0x0C and first 8 bytes unexamined). A corrupted byte in the app region would therefore be executed unchecked. That is a possible contributor to restart / missing-waveform symptoms after flashing a damaged image, but **no cause has been established** (no hardware evidence).
Watchdog: app starts it (code 0xB) and feeds via a 2 s software timer (timeout not verified, P).
