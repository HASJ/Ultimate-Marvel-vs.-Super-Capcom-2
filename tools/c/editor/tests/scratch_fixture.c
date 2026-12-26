#include "scratch_fixture.h"

#include <stdarg.h>
#include <string.h>
#include <windows.h>

#include "app_test.h"
#include "input_log.h"
#include "src_regions.h"
#include "src_stage.h"

char *fx_fmt(const char *f, ...)
{
    StrBuf sb;
    sb_init(&sb);
    va_list ap;
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    return sb_take(&sb);
}

char *fx_read_all(const char *path)
{
    size_t n = 0;
    unsigned char *b = util_read_bytes(path, &n);
    if (!b) return NULL;
    char *s = util_xstrndup((const char *)b, n);
    free(b);
    return s;
}

void fx_mkparent(const char *path)
{
    char *dir = util_xstrdup(path);
    char *slash = strrchr(dir, '\\');
    if (slash) {
        *slash = 0;
        util_mkdirs(dir);
    }
    free(dir);
}

static char *with_back_slashes(char *p)
{
    for (char *s = p; *s; s++)
        if (*s == '/') *s = '\\';
    return p;
}

void fx_copy_in(const char *repo, const char *root, const char *rel)
{
    char *src = with_back_slashes(util_path_join(repo, rel)), *dst = with_back_slashes(util_path_join(root, rel));
    if (util_file_exists(src)) {
        fx_mkparent(dst);
        SetFileAttributesA(dst, FILE_ATTRIBUTE_NORMAL);
        CHECK(CopyFileA(src, dst, FALSE));
    }
    free(src);
    free(dst);
}

void fx_fresh_root(const FxRootSpec *spec)
{
    fx_remove_tree(spec->root);
    util_mkdirs(spec->root);
    static const char *const data[4] = {"data/char_%02x.c", "data/frame_box%02x.c", "data/hit_%02x.c",
                                        "data/hit_dt%02x.c"};
    for (size_t k = 0; k < spec->n_char_ids; k++) {
        for (int i = 0; i < 4; i++) {
            char *rel = fx_fmt(data[i], spec->char_ids[k]);
            fx_copy_in(spec->repo, spec->root, rel);
            free(rel);
        }
        StrList files = spec->shot_files ? src_stage_files_at(spec->repo, spec->char_ids[k])
                                         : src_stage_stage_files(spec->char_ids[k]);
        for (size_t i = 0; i < files.n; i++) fx_copy_in(spec->repo, spec->root, files.v[i]);
        strlist_free(&files);
    }
    for (int f = 0; f < SRC_FILE_COUNT; f++) fx_copy_in(spec->repo, spec->root, src_files[f].slash);
    for (const char *const *f = spec->files; f && *f; f++) fx_copy_in(spec->repo, spec->root, *f);
    char *inc = with_back_slashes(util_path_join(spec->repo, "include"));
    char *dinc = with_back_slashes(util_path_join(spec->root, "include"));
    fx_copy_tree(inc, dinc);
    free(inc);
    free(dinc);
}

void fx_clock(struct tm *now, void *ctx)
{
    FxClock *c = ctx;
    memset(now, 0, sizeof *now);
    now->tm_year = 126;
    now->tm_mon = 11;
    now->tm_mday = 11;
    now->tm_hour = 12 + c->n / 3600;
    now->tm_min = c->n / 60 % 60;
    now->tm_sec = c->n % 60;
    c->n++;
}

void fx_put_file(const char *path, const char *text)
{
    fx_mkparent(path);
    CHECK(util_write_bytes(path, text, strlen(text)));
}

void fx_put_file_attrs(const char *path, const char *text)
{
    fx_mkparent(path);
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    CHECK(util_write_bytes(path, text, strlen(text)));
}

void fx_copy_tree(const char *src, const char *dst)
{
    util_mkdirs(dst);
    char *pat = fx_fmt("%s\\*", src);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    input_log_note_dir(src, "*", NULL); /* what the suite reads of its copy, it has read of src */
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        char *s = fx_fmt("%s\\%s", src, fd.cFileName), *d = fx_fmt("%s\\%s", dst, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { /* a junction or a link: never followed */
        } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            fx_copy_tree(s, d);
        } else {
            input_log_note_read(s);
            CHECK(CopyFileA(s, d, FALSE));
        }
        free(s);
        free(d);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

/* a junction or a link (at any level, the folder itself too) is removed as a link and never entered, so nothing outside
 * the scratch folder is touched */
void fx_remove_tree(const char *dir)
{
    size_t n = strlen(test_tmp());
    if (_strnicmp(dir, test_tmp(), n) || (dir[n] != '\\' && dir[n] != '/')) {
        CHECK(0);
        return;
    }
    DWORD attr = GetFileAttributesA(dir);
    if (attr == INVALID_FILE_ATTRIBUTES) return;
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT) {
        if (!RemoveDirectoryA(dir)) DeleteFileA(dir);
        return;
    }
    char *pat = fx_fmt("%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            char *p = fx_fmt("%s\\%s", dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveDirectoryA(p);
                else DeleteFileA(p);
            } else {
                SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL);
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) fx_remove_tree(p);
                else DeleteFileA(p);
            }
            free(p);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

bool fx_spin_until(App *app, bool (*cond)(App *), unsigned ms)
{
    ULONGLONG t0 = GetTickCount64();
    while (GetTickCount64() - t0 < ms) {
        tkc_update(app->tk);
        if (cond(app)) return true;
        Sleep(5);
    }
    return cond(app);
}
