/* test_files: see test_files.h. */
#include "test_files.h"

#include <stdarg.h>
#include <string.h>
#include <windows.h>

wchar_t *test_files_wide(const char *utf8)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    wchar_t *w = util_xcalloc((size_t)(n > 0 ? n : 1), sizeof *w);
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, n);
    return w;
}

char *test_files_utf8(const wchar_t *w)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *s = util_xcalloc((size_t)(n > 0 ? n : 1), 1);
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    return s;
}

char *test_files_format(const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    return sb_take(&sb);
}

static char *swapped(const char *path, char from, char to)
{
    char *s = util_xstrdup(path);
    for (char *p = s; *p; p++)
        if (*p == from) *p = to;
    return s;
}

char *test_files_join(const char *dir, const char *name)
{
    size_t n = strlen(dir);
    char *s = test_files_format("%s%s%s", dir, n && dir[n - 1] != '/' && dir[n - 1] != '\\' ? "/" : "", name);
    char *out = swapped(s, '\\', '/');
    free(s);
    return out;
}

char *test_files_native(const char *path)
{
    return swapped(path, '/', '\\');
}

static char *ansi_of(const wchar_t *w)
{
    BOOL lost = FALSE;
    int n = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, w, -1, NULL, 0, NULL, &lost);
    char *s;
    if (n <= 0 || lost) return NULL;
    s = util_xmalloc((size_t)n);
    WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, w, -1, s, n, NULL, NULL);
    return s;
}

char *test_files_ansi(const char *path)
{
    wchar_t *w = test_files_wide(path), brief[1024];
    char *s = ansi_of(w);
    if (!s) {
        DWORD n = GetShortPathNameW(w, brief, (DWORD)(sizeof brief / sizeof brief[0]));
        if (n && n < sizeof brief / sizeof brief[0]) s = ansi_of(brief);
    }
    free(w);
    return s;
}

char *test_files_env(const char *name)
{
    wchar_t *w = test_files_wide(name), *value;
    DWORD n = GetEnvironmentVariableW(w, NULL, 0);
    char *s = NULL;
    if (n > 1) {
        value = util_xcalloc(n, sizeof *value);
        if (GetEnvironmentVariableW(w, value, n) < n) s = test_files_utf8(value);
        free(value);
    }
    free(w);
    return s;
}

TestFilesState test_files_state(const char *path)
{
    wchar_t *w = test_files_wide(path);
    DWORD a = GetFileAttributesW(w), e = GetLastError();
    free(w);
    if (a != INVALID_FILE_ATTRIBUTES) return a & FILE_ATTRIBUTE_DIRECTORY ? TEST_FILES_FOLDER : TEST_FILES_FILE;
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? TEST_FILES_NONE : TEST_FILES_UNKNOWN;
}

static bool stamp_by_handle(const wchar_t *w, TestFileStamp *out)
{
    HANDLE h = CreateFileW(w, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    BY_HANDLE_FILE_INFORMATION id;
    FILE_BASIC_INFO basic;
    bool ok;
    if (h == INVALID_HANDLE_VALUE) return false;
    ok = GetFileInformationByHandle(h, &id) && GetFileInformationByHandleEx(h, FileBasicInfo, &basic, sizeof basic);
    CloseHandle(h);
    if (!ok) return false;
    out->volume = id.dwVolumeSerialNumber;
    out->index = (uint64_t)id.nFileIndexHigh << 32 | id.nFileIndexLow;
    out->size = (uint64_t)id.nFileSizeHigh << 32 | id.nFileSizeLow;
    out->written = basic.LastWriteTime.QuadPart;
    out->changed = basic.ChangeTime.QuadPart;
    return true;
}

/* What GetFileInformationByName gives for FileStatBasicByNameInfo (FILE_STAT_BASIC_INFORMATION, which older headers lack). */
typedef struct {
    LARGE_INTEGER file, created, read, written, changed, allocated, size;
    ULONG attributes, tag, links, device, traits, reserved;
    LARGE_INTEGER volume;
    BYTE file128[16];
} StatByName;
_Static_assert(sizeof(StatByName) == 104, "as Windows has it");

/* The state and the stamp of a file by one call that opens no handle: a tenth of the processor time of the two calls and the
 * handle that they take otherwise. False when it says nothing for certain: Windows before 11 24H2, a link, a file it may not
 * look at. */
static bool look_by_name(const wchar_t *w, TestFilesState *state, TestFileStamp *out)
{
    enum { STAT_BASIC = 3 };
    typedef BOOL(WINAPI * ByName)(PCWSTR, int, PVOID, ULONG);
    static _Thread_local bool known;
    static _Thread_local ByName by_name;
    StatByName s;
    if (!known) {
        HMODULE m = GetModuleHandleW(L"kernelbase.dll");
        FARPROC p = m ? GetProcAddress(m, "GetFileInformationByName") : NULL;
        memcpy(&by_name, &p, sizeof by_name);
        known = true;
    }
    if (!by_name) return false;
    if (!by_name(w, STAT_BASIC, &s, sizeof s)) {
        DWORD e = GetLastError();
        *state = TEST_FILES_NONE;
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
    }
    if (s.attributes & FILE_ATTRIBUTE_REPARSE_POINT) return false;
    *state = s.attributes & FILE_ATTRIBUTE_DIRECTORY ? TEST_FILES_FOLDER : TEST_FILES_FILE;
    out->volume = s.volume.LowPart; /* all that a handle tells of it */
    out->index = (uint64_t)s.file.QuadPart;
    out->size = (uint64_t)s.size.QuadPart;
    out->written = s.written.QuadPart;
    out->changed = s.changed.QuadPart;
    return true;
}

bool test_files_stamp(const char *path, TestFileStamp *out)
{
    wchar_t *w = test_files_wide(path);
    TestFilesState state;
    TestFileStamp s;
    bool ok = look_by_name(w, &state, &s);
    if (ok && state != TEST_FILES_NONE) *out = s;
    else ok = !ok && stamp_by_handle(w, out);
    free(w);
    return ok;
}

TestFilesState test_files_look(const char *path, TestFileStamp *out)
{
    wchar_t *w = test_files_wide(path);
    TestFilesState state;
    if (!look_by_name(w, &state, out)) {
        state = test_files_state(path);
        if (state == TEST_FILES_FILE && !stamp_by_handle(w, out)) state = TEST_FILES_UNKNOWN;
    }
    free(w);
    return state;
}

bool test_files_same(const TestFileStamp *a, const TestFileStamp *b)
{
    return a->volume == b->volume && a->index == b->index && a->size == b->size && a->written == b->written &&
           a->changed == b->changed;
}

int64_t test_files_now(void)
{
    FILETIME t;
    GetSystemTimeAsFileTime(&t);
    return (int64_t)((uint64_t)t.dwHighDateTime << 32 | t.dwLowDateTime);
}

static int by_text(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

bool test_files_list(const char *dir, bool folders, StrList *out)
{
    char *pattern = test_files_join(dir, "*");
    wchar_t *w = test_files_wide(pattern);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(w, &fd);
    bool ok = h != INVALID_HANDLE_VALUE;
    memset(out, 0, sizeof *out);
    free(w);
    free(pattern);
    if (!ok) return GetLastError() == ERROR_FILE_NOT_FOUND; /* the root of a drive without a file */
    do {
        if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0 &&
            ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) == folders) {
            char *name = test_files_utf8(fd.cFileName);
            VEC_PUSH(out, name);
        }
    } while (FindNextFileW(h, &fd));
    ok = GetLastError() == ERROR_NO_MORE_FILES;
    FindClose(h);
    if (out->n) qsort(out->v, out->n, sizeof *out->v, by_text);
    return ok;
}

