# Supported firmware inputs (hashes only — binaries NOT redistributed)

All tools take the *body* (image minus its 0x20-byte header). Hash both to confirm you analyse the same bytes. SHA-256:

| Firmware | Source (obtain from the original authors) | file SHA-256 | body SHA-256 |
|---|---|---|---|
| stock V1.3.0C PCB915 | dso2512g-firmware-upgrade-main: DSO2512G_V1.3.0C.bin | `bc767627588712775bce44bfb915c64da9e51ca224959d05c61d43c5444ae6f5` | `d83281aed9ae4fc79b8f7cb4b5e51036f778ebf91c1051a866e395616211ad77` |
| stock V2.0.1-III update | same repo: DSO2512G_V2.0.1-III.bin | `f5a8e6e4bf9d716aa6b6dfa999bb9ab9acce415f5a9338c32d8942b1798f30a0` | `4139fa27f6186a46330bfa00f64201baeb6cd05145ae42e5dd5f8d5cb0649b32` |
| stock V2.0.3-III update | same repo: DSO2512G_V2.0.3-III.bin | `9f0f8e6e35a889c446ce17fd1303e8f7d81cbda1fcf75ff4ff6cd546f9482808` | `9b5e997c243ff047a790ccc108dbeeafe6d4ed3c0e00b65488e09926490cd18c` |
| MOD V9B4 PCB V9.15 | dso2512g_v130c_mod_v9b4 archive: ..._pcb_v915.bin | `e1adc2e59067d618774688a2300103f852ff561babfd7ca31c66e02fea5f34d0` | `e987a112b3f238f427c580029fd7d18f91f84169447503f27c3c661315b196b6` |
| MOD V8 PCB V9.15 | dso2512g_v130c_mod_v8 archive: ..._pcb_v915.bin | `6520bfd19a49ed76640fae0851e26872d82bab5165ff50ab3182da0cb4704055` | `71753714b8a903956e65b5ef735c5f5bf409dced631fc7ad4ae7d393773f1634` |
| V2.0.5-III community reference app (H1BAN reference covers only the first 0x47510 B; our R3 patcher requires the full 0x9E3E0-byte body, pinned by SHA-256 in patcher/supported_bodies.json) | H1BAN package: reference app @0x30000 | `116bca7a6cb9a4c8c4816a0d6d2ee564c4c6c541c41f3345106ced345f96bea6` | `0dfdd37b8b8ec0fee443948803936c895ee6ee78cbedd8886978ff85e8f359d9` |

Notes
- V2.0.5-III: The original partial reference covered runtime 0x80000000–0x800474F0. The complete application body has since been independently compared to the full donor and matches byte-for-byte. The executable is not shipped. See BASELINE_VERIFICATION_20261214.md.
- Credits: H1BAN (reverse-engineering package, V2.0.5 reference), Tim Schuerewegen (original firmware/tooling lineage), fpv191 (donor image), skysurf (SINGLE hypothesis), MOD authors of V8/V9x.
- Unverified: whether the upstream authors permit redistribution; we do not ship any of these files.

Note (R3-final): the patch generator accepts only the pinned V2.0.5-III body (sha256 34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a, length 0x9E3E0); any other input is refused. Not physically validated.

Full donor checkpoint (2026-12-14): `aeed0bd06ed00f6f6e2be014ef093d136cebcf9e8962cbb1015a8b5e50f7172a` (4 MiB). Obtain privately from the original contributor; not included.
