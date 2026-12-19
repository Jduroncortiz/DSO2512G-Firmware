# Programmer capability assessment — CH341B + AsProgrammer v2.1.2 (documentation-based; **CH341B/flashrom compatibility is PROVISIONAL** until the actual programmer, driver and software configuration are tested)
Sources: AsProgrammer feature description of the maintained fork (github.com/therealdreg/asprogrammer-dregmod), flashrom documentation/mailing list, Gerrit review of W25Q32JV support (tested with a CH341A). v2.1.2 itself has not been inspected; the operator checks below settle each row. A GUI start-address field is NOT evidence of addressed programming.

| Required operation | AsProgrammer (as documented) | flashrom + ch341a_spi (Windows build) |
|---|---|---|
| Read-only identification, status register | Yes (Identify; status-register read in a menu of the fork — confirm in v2.1.2) | Yes (probe; `--wp-status` in current versions) |
| Full-chip read | Yes | Yes (`-r`) |
| Explicit addressed 4 KiB sector erase | **Not documented. Treat as NO** (only "Erase IC" = whole chip) | Yes: erases only blocks that differ inside the included region (erase function per block is printed with `-V`) |
| Addressed page programming | **Not documented. Treat as NO** (writes the whole editor buffer; "Start address" affects reads only) | Yes, per region (`-l layout -i region -w image`) |
| Reliable BUSY polling | Documented: chip polled after each page | Yes (WIP polling in the SPI layer) |
| Sector read-back verification | No (whole-chip Verify only) | Yes (verifies included regions; `-N`) |
| Whole-chip verification without implicit chip erase | Yes (Verify IC reads and compares) | Yes (`-v`) |
| Write on an erased/blank chip | Yes: Erase IC, Program IC, Verify IC | yes |

Conclusion (documentation level): AsProgrammer is adequate for the NON-DESTRUCTIVE session (identify, full reads, compare) and for programming a SPARE (blank) chip. Selective in-circuit programming with it is **not established** (the documentation shows only a chip erase and a Program that does not erase; capability is unconfirmed, not proven absent). A full "Erase IC + Program IC + Verify IC" would wipe the lock block, calibration and sysParm until the rewrite completes (a power loss mid-write = loss of the unit-specific data, recoverable only from the backup). It is not recommended and not part of the procedure. No new programmer is needed: the existing CH341B is supported by flashrom (`ch341a_spi`), including W25Q32 devices (mailing-list log: "Found Winbond flash chip W25Q32.V (4096 kB, SPI) on ch341a_spi", and a reviewed W25Q32JV entry tested with a CH341A).

## Candidate alternative for the in-circuit stage (PROVISIONAL): flashrom (Windows build) with a region layout
Status: provisional. Reports of flashrom working with W25Q32 on a CH341A do not show that THIS CH341B, driver and flashrom build work, nor that it erases only the intended sectors. Nothing downstream may rely on it until stage 3 on a spare chip passes.
Caveats to settle before use (operator decisions, nothing is done by us):
1. **Driver**: Windows builds of flashrom talk to the CH341 through libusb; this normally needs the CH341A (USB 1A86:5512) bound to WinUSB/libusb-compatible driver (e.g. with Zadig) instead of the WCH driver AsProgrammer uses. That is a driver replacement: reversible but it breaks AsProgrammer until the WCH driver is restored. Use a separate PC/VM/port or accept the swap. Not authorized by this document.
2. Version: current release with W25Q32JV (id EF4016) in its table; check `flashrom -p ch341a_spi -L` lists "W25Q32JV".
3. The assumption "only differing blocks inside the included region are erased and written" is flashrom's documented layout behaviour but **must be confirmed on the spare chip** (stage 3 below) using the `-V` log and a whole-chip read-back before touching the instrument.
Layout file for R8 (changed range 0x30000-0xD0CA0 → whole sectors 0x30000-0xD0FFF): `00030000:000d0fff app`. Command shape (stage 4, only after authorization): `flashrom -p ch341a_spi -c "W25Q32.V" -l app.layout -i app -w FULL_IMAGE.bin -V` (chip name per the probe output).
## Operator checks that settle this table (all read-only)
A. In AsProgrammer 2.1.2: list every menu/button/option: is there any "erase sector/block", "start address for write", "write range"? Is there a status-register read? (Screenshot or text list.)  B. With flashrom: `flashrom -p ch341a_spi` (probe only) on the spare chip, then `--wp-status`, then a read `-r spare.bin`. Do not run `-w`/`-E` on the instrument.
## Fallback without a driver change (only if the operator rejects the driver swap)
A small script on the existing `CH341DLL.DLL` (CH341StreamSPI4) that implements: JEDEC/RDSR, 4 KiB erase (0x20), page program (0x02) with WIP polling, sector read-back. Not written: it would be new, hardware-untested infrastructure; request it explicitly if flashrom is unacceptable.