static bool walk(const char *dir, const char *prefix, int depth, StrList *out)
{
    StrList files, folders;
    bool ok = depth < 40 && test_files_list(dir, false, &files);
    if (!ok) return false;
    for (size_t i = 0; i < files.n; i++) {
        char *path = test_files_format("%s%s", prefix, files.v[i]);
        VEC_PUSH(out, path);
    }
    strlist_free(&files);
    ok = test_files_list(dir, true, &folders);
    for (size_t i = 0; ok && i < folders.n; i++) {
        char *below = test_files_join(dir, folders.v[i]), *path = test_files_format("%s%s/", prefix, folders.v[i]);
        ok = walk(below, path, depth + 1, out);
        free(below);
        free(path);
    }
    strlist_free(&folders);
    return ok;
}

bool test_files_walk(const char *dir, StrList *out)
{
    memset(out, 0, sizeof *out);
    return walk(dir, "", 0, out);
}

static char folded(char c, bool ignore_case)
{
    return ignore_case && c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
}

bool test_files_match(const char *p, const char *s, bool ignore_case)
{
    for (; *p; p++, s++) {
        if (*p == '*') {
            bool cross = p[1] == '*';
            if (cross && p[2] == '/') { /* any folders, or none */
                if (test_files_match(p + 3, s, ignore_case)) return true;
                for (; *s; s++)
                    if (*s == '/' && test_files_match(p + 3, s + 1, ignore_case)) return true;
                return false;
            }
            p += cross ? 2 : 1;
            for (;; s++) {
                if (test_files_match(p, s, ignore_case)) return true;
                if (!*s || (*s == '/' && !cross)) return false;
            }
        }
        if (!*s || (*p == '?' ? *s == '/' : folded(*p, ignore_case) != folded(*s, ignore_case))) return false;
    }
    return !*s;
}

bool test_files_is_pattern(const char *s)
{
    return strpbrk(s, "*?") != NULL;
}

bool test_files_mkdirs(const char *dir)
{
    char *p = util_xstrdup(dir);
    bool ok;
    for (size_t i = 1; p[i]; i++) {
        char c = p[i];
        wchar_t *w;
        if ((c != '/' && c != '\\') || p[i - 1] == ':') continue;
        p[i] = '\0';
        w = test_files_wide(p);
        CreateDirectoryW(w, NULL);
        free(w);
        p[i] = c;
    }
    {
        wchar_t *w = test_files_wide(p);
        CreateDirectoryW(w, NULL);
        free(w);
    }
    ok = test_files_state(p) == TEST_FILES_FOLDER;
    free(p);
    return ok;
}

bool test_files_write(const char *path, const void *data, size_t len)
{
    wchar_t *w = test_files_wide(path);
    HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD put = 0;
    bool ok;
    free(w);
    if (h == INVALID_HANDLE_VALUE) return false;
    ok = WriteFile(h, data, (DWORD)len, &put, NULL) && put == len && FlushFileBuffers(h);
    return CloseHandle(h) && ok;
}

char *test_files_read_text(const char *path)
{
    size_t n, k = 0;
    char *s = (char *)util_read_bytes_utf8(path, &n);
    if (!s || strlen(s) != n) {
        free(s);
        return NULL;
    }
    for (size_t i = 0; i < n; i++)
        if (s[i] != '\r' || s[i + 1] != '\n') s[k++] = s[i];
    s[k] = '\0';
    return s;
}
