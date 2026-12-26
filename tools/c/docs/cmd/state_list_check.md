# state_list_check

Paths in this page are relative to `tools/c`.

- `state_list_check [--root DIR] [--syms FILE] [--max-unlisted BYTES]` checks GekkoNet's state list (`ports/port/naomi/state_min.c` and the supplement `state_mod.c`) against the port build's `gen/dc/state_syms.txt`:
  it prints the 20 largest bss variables that no line names, and exits 1 when a supplement line names nothing in the build (or names what `state_min.c` or an earlier line names), or when the unlisted bss passes `--max-unlisted` (the constant `MAX_UNLISTED` of the program, 3,200,000 now).
  The port's install runs it, and it is the registered test `state-list`.
  It has no Python original.
