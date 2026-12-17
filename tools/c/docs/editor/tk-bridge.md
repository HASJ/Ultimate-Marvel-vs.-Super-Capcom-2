# The Tk bridge

Paths in this page are relative to `tools/c`.

- `editor/tkc.c`, the Tk bridge, is the only file that includes `tcl.h` and `tk.h`.
  The other editor modules issue Tk commands through it, each argument one word that is never parsed again (`Tcl_EvalObjv`).
  No Tcl call is made from a second thread.
- The bridge's callbacks (`tkc_command`, `tkc_bind`, `tkc_var_trace`, `tkc_after`) each run under a recovery point of their own: a `util_die` inside one goes to the handler of `tkc_set_error_handler` (by default a `tk_messageBox`) and the editor keeps running;
  Tcl background errors go to the same handler.
  A command deleted while a callback runs is only marked and goes at idle.
  The suite `tkc_events` covers them.
