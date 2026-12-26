# code_hash

Paths in this page are relative to `tools/c`.

- `code_hash`: the content hash of a file, exact (the SHA-256 of its bytes) or as C code, where an edit of a comment or of blank space changes nothing.
  `code_hash_kind_of` says which one a file gets: `.c`, `.h`, `.cpp`, `.hpp` and `.inc` are code, everything else is exact.
- As code, a comment or a run of blanks and line ends counts as one blank, and lines joined by a backslash count as one line.
  The line ends before and after a preprocessor line count, and strings, characters and the `<name>` of an `#include` count to the byte.
- Two texts that could compile differently must never hash alike; a difference too many only costs a rerun.
  So a text that cannot be reduced with certainty is hashed byte for byte:
  a string or a comment that is not closed (also the apostrophe of `#error don't`), a raw string, an apostrophe after a number, a CR without LF, a NUL, a trigraph, blanks between a backslash and the line end, a backslash that joining leaves at the end of a line,
  and a file that names `__LINE__`, `__builtin_LINE`, `source_location` or `assert`, whose result moves with the lines.
- It does not see a macro of another file that uses the line number: the file that calls it is still reduced.
- `code_hash_file` takes a UTF-8 path and returns false when the file cannot be read; it notes nothing in `input_log`.
- The host tools of the port build compile it too (`host/CMakeLists.txt`), so it uses only `util` and `sha256`.
- `test_mvc2_test hash` checks it.
