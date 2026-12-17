# A frame's sound

Paths in this page are relative to `tools/c`.

- A frame's sound by name (`editor/app_sound.c`, the Sound group of the frame form).
  Beside "se:" the label says what the number asks for, "voice 12: Hadouken" or "effect 20:
  swing, light" ("no sound", "plays nothing" for a number outside both ranges), from the names files of `tools/move_editor/sound_names/` (`lib/sound_names.h`; a file changed outside the editor is read again). "(?)" marks a name derived from use that nobody has heard.
  Changes, and so the balance document, keep the two numbers and add the new value's name in brackets. "Rename..." writes the name at once into the character's file (`effects.txt` for an effect, which every character shares) and marks it heard, so the generator keeps it.
  The names are the tools' own data:
  Rename is no part of Save, of undo, of drafts or of the Changes list. "Play" makes the sound with the port's own sound code (`sound/sound_render.c`) from the disc in `ports/build-dist/disc` (`AICADRV.BIN`, `SE_COMN.BIN`, `PLxx_VOI.BIN`), centred and at full volume,
  and plays it through `winmm` without a window;
  a sound that loops is cut after 6 seconds.
  A number whose bank entry is empty or names the dummy sample makes nothing, and the status line says so (1288 of the 2534 voice numbers and 17 of the 81 effects).
  The label says it before Play is pressed: "voice 6: empty, plays nothing" for a number nothing names, else the name followed by "(plays nothing)".
  It is read from the bank's data (`sound_names_bank_silent`), with no sound made; without the bank in `ports/build-dist/disc` the label says nothing of it.
  The suites `sound_names` and `app_dock` cover it; the Play case needs the disc's driver and plays nothing.
