# proc

Paths in this page are relative to `tools/c`.

- `proc`:
  one hidden child process (`CreateProcessW`, `CREATE_NO_WINDOW`, standard input from `NUL`) with both outputs captured, an optional environment, directory,
  timeout and show-window value (`use_show_window`, `show_window`, e.g. 7 for `SW_SHOWMINNOACTIVE`) and a callback that gets each chunk of output as it is read (`on_output`);
  `list2cmdline` and the text mode of `subprocess`.
- `proc` also starts a child without waiting (`proc_spawn`, `proc_wait`, `proc_poll`, `proc_kill`, `proc_close`), with a show-window value, creation flags and NUL or no standard handles.
