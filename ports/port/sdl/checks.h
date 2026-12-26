/*
 * checks.h  The self-checks of mvc2dc.exe (--savestate-check and the others): the table is check_flags.h
 */

#ifndef CHECKS_H
#define CHECKS_H

/* runs the first check whose flag is on the command line (or whose variable is set): 1 and its exit code in *rc, or 0
   when no check was asked. Called once the game has started, in the table's order */
int checks_run(int* rc);

/* a self-check asked for without mvc2_test, which sets MVC2_TEST_RUN: says how to start it, and 1; else 0. Not
   --versus-rec-check, which the trainers start their workers with */
int checks_refused(void);

/* --check-list=FILE: writes the list of the check and test-run flags, as ports/docs/self-checks.md holds it, and returns the
   exit code (0, or 1 when the file cannot be written) */
int checks_write_list(const char* path);

#endif
