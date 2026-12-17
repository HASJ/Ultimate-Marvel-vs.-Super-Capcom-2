# mod_version

Paths in this page are relative to `tools/c`.

- `mod_version`: the former `tools/version.py` (deleted after `bd9d7e3`), the mod's version `v0.A.B.C.D` in `VERSION` (read with the Python's check of the form and its `repr` in the message, show, the four bumps, `tag`).
  `mod_version_tag` runs git only when `ROOT/.git` exists and `git rev-parse --show-toplevel` reports ROOT itself, so git never acts on a parent repository, and git runs without `GIT_DIR`, `GIT_WORK_TREE`, `GIT_COMMON_DIR`,
  `GIT_INDEX_FILE` and `GIT_OBJECT_DIRECTORY` (stricter than the Python, which passes them on). git is started with `CreateProcessA` and `CREATE_NO_WINDOW`.
