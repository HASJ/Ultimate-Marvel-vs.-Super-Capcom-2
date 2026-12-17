#include "scratch_fixture.h"

#include <stdarg.h>
#include <string.h>
#include <windows.h>

#include "app_test.h"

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
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        char *s = fx_fmt("%s\\%s", src, fd.cFileName), *d = fx_fmt("%s\\%s", dst, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { /* a junction or a link: never followed */
        } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            fx_copy_tree(s, d);
        } else {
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
