# gen_build_inputs

Paths in this page are relative to `tools/c`.

- `gen_build_inputs` writes what the programs of a finished Ninja build were made from (`lib/build_inputs`, [its page](../lib/build_inputs.md)).
  Its source is `host/build_inputs_main.c`, because the port's build also compiles it for itself.
- `gen_build_inputs --root REPO --build DIR --out FILE [--patch-id FILE] PROGRAM...` writes one list for all the programs; the port's target `mvc2_build_inputs` runs it.
- `gen_build_inputs --root REPO --build DIR --each DIR [--sure FILE] PROGRAM...` writes `DIR/<program>.txt` for each; the target `tools_c_build_inputs` runs it, in a build that linked a program or configured again.
  `--sure FILE` writes the empty `FILE` when every list was made and is sure of every file, and deletes it otherwise: it is an output of the command, so the next build runs it again.
- It also keeps in the build folder what each command read (`build_inputs_runs.txt`), for the lists of the next builds.
- It names the files that changed after the build read them, and still exits 0.
- When a list cannot be made it deletes the old one, says why and exits 1, which fails the build; 2 is a usage error.
