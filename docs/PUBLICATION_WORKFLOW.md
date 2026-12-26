# Publication and synchronisation workflow (PROPOSED — not yet adopted)

> **Experimental firmware. Not physically validated and not intended for general installation. Hardware evaluation must follow the documented backup, recovery qualification and controlled commissioning procedures.**

Status: proposal prepared in Stage 3A. Adopting it needs the Operator's separate approval; nothing in the repository
structure changes until then. It complements `docs/WORKSPACE_LAYOUT.md`.

## 1. Principle: one source line, never two implementations

* There is exactly **one firmware source history**. The public repository is not a "cleaned copy" maintained in
  parallel; after a **one-time** history filter it becomes the line on which all further development happens.
* Restricted material (behavioural test vectors derived from the stock body, stock-derived tables, third-party
  binaries, per-unit data) is kept **out of Git entirely** (public and private) and lives in the private workspace.
  Because it never enters a commit, no recurring filtering is needed.
* The pre-filter history (including the 19 historical vector blobs) is preserved as a read-only private archive
  (verified Git bundles + `PRIVATE_TO_PUBLIC_COMMIT_MAP.tsv`). It is never pushed.

## 2. Roles of each location

| Location | Role | Contents |
|---|---|---|
| Public GitHub repo | Authoritative source line | `main` (reviewed releases), `develop` (cumulative), `feature/*`, checkpoint tags |
| Local working clone | Day-to-day development | clone of the public repo; git-ignored `v10_firmware/tests/vectors/*`, `stock_derived/generated/`, `out/` |
| Private workspace (`DSO2512G_private`, see `WORKSPACE_LAYOUT.md`) | Proprietary inputs, evidence, datasets, candidates | stock body, donor/third-party material, vector sets + `VECTORS.sha256`, frozen candidates, archives, backups |
| Private archive | Frozen history before filtering | Stage 1/2/3A bundles, commit map |

## 3. Private verification datasets

* Vector sets are regenerated from the Operator's stock body by `v10_firmware/tests/emu_diff_*.py` (deterministic:
  fixed `random.Random(seed)`), or restored from the private workspace, into the git-ignored `tests/vectors/`.
* The private workspace keeps `VECTORS.sha256`. After regeneration, compare hashes before trusting a green run.
* `verification/verify_development.sh` reports vector-dependent tests as **SKIPPED** when absent, never as passed.
  Tier 2 with vectors and Tier 4 with the pinned stock body are run locally, not in public CI.
* Recommended follow-up (needs approval): make `check_dist.py` reject any tracked file under `tests/vectors/`
  other than `README.md`, as a second line of defence behind `.gitignore`.

## 4. Incremental publication

1. Work on `feature/<topic>` branches cut from `develop`; one bounded assignment per branch.
2. Push feature branches to the public repo; open a PR into `develop`; public CI runs Tiers 1–3 only.
3. Run Tiers 2 (with vectors) and 4 locally before merging; record the output in the PR description (hashes only).
4. Merge with a normal merge or squash **on GitHub**; fast-forward-only pushes to `develop`/`main`; no force-push.
   Enable branch protection on `main` and `develop` once published.
5. Pull the merged result into the local clone. There is nothing to translate back, because there is one history.

## 5. External contributions (skysurf and others)

* Contributions arrive as public PRs against `develop`, or as patches from a repository the contributor controls.
* Authorship is preserved (`git am` / merge commits); licences are never assigned on behalf of a contributor.
  Material without a licence statement (e.g. skysurf R02–R04) is not merged until the author states one.
* Third-party firmware binaries are referenced by hash only. Contributions containing stock-derived data are refused
  by Tier 3 and by review.

## 6. Private-to-public correspondence

* One-time mapping: `PRIVATE_TO_PUBLIC_COMMIT_MAP.tsv` (every pre-filter commit → filtered commit, with status).
  Commits that never touched the filtered paths and that precede the first vector commit keep their original hashes
  (the R8.1 tag and public `main` are unchanged).
* After adoption, correspondence is the identity: the same hash on both sides.

## 7. Avoiding repeated history rewriting

* The filter is run **once**, on a disposable clone, with the exact path rule recorded in the Stage 3A report.
* New restricted material is prevented by `.gitignore`, `check_dist.py` and review, not discovered afterwards.
* If something sensitive is ever found in already-published history (credentials, per-unit identifiers), that is an
  incident handled separately (rotate/withdraw first; coordinated rewrite only as a last resort).

## 8. Releases and checksums

* A release is cut from `develop` on a `release/<tag>` branch, merged to `main` by PR, and tagged.
* Each release carries its **own** manifest generated at that release from the exact tagged revision with `verification/release_checksums.py generate --rev <tag> --out <name>` (see `verification/README.md`); the name `SHA256SUMS` is reserved for the frozen R8.1 record, whose file and
  `verification/verify_package.sh` are never regenerated.
* `ci.yml` (frozen R8.1 verification) applies only to the R8.1 tree/tag; `develop-ci.yml` covers development.
* Hardware-evaluation candidates are built locally from private inputs, hashed, recorded in the private workspace, and
  never published. Images linked with the synthetic LCD placeholder (source-only CI, `v10_firmware/out/ci_source_only`) are classified `SYNTHETIC_SOURCE_ONLY`; `make_app_image.py`, the `make_eval_candidate.py` guard, `check_dist.py` (by name and by binary content) and `release_checksums.py generate` refuse them. Other packaging paths are not covered by this statement.
