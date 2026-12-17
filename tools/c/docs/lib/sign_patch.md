# sign_patch

Paths in this page are relative to `tools/c`.

- `sign_patch`: the former `tools/sign_patch_manifest.py` (deleted after `bd9d7e3`) in `lib/sign_patch.c`.
  The Ed25519 is Monocypher's (built through `lib/monocypher_core.c` and `lib/monocypher_ed25519.c`), and the SHA-256 is `sha256`'s.
  The program `sign_patch_manifest PATCH_DIR PATCH_ID [--seed-file PATH | --seed-hex HEX]`, `sign_patch_manifest [--seed-file PATH | --seed-hex HEX] --pubkey` and `sign_patch_manifest --keygen OUT` takes the Python's arguments and prints its messages with its exit codes.
  Signing writes `manifest.json` and `manifest.sig` into PATCH_DIR, and `--keygen` writes only OUT.
  Without a seed it reads `ports/port/tools/dev_patch_seed.hex` under the root, three folders above the program's own folder (`tools/c/build/`).
  Equal to the Python on `manifest.json` and `manifest.sig` of three real patch dlls and a disc folder, with throwaway seeds, and on RFC 8032's test vectors.
  The port's install (`ports/CMakeLists.txt`) runs this program to sign the patch folder, so `tools/c` is built before `cmake --install`; on the installed patch (the default seed) its `manifest.json` and `manifest.sig` equal the Python's.
