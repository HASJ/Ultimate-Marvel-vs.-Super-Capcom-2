# nml_cancels

Paths in this page are relative to `tools/c`.

- `nml_cancels`: `tools/move_editor/nml_cancels.py`, the per-move normal-into-normal cancel rules in the `NML_CANCEL_RULES_BEGIN` / `NML_CANCEL_RULES_END` region of `src/pl_com.c`:
  `read_rules` and `set_rules` (which replaces one character's rows and keeps every other row as it is, CRLF and the `0xff` terminator included; `apply_change` is the `SrcOp("nml", ...)` of `src_stage`), `format_rule` (which refuses a comment the region cannot hold, as `c_data_comment_problem` says),
  a character's `normals` (the eighteen plain ones and the command normals of `frame_data_cmd`, each with its direction classes and the records it runs), `expand_sources`, `names_for` / `rules_from_names` and `warnings`.
  A failure is false with the Python's exception class and text in a `SrcPatchErr`;
  where it differs from the Python (bytes, not Unicode, for strip and the patterns; the texts of read and write failures; a NUL byte stops the program; the move names are read from the given root, so a root without every `include/plXX_def.h` stops the program) is listed in `nml_cancels.h`.
  The suite `nml_cancels` holds 22 of the 28 cases of `test_nml_cancels.py`, on copies under `test_tmp()`; the six StageTests are in the suite `src_stage`.
