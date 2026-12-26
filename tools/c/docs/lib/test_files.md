# test_files

Paths in this page are relative to `tools/c`.

- `test_files`: the file work that the modules of `mvc2_test` share: paths, states, lists, patterns, writing.
- Every path is UTF-8, so a checkout or a store in a folder with a blank or an accented letter works like any other.
  The helpers of `util` and `netplay_test` that open files take the ANSI code page; `util_read_bytes_utf8` is the one of `util` that does not.
  `test_files_ansi` gives a path to the older readers, through its short name when it has letters the code page lacks.
- A folder that cannot be listed whole is an error, and a file whose state Windows does not tell is `TEST_FILES_UNKNOWN`: neither looks like nothing.
- `test_files_stamp` tells one state of a file from another without reading it.
  Its last field is the time of the last change of any kind, which copying a file with its old time does not set back.
  `test_files_look` gives the state and the stamp at once.
  Both ask Windows by the name alone (`GetFileInformationByName`, Windows 11 24H2), which takes a tenth of the processor time of opening the file; on an older Windows, for a link and for a file that this says nothing certain of, they open it.
- `test_files_match` knows `*` and `?` inside one folder and `**` across folders; `**/` may also stand for no folder.
