# proc

Paths in this page are relative to `tools/c`.

- `proc`:
  one hidden child process (`CreateProcessW`, `CREATE_NO_WINDOW`, standard input from `NUL`) with both outputs captured, an optional environment, directory,
  timeout and show-window value (`use_show_window`, `show_window`, e.g. 7 for `SW_SHOWMINNOACTIVE`) and a callback that gets each chunk of output as it is read (`on_output`);
  `list2cmdline` and the text mode of `subprocess`.
- `proc_run` can limit a run by the processor time of the whole tree, which includes descendants that have ended; 0 in any of these fields means that there is no limit, or no priority asked for.
  `cpu_limit_ms` stops a run that has used that much (`cpu_stopped`), `idle_limit_ms` one that has used none for that long (`idle_stopped`), and `priority_class` is the priority that the child starts at.
  A limit puts the child in a job, as `kill_tree_on_close` does, and `cpu_ms` gives the time used by any run in a job.
  The job is asked every 200 ms, and one look adds at most 1 s of idle time, so a PC that slept, or that gave the watcher no turn, is not taken for a hang.
  A look that finds no new processor time also looks at the threads of the job: if one runs or is ready to run, the program waits for its share of a loaded PC, and the count begins again.
  The threads of a process that the job started outside itself are looked at too: Windows starts a console's `conhost.exe` so, and its processor time is in no count.
  A program whose threads all wait, for example for a disk or for another program that is slow, does count as idle.
  Windows counts processor time in steps of about 16 ms, so work in much shorter bursts may not be seen.
  A run that ended by itself before it could be stopped keeps its exit code and output, whatever it used.
  `timeout_ms` still goes by the clock, which also counts the time that the PC slept.
- `proc` also starts a child without waiting (`proc_spawn`, `proc_wait`, `proc_poll`, `proc_kill`, `proc_close`), with a show-window value, creation flags and NUL or no standard handles.
