/* game_reload: the sender's side of the port's RELOAD message (ports/port/net/uri_ipc.c, ports/README.md): asks a
 * running game to read a character's PLxx_DAT.BIN again. Loopback UDP only. */
#ifndef MVC2_GAME_RELOAD_H
#define MVC2_GAME_RELOAD_H

#include <stdbool.h>

/* Sends "RELOAD XX" (XX: char_id in two hex digits) to 127.0.0.1 and the port that port_file holds, and waits up to
 * wait_ms for the game's line. stop(ctx), when given, is asked about every 100 ms and ends the wait. True when the game
 * answered "RELOAD XX OK: ...". *line (malloc'ed, the caller's) is the game's line, or why there is none. */
bool game_reload_send(const char *port_file, int char_id, unsigned wait_ms, bool (*stop)(void *), void *ctx,
                      char **line);

/* mvc2_ipc.port of the game in dist (ports\build-dist), where the port writes it: beside the program, or in the
 * folder MVC2_CONFIG names; malloc'ed. */
char *game_reload_port_file(const char *dist);

#endif
