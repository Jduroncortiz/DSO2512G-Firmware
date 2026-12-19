#!/usr/bin/env python3
"""Shared offline validators for DSO2512G (PCB V10.1.1-III) 4 MiB flash images (R8.1). Pure standard library; no hardware access.
Three artifacts are kept apart everywhere:
  1. historical immutable reference firmware (pinned by hash in patcher/supported_flash_baseline.json; the historical donor file is only used by the separate baseline-verification operation),
  2. the CURRENT verified pre-programming backup of the actual instrument (may differ from the donor in sysParm, records, unit bytes, calibration, tables, FAT data),
  3. the patched programmable candidate (built FROM the current backup)."""
import hashlib, json, os, struct
HERE = os.path.dirname(os.path.abspath(__file__))
BASELINE = json.load(open(os.path.join(HERE, "..", "patcher", "supported_flash_baseline.json")))
FLASH_LEN = BASELINE["flash_length"]
sha = lambda b: hashlib.sha256(bytes(b)).hexdigest()


class Refused(Exception):
    pass


def need(cond, msg):
    if not cond:
        raise Refused(msg)


def boot0_checksum_ok(b):
    if b[4:12] != b"eGON.BT0":
        return False
    n = struct.unpack_from("<I", b, 0x10)[0]
    if n != 0x3000:
        return False
    w = list(struct.unpack("<%dI" % (n // 4), bytes(b[:n]))); stored = w[3]; w[3] = 0x5F0A6C39
    return sum(w) & 0xFFFFFFFF == stored


def validate_instrument_image(b, who="image"):
    """Strict validation of a full 4 MiB instrument read against the supported immutable baseline and the verified layout.
    Mutable regions are NOT compared. Returns a dict of facts; raises Refused on anything unsupported."""
    need(len(b) == FLASH_LEN, "%s: must be exactly 4 MiB (is %d bytes)" % (who, len(b)))
    need(boot0_checksum_ok(b), "%s: boot0 (eGON.BT0) missing or BROM checksum wrong" % who)
    need(sha(b[:0x3000]) == BASELINE["boot0"]["sha256"], "%s: boot0 is not the supported V10.1.1-III boot0 (incompatible hardware revision?)" % who)
    h = bytes(b[0x30000:0x30020]); ref = bytes.fromhex(BASELINE["app_header"]["hex"])
    need(h[8:12] == b".EXE" and h[0x14:0x18] == b"EXEC", "%s: application header markers missing" % who)
    need(h[:0x10] == ref[:0x10] and h[0x14:] == ref[0x14:], "%s: application header differs from the supported header (outside the size field)" % who)
    need(struct.unpack_from("<I", h, 0x10)[0] == BASELINE["app_header"]["size_field"], "%s: application size field is not the supported stock value (already patched, or other firmware)" % who)
    lo, hi = BASELINE["app_body"]["range"]
    need(sha(b[lo:hi]) == BASELINE["app_body"]["sha256"], "%s: application body is not the supported V2.0.5-III body (unknown firmware refused)" % who)
    elo, ehi = BASELINE["erased_required"]
    need(set(b[elo:ehi]) <= {0xFF}, "%s: flash [%#x,%#x) behind the application is not erased" % (who, elo, ehi))
    lk = BASELINE["lock_block"]
    need(b[lk["offset"] + lk["boot_source_flag_index"]] != lk["refuse_if_flag"], "%s: lock block selects the secondary slot (0x170000); a candidate in 0x30000 would not run" % who)
    need(any(x != 0xFF for x in b[lk["offset"]:lk["offset"] + 8]), "%s: lock block bytes are blank (not a read of a working instrument)" % who)
    return dict(sha256=sha(b), boot0_sha256=BASELINE["boot0"]["sha256"], app_body_sha256=BASELINE["app_body"]["sha256"])


def region_report(b, ref):
    """Per-region difference counts of image b versus a reference image (both 4 MiB). Class from the baseline json."""
    out = []
    for r in BASELINE["regions"]:
        lo, hi = r["range"]; n = sum(1 for i in range(lo, hi) if b[i] != ref[i]) if b[lo:hi] != ref[lo:hi] else 0
        out.append(dict(range=[hex(lo), hex(hi)], cls=r["class"], what=r["what"], differing_bytes=n))
    return out


def exact_ranges(a, b):
    """Exact half-open byte ranges where a and b differ (full length)."""
    out, i, n = [], 0, len(a)
    while i < n:
        if a[i] != b[i]:
            j = i
            while j < n and a[j] != b[j]:
                j += 1
            out.append((i, j)); i = j
        else:
            i += 1
    return out
