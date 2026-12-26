# game_data

Paths in this page are relative to `tools/c`.

- `game_data`: the data files that an install puts beside the game (movelists, palette sections, paintings), and what each is made from.
- The install writes the list, `ports/build-dist/game_data.txt`; its form is in `lib/game_data.h`.
  `ports/CMakeLists.txt` makes it from the same calls that install the files, `install_data_copy` for a copy of a source and `install_data_made` for a file the build makes, so there is no second list to keep.
- An install that puts a file in a folder without one of these two calls stops and names the file.
  Only `patches` and `licenses` are left out.
- Three places read it: [game_run](game_run.md) links the folders into a run folder, [test_probe](test_probe.md) counts their files among what an answer depends on, and [test_inputs](test_inputs.md) compares each file with its sources.
- `disc` is not in the list, as it is the game's own data; those three add it themselves.
- An install from before the list counts as one with the folders `sections`, `paintings` and `movelists`, so an old build can still be started; a test refuses it until it is built and installed again.
