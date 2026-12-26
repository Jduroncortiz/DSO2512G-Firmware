# Commit-ID correspondence (pre-filter lineage -> public lineage)

> **Experimental firmware. Not physically validated and not intended for general installation. Hardware evaluation must follow the documented backup, recovery qualification and controlled commissioning procedures.**

Reports, handoffs and candidate manifests written before publication cite the commit IDs of the original development
lineage (the "private" column). When the public history was prepared, 19 behavioural test-vector blobs (17 paths) derived from
the stock body were removed from every commit that carried them (`v10_firmware/tests/vectors/*.txt`,
`cal_default_model.bin`), which changes the IDs of the affected commits. Source files are identical. `main` and the
R8.1 tag are unchanged. Use this table to resolve an ID cited in older documents.

| Milestone (public tag / branch) | ID cited in older documents | Public commit | Note |
|---|---|---|---|
| `main` | `96b7cc6920ce` | `96b7cc6920ce` | identical |
| `v10-developer-preview-r8.1` | `6461034d9afc` | `6461034d9afc` | identical |
| `v10-r9` | `0a0a2dd4bed1` | `b8be5821bf37` | rewritten (vectors removed) |
| `v10-r10` | `a1edaa0e4b7c` | `d54b190709e1` | rewritten (vectors removed) |
| `v10-r11` | `4f271c4bc5b9` | `45946e29495d` | rewritten (vectors removed) |
| `v10-r12` | `161f44e95b8e` | `c504b94a37e3` | rewritten (vectors removed) |
| `v10-r13` | `6a4b5e8ae878` | `6f1e76899f36` | rewritten (vectors removed) |
| `v10-r14` | `9796eaad214f` | `362596704da0` | rewritten (vectors removed) |
| `v10-r15` | `62feb1c8b67c` | `fe8ed63e1703` | rewritten (vectors removed) |
| `v10-r16` | `07897190b54f` | `d29b66f6d01d` | rewritten (vectors removed) |
| `v10-r17` | `7d3f2fa6b040` | `dd961c9acb21` | rewritten (vectors removed) |
| `v10-r18` | `ec4fe57329e4` | `ce71d45c923f` | rewritten (vectors removed) |
| `v10-r19` | `711b7a21f175` | `59e2105f256d` | rewritten (vectors removed) |
| `v10-r20` | `3e4c5ee5b16c` | `ebc7ed767322` | rewritten (vectors removed) |
| `v10-r21` | `7cf4c9f66241` | `384d773d535f` | rewritten (vectors removed) |
| `v10-r22` | `13dda6623b2b` | `b721bd9104fa` | rewritten (vectors removed) |
| `v10-r23` | `307a6c6beae4` | `a130e652fb4b` | rewritten (vectors removed) |
| `v10-r24` | `782bca95b62f` | `8f7c93629491` | rewritten (vectors removed) |
| `v10-r25` | `42982b929f72` | `95a1fdac1f5c` | rewritten (vectors removed) |
| `v10-r25-r1` | `71749f384e89` | `d262e43b8324` | rewritten (vectors removed) |

The complete table (every commit) is kept in the private custody record (`PRIVATE_TO_PUBLIC_COMMIT_MAP.tsv`). Commit IDs
that appear only in the *messages* of filtered commits were rewritten to the new IDs by the filter; IDs inside file
contents (reports, manifests) are historical text and were deliberately not edited.
