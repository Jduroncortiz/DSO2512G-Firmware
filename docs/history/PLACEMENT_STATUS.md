# Code/RAM placement for V2.0.5-III — evidence and decision (supersedes the earlier "blocked" note)
Evidence classes (see community_release/EVIDENCE_CLASSES.md): S = identified in the stock binary by direct disassembly, R = reconstructed from disassembly, H = host-tested, I = inferred, U = unknown, HW = hardware-validated (nothing is). Legacy tag "V" in older text meant S and was renamed in R7.

## What limits extension (answer to "boot0, startup, memory, or patcher?")
| Candidate limit | Result |
|---|---|
| boot0 | **No limit** (S): copies `hdr[0x10]-0x20` bytes from slot+0x20 to 0x80000000 with a chunked SPI loop (boot0 0x1EF8–0x1F04), no size compare, jumps to 0x80000000 (r5). No checksum/signature (earlier finding). |
| Flash partition | Primary slot 0x30000 up to the udisk slot 0x170000 ⇒ image (hdr+body) ≤ 0x140000 B (I, from FLASH_LAYOUT; udisk slot 0x170000..0x2B0000 same size). Current image 0x9E400 ⇒ ≤ 0xA1C00 B available. |
| Physical SDRAM | 32 MB at 0x80000000–0x82000000 (S: boot0 dram param block {base 0x80000000, size 0x20 MB, clk 0x9C}, `0xD7C`; sys stack top 0x82000000). |
| Application startup | **Constrains where, not whether.** Scatter table (S, walker 0x80000094): entries {src,dst,size,func}; entry0 copy 0x8009E094→0x8009E858 (0x2BC), entry1 decompress →0x8009E094..0x8009E858 (0x7C4), entry2 zero 0x8009E858..0x812088B0. Anything in the image tail after 0x8009E3E0 is overwritten/zeroed, so the extension cannot *run in place*. |
| Patcher | Was body-only/in-place; now needs a header size-field edit (added, see patcher). |

## Chosen mechanism (verified feasible, not yet validated on hardware)
1. Append the extension image (payload 4128 B, 11 edits in the current patch) after the original body (flash offset beyond 0x9E3E0, placed at ≥0x8009EB14 so no earlier scatter entry overwrites it) and update the header size field (hdr+0x10).
2. Relocate the scatter table: new table at an address ≥0x8009EB14 inside the appended area = {ext copy entry} + the 3 original entries; patch the two relative words at 0x800000C0/0x800000C4 (S: table = 0x800000C0 + W). The new first entry uses the **original** copy handler 0x80000124 (r0=src,r1=dst,r2=size, V) and runs before any original entry; the zero-fill is last, so the table is not consumed after it is wiped.
3. Destination **0x81209000** (just above ZI end 0x812088B0, 4 KB aligned), region length **0x8000 (32 KiB, 0x81209000-0x81211000; was 16 KiB until R6, enlarged in R7 for the #WAV3 snapshot buffer)**: code+rodata (4.0 KB), then bss zeroed by an extra scatter entry (current bss 0x81209FA0-0x8120BAA8; total ≈10.9 KB).
4. Move the C-library heap above the extension: the heap base comes from the stub at 0x80005348 (`ldr r0,=0x812088B0; bx lr`, V) → patch literal at 0x80005350 to 0x8120D000. Evidence: lib init 0x80000A9E/0x80000B74 (thumb) takes base from it and later extends toward current sp (0x80000B8C); malloc=0x80000208 and free=0x8000026A are real armlib heap routines (S), free has 5 callers (S), so **heap use is not excluded** — moving its base is what removes the assumption.

## Other facts established
- MMU (S, 0x8001D5DC): 16 KB L1 table at 0x800A0000 (inside ZI), identity sections: 0–0x7FFFFFFF and 0x80000000+ uncached (attr 0), then SDRAM 0x80000000–0x82000000 attr 2 (C=1,B=0 ⇒ **write-through cacheable**). MMU/I/D-cache are enabled late (0x8001D68C–0x8001D694), after scatter load. ⇒ the startup copy needs **no cache maintenance** (caches off); runtime code that stores code later would need I-cache invalidate (not planned). Write-through D-cache means DMA reads see CPU writes; DMA/FIFO writes into cached SDRAM would need invalidate (USB uses FIFO registers, see transport notes).
- Stacks (S): und 0x81FB5000, abt 0x81FC1800, irq 0x81FDA800, fiq 0x81FE7000, svc 0x81FF3800, sys 0x82000000 (spacing ≥0xC800); the extension (0x81209000–0x8120D000) is ≥6 MB below the lowest stack.
- Literal census (S, whole body): no pointer literal into 0x812088B0..0x81F00000 except the heap-base stub; one immediate `mov r0,#0x81000000` at 0x8001EBBC is passed as an *address* to a dump-style routine 0x8001EA58 (len 0x48) ⇒ **0x81000000 is read by the application (U: what it is)**; the extension region deliberately avoids 0x81000000–0x81000048.
- Not established (U): runtime heap high-water mark, whether DMA writes into other regions above ZI, interrupt-time stack depth. Placement above ZI + moved heap base is chosen precisely so these do not matter for the extension.
## Compared options
| Option | Verdict |
|---|---|
| Extend original app in place (append) | Invalid for *execution* (tail overwritten/zeroed). |
| Verified-unused interior regions | None proven; rejected. |
| Load separate extension into SDRAM at start (scatter copy) | **Chosen**: uses original loader, no flash read code needed, runs before caches/MMU. |
| Replace original routines | Only for hooks (key mailbox consumer unchanged; main-loop hook = one call site). |
Persistent data: extension stores nothing in flash (no new flash writes).
