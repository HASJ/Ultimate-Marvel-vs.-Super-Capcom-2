# The editor's program

Paths in this page are relative to `tools/c`.

`editor/*.c`, except the programs' `main.c` and `bench_main.c`, form the static library `mvc2editor`, which links `mvc2tools`, `mvc2sound`, `winmm` and Tcl/Tk 8.6.
Its tests, `editor/tests/test_<name>.c`, run as `move_editor_tests`, with the runner of `tools_c_tests` and their own `<build>/editor_tests/test_suites.inc`:

```bash
tools/c/build/move_editor_tests.exe          # every editor suite (in parallel; --jobs 1 for one process)
tools/c/build/move_editor_tests.exe tkc      # the Tk bridge
tools/c/build/move_editor.exe --repo .       # the editor
tools/c/build/move_editor_bench.exe --repo . 05 0e 05   # the load bench (below)
```

- `move_editor.exe` (`editor/main.c`) is the editor's program, built for the Windows GUI subsystem: `move_editor [--repo DIR] [--char ID]`.
  `--repo` names the repository; without it, the program looks three folders above itself, then in the working folder and its `mvc2-naomi-dc`.
  `--char` is the character shown first, read as Python's `int(s, 0)` (`0x1e`); without it the character remembered in the state file is shown (an int from 0 to 0x3a, else 00).
  The start-up reads the state file first, picks the character (`app_initial_char`), takes the repository lock and recovers, then builds the window on that character alone (`app_new_impl` with the lock; `app_new_with_char`, with no lock or recovery, is its form for the tests):
  one `load.XX` span, no `load.00` first.
  `app_start_finish` then sets the DPI sizes and restores the rest of the state; `app_restore_state` restores the window, theme, tree search, folded groups, tabs and sashes but no longer loads a character.
  A character that cannot be read is replaced by the remembered one (when `--char` was the one that failed) and then by 00, so a start-up loads one character, or more after a failure, and the status line keeps the first failure's message.
  After the restore the status line is the one the load left, as before (a saved theme does not replace "Loaded 05..."), except for a remembered 00 with no `--char`, where the theme change names itself.
  A bad argument, or an error before the window opens, prints to stderr (the handle the parent gave, else the parent's console); a bad argument exits with 2, a start-up error with 1.
- It reads and writes the existing `tools/move_editor/editor_state.json` (window, theme, character, workspace, tree search, inspector tab, folded groups and sashes).
  The existing `tools/move_editor/move_overrides/char_XX.json` files are retained and used by the C editor and generator; the directory is no longer a Python package.
- Started hidden (`SW_HIDE`, as `Start-Process -WindowStyle Hidden` does), the window stays withdrawn and the remembered state is read but never written.
  Started minimised, it opens iconified, and a remembered maximised window is maximised when it is first shown.
- The editor needs the MSYS2 packages `mingw-w64-i686-tcl` and `mingw-w64-i686-tk`, and CMake 3.26.
  With the option `MVC2_EDITOR` (default ON), the configure stops without `tcl.h` (it names the `pacman` line) and below CMake 3.26; `-DMVC2_EDITOR=OFF` leaves the editor out.
- The build copies `tcl86.dll`, `tk86.dll`, `zlib1.dll`, `libgcc_s_dw2-1.dll` and `libwinpthread-1.dll` beside the programs, and `lib/tcl8.6`, `lib/tk8.6` and `lib/tcl8` of the compiler's root into `tcl/` (about 9 MB together).
  The bridge points Tcl's library, Tk's library and Tcl's encodings at those copies, so the editor runs without MSYS2 on the PATH.
  The copy only adds and replaces files: after an MSYS2 update of Tcl or Tk, delete `<build>/tcl` so that no script of the old version stays.
