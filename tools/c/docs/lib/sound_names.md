# sound_names

Paths in this page are relative to `tools/c`.

- `sound_names`: the names of the sounds, one text file per character (`char_XX.txt`, its voices) and `effects.txt` in `tools/move_editor/sound_names/`, a line `<number> <use|heard> <name>` per sound with `#` comment lines under it;
  reading, writing through a temporary file, the generator's merge (a `heard` name stays), a person's rename, the numbers a bank file has an entry for and which numbers of a bank play nothing (read from its data as the driver reads it; nothing is decoded).
  `sound_names.h` says what a frame's `se` number and the code's voice and effect numbers mean.
  The suite `sound_names` covers it.
