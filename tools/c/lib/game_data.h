/* game_data: the data files that an install puts beside the game, and what each was made from, as the install itself lists
 * them (game_data.txt, written by ports/CMakeLists.txt). So a new folder or picture of the install is known here at once.
 *
 * The file is UTF-8 with LF line ends and one tab between the fields; paths have '/':
 *   MVC2GAMEDATA 1
 *   C <installed> <source>                a copy of a file of the repository
 *   M <installed> <built> <source> ...    a copy of a file that the build made from those sources
 *   E <count>                             how many C and M lines there are
 * <installed> is below the install, all others are below the repository. The disc's folder is not in it: the game's own
 * data is no part of the install. Windows only; paths are UTF-8. */
#ifndef MVC2TOOLS_GAME_DATA_H
#define MVC2TOOLS_GAME_DATA_H

#include <stdbool.h>
#include <stddef.h>

#include "util.h"

#define GAME_DATA_FILE "game_data.txt"

typedef struct {
    char *installed;
    char *built;     /* NULL for a copy of a source */
    StrList sources; /* one for a copy */
} GameDataFile;

typedef struct {
    bool listed; /* false: the install is from before the list */
    GameDataFile *v;
    size_t n;
    StrList folders; /* the folders directly below the install that the files lie in, each once */
} GameData;

/* The list of the install in dist. An install without one has no files and the four folders that installs had before there
 * was a list. False with *err (malloc'ed) for a list that is damaged. */
bool game_data_read(const char *dist, GameData *out, char **err);
void game_data_free(GameData *d);
/* The file's line, or NULL. Upper and lower case count as the same, as in the file system. */
const GameDataFile *game_data_find(const GameData *d, const char *installed);
/* Does the path lie in one of the folders? */
bool game_data_covers(const GameData *d, const char *installed);

#endif
