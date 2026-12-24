# test_mvc2_test

Paths in this page are relative to `tools/c`.

- `test_mvc2_test [--report FILE] [SECTION ...]` is the end-to-end check of the one way to test (`docs/superpowers/specs/2026-12-24-one-way-to-test-design.md` in the repository), on files it writes itself in a scratch folder.
  The sections named run, always in the same order; without a name all run.
  - `hash`: the hash of a file, exact and as code (`lib/code_hash.c`).
  - `build`: what a program was made from (`lib/build_inputs.c`), on small builds by the `ninja` and `gcc` on the PATH.
- It writes a report in two sections to `FILE` or to the console: Results (each check, PASS or FAIL, the same on every run) and Run metadata (times, mod version, scratch folder).
- It exits 0 when every check passed, 1 when one failed and 2 on a usage error, such as an unknown section.
- A new section is a function and a row of the table `SECTIONS` in `cmd/test_mvc2_test.c`; its checks may not name a scratch path or a time.
