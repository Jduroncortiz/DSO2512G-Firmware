#!/usr/bin/env python3
"""Read-only comparison of the known V10 donor with a privately held candidate."""
import argparse
import hashlib
import struct
from pathlib import Path

DONOR = "aeed0bd06ed00f6f6e2be014ef093d136cebcf9e8962cbb1015a8b5e50f7172a"
BODY = "34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a"

def sha(data):
    return hashlib.sha256(data).hexdigest()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("donor", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    donor, candidate = args.donor.read_bytes(), args.candidate.read_bytes()
    if len(donor) != 0x400000 or len(candidate) != 0x400000:
        parser.error("Both files must be exactly 4 MiB")
    if sha(donor) != DONOR:
        parser.error("Donor hash differs from the known reference")
    if struct.unpack_from("<I", donor, 0x30010)[0] != 0x9E400:
        parser.error("Unexpected application size")
    if sha(donor[0x30020:0xCE400]) != BODY:
        parser.error("Unexpected body hash")
    print("Donor SHA256:", DONOR)
    print("Body SHA256:", BODY)
    equal = True
    for label, start, end in (("SPL",0,0x3000),("Application header",0x30000,0x30020),("Application body",0x30020,0xCE400),("Whole flash",0,0x400000)):
        count = sum(a != b for a,b in zip(donor[start:end],candidate[start:end]))
        print(f"{label}: {count} differences in {end-start} bytes")
        if label != "Whole flash" and count:
            equal = False
    return 0 if equal else 1

if __name__ == "__main__":
    raise SystemExit(main())
