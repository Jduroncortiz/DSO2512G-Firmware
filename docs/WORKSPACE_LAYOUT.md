# Workspace layout and development governance

> **Experimental firmware. Not physically validated and not intended for general installation. Hardware evaluation must follow the documented backup, recovery qualification and controlled commissioning procedures.**

This document describes how the project is organised. It is a **proposal for the private workspace** (nothing has been migrated yet) and the **rules for Git branches**.

## 1. Git governance
| Line | Purpose | Rules |
|---|---|---|
| `main` | Stable, reviewed releases. Currently the R8.1 Developer Preview + MIT licence + CI. | Only reviewed milestone merges. Frozen R8.1 checksums (`SHA256SUMS`) describe this line. Never receives unvalidated native development directly. |
| `develop` | Cumulative development (R9 … R25-R1 and later): the **unvalidated** native V10 line. | Merge, never rebase or squash. CI: `develop-ci.yml` (tiers 1–3). Everything on it is "not physically validated". |
| `feature/<topic>` | Bounded development assignments (one assignment, one branch). | Branch from `develop`; merge back with a merge commit; delete only after the merge is published and you have approved it. |
| `v10-r9` … `v10-r25-r1` | **Historical checkpoints**, one per assignment round. | Preserved, never rewritten or deleted. They are ancestors of `develop`. |
| tags `v10-developer-preview-r8.1`, `eval-*` | Frozen milestones. | Never moved. |
History is never squashed or rewritten. A publication copy that omits restricted material, if one is ever needed, is a separate line and the complete original history stays private (see the private publication audit).

## 2. What lives where
| Place | Holds | Custodian |
|---|---|---|
| This repository (public) | Original source, tests, documentation, build and verification scripts. **No** stock firmware, flash dumps, stock-derived generated tables, evaluation candidates, per-unit data. | Git history + GitHub |
| **Private workspace** (proposed `C:\Projects\DSO2512G_private\`, a folder outside any public repository) | Proprietary inputs, analysis evidence, recovery resources, evaluation candidates, third-party archives. | Operator; independent-disk backup required |
| Temporary execution VM | Disposable build/analysis environment. **Never the sole custodian** of unique material: anything worth keeping is copied to the private workspace (or committed) before a session ends. | none (volatile) |

## 3. Proposed private workspace structure (not yet created or migrated)
```
DSO2512G_private\
  stock\            stock V2.0.5-III body / application image / header (+ hashes)         PROPRIETARY
  donor\            recovered flash dumps, donor boot region (per-unit lock data)          PROPRIETARY / PER-UNIT
  thirdparty\       community archives (e.g. unlicensed R02-R04), upstream firmware        THIRD-PARTY
  analysis\         RE scripts and probes, disassembly, vectors, notes, V9B4-era sources,
                    protocol documentation and function/register maps                      MIXED (review before Git)
  candidates\       local evaluation candidates + manifests (R25, R25-R1, ...)             STOCK-DERIVED
  frozen\           frozen R8.1 distribution and hash lists                                 historical
  review_archives\  independent-review archives
  backups\          Git bundles, snapshot inventories
  RESOURCES.sha256  hash manifest of the above (the link between repository and resources)
```
Repository ↔ private workspace link: the repository only ever refers to private files **by hash and by an environment variable or command-line option** (`STOCK_BODY`, `--stock-body`). No absolute path is hard-coded. A `RESOURCES.sha256` manifest lets anyone with the same inputs check that they hold the right files.

## 4. Backup rule
A second directory on the same physical disk is not protection against disk failure. The private workspace and a verified Git bundle must be copied to an independent disk (and encrypted if kept off-site). Private resources are never uploaded to public or unencrypted cloud storage.

## 5. Everyday flow
1. Start a bounded assignment: `git switch -c feature/<topic> develop`.
2. Work in a clone (local or VM). Commit early. Copy unique non-source material (scripts, evidence, logs) to the private workspace the same day.
3. Verify: `bash verification/verify_development.sh --xpack <dir> --tiers 1,2,3` (public tiers); tier 4 locally with your own stock body.
4. Merge to `develop` (merge commit). Milestones are tagged; releases go to `main` through review and get their own checksum list.
