# Behavioural test vectors (generated locally, never committed)

The `*_vectors.txt`, `r1x_*.txt` and `cal_default_model.bin` files that the host regression tests read are
produced by `v10_firmware/tests/emu_diff_*.py`. Each script runs the stock routines in a Unicorn emulator on
the Operator's own stock application body and records pseudo-random inputs together with the stock outputs.
Because they embed behaviour of the stock firmware they are kept out of public Git history (`.gitignore`), and `v10_firmware/tools/check_dist.py` rejects any tracked file below `tests/vectors/` other than this README.

Regenerate (private, needs `pip install unicorn` and the pinned V2.0.5-III body, SHA-256
`34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a`):

    cd v10_firmware && python3 tests/emu_diff_rN.py <STOCK_BODY> <OUT>   # see the header of each script

`verification/verify_development.sh` reports the vector-based tests as SKIPPED (never passed) when they are absent.
The private custody record (hashes of the exact sets used for the frozen R25-R1 evaluation) is held outside Git.
