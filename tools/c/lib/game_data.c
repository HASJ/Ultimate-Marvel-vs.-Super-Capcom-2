/* game_data: see game_data.h. */
#include "game_data.h"

#include <stdlib.h>
#include <string.h>

#include "test_files.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))
#define FIRST_LINE "MVC2GAMEDATA 1"

/* What the installs from before the list had. It never grows: an install with more has a list. */
static const char *const BEFORE[] = {"sections", "paintings", "movelists"};

static bool in_folder(const char *path, const char *folder)
{
    size_t n = strlen(folder);
    return _strnicmp(path, folder, n) == 0 && path[n] == '/';
}

bool game_data_covers(const GameData *d, const char *installed)
{
    for (size_t i = 0; i < d->folders.n; i++)
        if (in_folder(installed, d->folders.v[i])) return true;
    return false;
}

const GameDataFile *game_data_find(const GameData *d, const char *installed)
{
    for (size_t i = 0; i < d->n; i++)
        if (_stricmp(d->v[i].installed, installed) == 0) return &d->v[i];
    return NULL;
}

void game_data_free(GameData *d)
{
    for (size_t i = 0; i < d->n; i++) {
        free(d->v[i].installed);
        free(d->v[i].built);
        strlist_free(&d->v[i].sources);
    }
    free(d->v);
    strlist_free(&d->folders);
    memset(d, 0, sizeof *d);
}

/* A line of a file; false when it is not whole. */
static bool take_line(GameData *d, const StrList *f)
{
    bool made = strcmp(f->v[0], "M") == 0;
    const char *slash = f->n > 1 ? strchr(f->v[1], '/') : NULL;
    GameDataFile *file;
    if ((!made && strcmp(f->v[0], "C") != 0) || (made ? f->n < 4 : f->n != 3) || !slash || slash == f->v[1]) return false;
    for (size_t i = 1; i < f->n; i++)
        if (!*f->v[i]) return false;
    d->v = util_xrealloc(d->v, (d->n + 1) * sizeof *d->v);
    file = &d->v[d->n++];
    memset(file, 0, sizeof *file);
    file->installed = util_xstrdup(f->v[1]);
    if (made) file->built = util_xstrdup(f->v[2]);
    for (size_t i = made ? 3 : 2; i < f->n; i++) strlist_push(&file->sources, f->v[i]);
    if (!game_data_covers(d, file->installed)) strlist_push_n(&d->folders, f->v[1], (size_t)(slash - f->v[1]));
    return true;
}

bool game_data_read(const char *dist, GameData *out, char **err)
{
    char *path = test_files_join(dist, GAME_DATA_FILE), *text = NULL;
    TestFilesState state = test_files_state(path);
    bool ok = false;
    memset(out, 0, sizeof *out);
    if (state == TEST_FILES_NONE) {
        for (size_t i = 0; i < N(BEFORE); i++) strlist_push(&out->folders, BEFORE[i]);
        ok = true;
    } else if (state == TEST_FILES_FILE && (text = test_files_read_text(path))) {
        StrList lines = util_py_split(text, "\n"); /* the last one is what follows the last line end: nothing */
        ok = lines.n > 2 && strcmp(lines.v[0], FIRST_LINE) == 0 && !*lines.v[lines.n - 1];
        for (size_t i = 1; ok && i < lines.n - 1; i++) {
            StrList f = util_py_split(lines.v[i], "\t");
            if (i < lines.n - 2) ok = take_line(out, &f);
            else ok = f.n == 2 && strcmp(f.v[0], "E") == 0 && strtoul(f.v[1], NULL, 10) == out->n;
            strlist_free(&f);
        }
        out->listed = ok;
        strlist_free(&lines);
    }
    if (!ok) {
        game_data_free(out);
        *err = test_files_format("%s cannot be read or is damaged: build and install again", path);
    }
    free(text);
    free(path);
    return ok;
}
