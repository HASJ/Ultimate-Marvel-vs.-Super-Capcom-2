# mismatch_triage

Paths in this page are relative to `tools/c`.

- `mismatch_triage`:
  the triage of the former `tools/mismatch_triage.py` (deleted after `bd9d7e3`), the library in `lib/mismatch_triage.c` and the program `mismatch_triage` with its commands `ledger`, `rows` and `gate`,
  their argparse texts (the help names `tools/c/build/gen_movelists` where the Python named `gen_movelists.py`) and exit codes, and a `--root <dir>` option the Python lacks.
  The report (`docs/movelists/mismatches/`), the causes (`docs/movelists/mismatch_causes/`) and the ledger (`docs/movelists/mismatch_triage/`) are folders of per-character files; `gate --base` and `--new` take a folder or one JSON file.
  It writes the Python's output byte for byte on the per-character report and on hand-made sets.
