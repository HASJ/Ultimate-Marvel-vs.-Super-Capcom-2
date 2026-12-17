# gen_sound_names

Paths in this page are relative to `tools/c`.

- `gen_sound_names [--root DIR] [--out DIR] [--char N]...`: fills the names files from where each sound is used (a move's frames or code, another animation's frames, a call in the character's code or the shared code); `cmd/gen_sound_names.c` says how a name is made.
  Running it again keeps every `heard` name.
  A number that plays nothing is named "empty" when nothing uses it, and keeps its name with a `# silent:` comment under it when something does (a `heard` line gets the comment too); "unused" is a number with a recording that nothing was found to use.
  Without a bank file nothing is said of silence.
  A whole-cast run takes about two minutes and is the only one that writes `effects.txt`.
