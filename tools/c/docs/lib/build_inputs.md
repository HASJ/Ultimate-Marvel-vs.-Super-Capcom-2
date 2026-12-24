# build_inputs

Paths in this page are relative to `tools/c`.

- `build_inputs`: what a program was made from.
  It walks a finished Ninja build back from the program and lists every file of the repository the build read, with its content hash (`lib/code_hash`), one hash for the compiler and its options, and the hash of the finished program.
- Two builds write such lists at the end of every full build, through `gen_build_inputs` ([its page](../cmd/gen_build_inputs.md)):
  the port's writes `ports/build/build_inputs.txt` for `mvc2dc.exe` and `dc_game.dll`, which the install copies beside `mvc2dc.exe` as its last step, and this one writes `build/build_inputs/<program>.txt` for each program.
  A build of one target alone does not write them.
- The list holds the hash of the programs (`X` lines).
  A list beside another program does not match it, such as after an install that could not replace a running game or after a build of one target alone: then nothing is known about that program.
- The form of the file is in `lib/build_inputs.h`.
  `build_inputs_read` refuses a list that is cut off or not whole, and `build_inputs_write` leaves a list alone when nothing changed.

## What is read

- `build.ninja` gives the commands and their inputs, order-only ones included.
  `.ninja_deps` gives the headers of each compile; it is read directly, because `ninja -t deps` may rewrite it during a build.
  `.ninja_log` says when each command ran.
- A command that runs another build of the same folder (`cmake --build`, the port's host generators) is followed into that build, for the files that are used.
- The files that the configure read count too.
- `windres` tells ninja nothing about what it read, so the files a `.rc` script names are looked up in the script.
- Left out are `VERSION`, `ports/build-deps`, files outside the repository, and everything in the build folder, whose own inputs are listed.
  The options are hashed with `<root>`, `<build>` and `<deps>` in the place of those paths, so the same tree gives the same list in every checkout.
- A script that a command runs, and what the script opens, is known only when the CMake file names it (`DEPENDS`, `CMAKE_CONFIGURE_DEPENDS`).

## Unsure files

- A `U` line is a file that may have changed after the build read it: its last write is not earlier than the start of a command that read it.
  The last change of any kind counts as well, so a file put in place with its old time is noticed.
- Ninja's log and the files take their times from the same file system, so the build folder must be inside the repository.
- For a command that may leave its output alone, the log can hold the output's time instead of the start; the start is then taken as early as the command's duration allows.
- The configure leaves no record of its start, so each of the `CMakeLists.txt` files touches `CMakeFiles/configure_started` first.
  Without that file everything the configure read is unsure.
- The next build makes a file sure when it runs the command again.
  Ninja does not always see that it must (a save while a generator or the configure ran, a file with an old time): saving the file again is the cure.

## What it refuses

It gives an error, and no list, for a build it does not understand:
a statement or a use of `$` that is not ninja's, a `dyndep`, a `depfile` without `deps`, a compiler started through another program, a log of another version (`.ninja_log` 7, `.ninja_deps` 4) or a damaged or cut one,
a compile without a record or with the record of another build of the object, and a file in the build folder that nothing explains.

`test_mvc2_test build` checks all of this on small builds.
