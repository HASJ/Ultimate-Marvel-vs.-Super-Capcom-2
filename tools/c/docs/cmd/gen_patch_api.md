# gen_patch_api

Paths in this page are relative to `tools/c`.

- `gen_patch_api`: replaces the former Python generator with `cmd/gen_patch_api.c`.
  `gen_patch_api NM DC_O OUTDIR [--underscore]` writes `patch_api_gen.h`, `host_api_fill.c`, `dll_thunks.c` and `patch_id.txt` byte for byte as the Python does:
  the undefined symbols of the port's `dc.o` from `nm -u` (run through `lib/proc` on Windows or a POSIX child process on other hosts), and the patch id hashed from `dc.o` and `dll_thunks.c` (`lib/sha256`).
  The generated comment lines still name `gen_patch_api.py`, because `dll_thunks.c` is hashed into the id.
  A failure is one line on stderr and exit code 1, where the Python prints a traceback.
  Port builds needing the Windows patch API compile and run the C tool automatically on the build machine (see host generators below).
