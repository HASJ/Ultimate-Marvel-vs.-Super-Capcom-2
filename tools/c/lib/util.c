/* util: see util.h. */
#include "util.h"

#include <stdio.h>
#include <string.h>

#include "input_log.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

/* ---- errors and memory ---- */

_Thread_local void (*util_die_hook)(const char *msg) = NULL;

void util_die(const char *fmt, ...)
{
    va_list ap;
    char msg[512];
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    if (util_die_hook) util_die_hook(msg);
    fflush(stdout);
    fprintf(stderr, "error: %s\n", msg);
    exit(2);
}

void *util_xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);
    if (!p) util_die("out of memory (%zu bytes)", n);
    return p;
}

void *util_xcalloc(size_t count, size_t size)
{
    void *p = calloc(count ? count : 1, size ? size : 1);
    if (!p) util_die("out of memory (%zu x %zu bytes)", count, size);
    return p;
}

void *util_xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (!q) util_die("out of memory (%zu bytes)", n);
    return q;
}

char *util_xstrdup(const char *s)
{
    return util_xstrndup(s, strlen(s));
}

char *util_xstrndup(const char *s, size_t n)
{
    char *p = util_xmalloc(n + 1);
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

/* ---- StrBuf ---- */

static void sb_reserve(StrBuf *sb, size_t extra)
{
    size_t need = sb->len + extra + 1;
    if (need > sb->cap) {
        size_t cap = sb->cap ? sb->cap : 64;
        while (cap < need) cap *= 2;
        sb->s = util_xrealloc(sb->s, cap);
        sb->cap = cap;
    }
}

void sb_init(StrBuf *sb)
{
    sb->s = NULL;
    sb->len = sb->cap = 0;
    sb_reserve(sb, 0);
    sb->s[0] = '\0';
}

void sb_free(StrBuf *sb)
{
    free(sb->s);
    sb->s = NULL;
    sb->len = sb->cap = 0;
}

void sb_clear(StrBuf *sb)
{
    sb->len = 0;
    if (sb->s) sb->s[0] = '\0';
}

void sb_putc(StrBuf *sb, char c)
{
    sb_reserve(sb, 1);
    sb->s[sb->len++] = c;
    sb->s[sb->len] = '\0';
}

void sb_putn(StrBuf *sb, const char *s, size_t n)
{
    sb_reserve(sb, n);
    memcpy(sb->s + sb->len, s, n);
    sb->len += n;
    sb->s[sb->len] = '\0';
}

void sb_puts(StrBuf *sb, const char *s)
{
    sb_putn(sb, s, strlen(s));
}

void sb_vprintf(StrBuf *sb, const char *fmt, va_list ap)
{
    va_list ap2;
    int n;
    va_copy(ap2, ap);
    n = vsnprintf(NULL, 0, fmt, ap2);
    va_end(ap2);
    if (n < 0) util_die("sb_printf: bad format \"%s\"", fmt);
    sb_reserve(sb, (size_t)n);
    vsnprintf(sb->s + sb->len, (size_t)n + 1, fmt, ap);
    sb->len += (size_t)n;
}

void sb_printf(StrBuf *sb, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    sb_vprintf(sb, fmt, ap);
    va_end(ap);
}

char *sb_take(StrBuf *sb)
{
    char *s = sb->s ? sb->s : util_xstrdup("");
    sb->s = NULL;
    sb->len = sb->cap = 0;
    return s;
}

/* ---- StrList ---- */

void strlist_push_n(StrList *l, const char *s, size_t n)
{
    char *copy = util_xstrndup(s, n);
    VEC_PUSH(l, copy);
}

void strlist_push(StrList *l, const char *s)
{
    strlist_push_n(l, s, strlen(s));
}

void strlist_free(StrList *l)
{
    for (size_t i = 0; i < l->n; i++) free(l->v[i]);
    VEC_FREE(l);
}

char *strlist_join(const StrList *l, const char *sep)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < l->n; i++) {
        if (i) sb_puts(&sb, sep);
        sb_puts(&sb, l->v[i]);
    }
    return sb_take(&sb);
}

/* ---- StrMap ---- */

SmapVal smap_val_i(int64_t i)
{
    SmapVal v;
    memset(&v, 0, sizeof v);
    v.i = i;
    return v;
}

SmapVal smap_val_p(void *p)
{
    SmapVal v;
    memset(&v, 0, sizeof v);
    v.p = p;
    return v;
}

static uint32_t smap_hash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u;
    return h;
}

void smap_init(StrMap *m)
{
    memset(m, 0, sizeof *m);
}

void smap_free(StrMap *m)
{
    for (size_t i = 0; i < m->nent; i++) free(m->ent[i].key);
    free(m->ent);
    free(m->slots);
    memset(m, 0, sizeof *m);
}

/* The entry index of key, or (size_t)-1. */
static size_t smap_find(const StrMap *m, const char *key, uint32_t hash)
{
    if (m->nslots) {
        size_t mask = m->nslots - 1;
        for (size_t i = hash & mask;; i = (i + 1) & mask) {
            uint32_t s = m->slots[i];
            const SmapEntry *e;
            if (!s) break;
            e = &m->ent[s - 1];
            if (e->key && e->hash == hash && strcmp(e->key, key) == 0) return s - 1;
        }
    }
    return (size_t)-1;
}

/* Drop deleted entries and rebuild the table so it holds at least extra more entries at load <= 1/2. */
static void smap_rebuild(StrMap *m, size_t extra)
{
    size_t j = 0, nslots = 16;
    for (size_t i = 0; i < m->nent; i++) {
        if (m->ent[i].key) m->ent[j++] = m->ent[i];
    }
    m->nent = j;
    while (nslots < (m->nent + extra) * 2) nslots *= 2;
    free(m->slots);
    m->slots = util_xcalloc(nslots, sizeof *m->slots);
    m->nslots = nslots;
    for (size_t i = 0; i < m->nent; i++) {
        size_t mask = nslots - 1, k = m->ent[i].hash & mask;
        while (m->slots[k]) k = (k + 1) & mask;
        m->slots[k] = (uint32_t)(i + 1);
    }
}

bool smap_get(const StrMap *m, const char *key, SmapVal *out)
{
    size_t i = smap_find(m, key, smap_hash(key));
    if (i == (size_t)-1) return false;
    if (out) *out = m->ent[i].val;
    return true;
}

void smap_set(StrMap *m, const char *key, SmapVal val)
{
    uint32_t hash = smap_hash(key);
    size_t i = smap_find(m, key, hash), mask, k;
    if (i != (size_t)-1) {
        m->ent[i].val = val;
        return;
    }
    if ((m->nent + 1) * 4 > m->nslots * 3) smap_rebuild(m, 1);
    if (m->nent == m->capent) {
        m->capent = m->capent ? m->capent * 2 : 8;
        m->ent = util_xrealloc(m->ent, m->capent * sizeof *m->ent);
    }
    m->ent[m->nent].key = util_xstrdup(key);
    m->ent[m->nent].val = val;
    m->ent[m->nent].hash = hash;
    mask = m->nslots - 1;
    for (k = hash & mask; m->slots[k]; k = (k + 1) & mask) {
    }
    m->slots[k] = (uint32_t)(m->nent + 1);
    m->nent++;
    m->live++;
}

bool smap_del(StrMap *m, const char *key)
{
    size_t i = smap_find(m, key, smap_hash(key));
    if (i == (size_t)-1) return false;
    free(m->ent[i].key); /* the slot keeps pointing at the dead entry until the next rebuild */
    m->ent[i].key = NULL;
    m->live--;
    return true;
}

size_t smap_len(const StrMap *m)
{
    return m->live;
}

bool smap_next(const StrMap *m, size_t *it, const char **key, SmapVal *val)
{
    while (*it < m->nent) {
        const SmapEntry *e = &m->ent[(*it)++];
        if (e->key) {
            if (key) *key = e->key;
            if (val) *val = e->val;
            return true;
        }
    }
    return false;
}

void smap_copy(StrMap *dst, const StrMap *src)
{
    size_t it = 0;
    const char *key;
    SmapVal val;
    smap_init(dst);
    while (smap_next(src, &it, &key, &val)) smap_set(dst, key, val);
}

/* ---- files ---- */

unsigned char *util_read_bytes(const char *path, size_t *len)
{
    FILE *f;
    unsigned char *buf = NULL;
    size_t n = 0, cap = 0;
    input_log_note_read(path); /* before the open and the read: the state it takes is not newer than the content read */
    f = fopen(path, "rb");
    if (!f) return NULL;
    for (;;) {
        size_t got;
        if (cap - n < 65536) {
            cap = cap ? cap * 2 : 65536;
            buf = util_xrealloc(buf, cap + 1);
        }
        got = fread(buf + n, 1, cap - n, f);
        n += got;
        if (got == 0) break;
    }
    if (ferror(f)) {
        fclose(f);
        free(buf);
        return NULL;
    }
    fclose(f);
    buf[n] = '\0';
    if (len) *len = n;
    return buf;
}

unsigned char *util_read_bytes_utf8(const char *path, size_t *len)
{
#ifdef _WIN32
    int nw = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
    wchar_t *w;
    HANDLE h;
    LARGE_INTEGER size;
    unsigned char *buf;
    size_t n = 0;
    bool ok = true;
    if (nw <= 0) return NULL;
    w = util_xmalloc((size_t)nw * sizeof *w);
    MultiByteToWideChar(CP_UTF8, 0, path, -1, w, nw);
    h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    free(w);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx(h, &size) || size.QuadPart > 0x40000000) {
        CloseHandle(h);
        return NULL;
    }
    buf = util_xmalloc((size_t)size.QuadPart + 1);
    while (ok && n < (size_t)size.QuadPart) {
        DWORD got = 0;
        ok = ReadFile(h, buf + n, (DWORD)((size_t)size.QuadPart - n), &got, NULL) && got > 0; /* cut off meanwhile: no */
        n += got;
    }
    CloseHandle(h);
    if (!ok) {
        free(buf);
        return NULL;
    }
    buf[n] = '\0';
    if (len) *len = n;
    return buf;
#else
    return util_read_bytes(path, len);
#endif
}

char *util_read_text(const char *path)
{
    size_t n, j = 0;
    char *s = (char *)util_read_bytes(path, &n);
    if (!s) return NULL;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\r') {
            s[j++] = '\n';
            if (i + 1 < n && s[i + 1] == '\n') i++;
        } else {
            s[j++] = s[i];
        }
    }
    s[j] = '\0';
    return s;
}

static bool write_in_place(const char *path, const void *data, size_t len)
{
    FILE *f = fopen(path, "wb");
    bool ok;
    if (!f) return false;
    ok = len == 0 || fwrite(data, 1, len, f) == len;
    return fclose(f) == 0 && ok;
}

/* The number of names (hard links) the existing file at path has; 0 when there is no file or it cannot be asked. */
static unsigned long link_count(const char *path)
{
#ifdef _WIN32
    BY_HANDLE_FILE_INFORMATION info;
    unsigned long n = 0;
    HANDLE h = CreateFileA(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (GetFileInformationByHandle(h, &info) && !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        n = info.nNumberOfLinks;
    CloseHandle(h);
    return n;
#else
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode) ? (unsigned long)st.st_nlink : 0;
#endif
}

/* A file with more than one name (src_stage links the headers of a mirror to the repository's) is never written in place,
 * which would change every name's bytes: the new bytes go to a new file next to it, which then takes path's name, so the
 * other names keep the old file. */
static bool write_replacing(const char *path, const void *data, size_t len)
{
    static long serial;
    StrBuf tmp;
    bool ok;
    sb_init(&tmp);
#ifdef _WIN32
    sb_printf(&tmp, "%s.~wl%08lx%08lx", path, (unsigned long)GetCurrentProcessId(),
              (unsigned long)InterlockedIncrement(&serial));
#else
    sb_printf(&tmp, "%s.~wl%08lx", path, (unsigned long)++serial);
#endif
    ok = write_in_place(tmp.s, data, len);
#ifdef _WIN32
    ok = ok && MoveFileExA(tmp.s, path, MOVEFILE_REPLACE_EXISTING);
    if (!ok) DeleteFileA(tmp.s);
#else
    ok = ok && rename(tmp.s, path) == 0;
    if (!ok) remove(tmp.s);
#endif
    sb_free(&tmp);
    return ok;
}

bool util_write_bytes(const char *path, const void *data, size_t len)
{
    if (link_count(path) > 1) return write_replacing(path, data, len);
    return write_in_place(path, data, len);
}

bool util_write_text(const char *path, const char *text)
{
    StrBuf sb;
    bool ok;
    sb_init(&sb);
    for (const char *p = text; *p; p++) {
        if (*p == '\n') sb_putc(&sb, '\r');
        sb_putc(&sb, *p);
    }
    ok = util_write_bytes(path, sb.s, sb.len);
    sb_free(&sb);
    return ok;
}

bool util_write_text_like(const char *like_path, const char *path, const char *text)
{
    size_t n = 0;
    unsigned char *old = util_read_bytes(like_path, &n);
    bool crlf = old && memchr(old, '\r', n);
    free(old);
    if (crlf) return util_write_text(path, text);
    return util_write_bytes(path, text, strlen(text));
}

bool util_file_exists(const char *path)
{
    input_log_note_read(path);
#ifdef _WIN32
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st;
    return stat(path, &st) == 0;
#endif
}

static int glob_fold(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

/* Glob match with * and ?, ASCII case folded. */
static bool glob_match(const char *pat, const char *name)
{
    const char *star = NULL, *star_name = NULL;
    while (*name) {
        if (*pat == '*') {
            star = pat++;
            star_name = name;
        } else if (*pat == '?' || (*pat && glob_fold(*pat) == glob_fold(*name))) {
            pat++;
            name++;
        } else if (star) {
            pat = star + 1;
            name = ++star_name;
        } else {
            return false;
        }
    }
    while (*pat == '*') pat++;
    return *pat == '\0';
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

StrList util_list_dir(const char *dir, const char *pattern)
{
    StrList out = {0};
#ifdef _WIN32
    char *glob = util_path_join(dir, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(glob, &fd);
    free(glob);
    if (h == INVALID_HANDLE_VALUE) {
        input_log_note_dir(dir, pattern, &out);
        return out;
    }
    do {
        if (strcmp(fd.cFileName, ".") && strcmp(fd.cFileName, "..") && glob_match(pattern, fd.cFileName))
            strlist_push(&out, fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    struct dirent *ent;
    if (!d) {
        input_log_note_dir(dir, pattern, &out);
        return out;
    }
    while ((ent = readdir(d)) != NULL)
        if (strcmp(ent->d_name, ".") && strcmp(ent->d_name, "..") && glob_match(pattern, ent->d_name))
            strlist_push(&out, ent->d_name);
    closedir(d);
#endif
    if (out.n > 1) qsort(out.v, out.n, sizeof *out.v, cmp_str);
    input_log_note_dir(dir, pattern, &out);
    return out;
}

static bool is_sep(char c)
{
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

char *util_path_join(const char *a, const char *b)
{
    StrBuf sb;
    bool absolute = is_sep(b[0]);
#ifdef _WIN32
    absolute = absolute || (((b[0] | 0x20) >= 'a' && (b[0] | 0x20) <= 'z') && b[1] == ':');
#endif
    size_t la = strlen(a);
    if (absolute || la == 0) return util_xstrdup(b);
    if (b[0] == '\0') return util_xstrdup(a);
    sb_init(&sb);
    sb_puts(&sb, a);
    if (!is_sep(a[la - 1])) sb_putc(&sb, '/');
    sb_puts(&sb, b);
    return sb_take(&sb);
}

static bool is_dir(const char *path)
{
#ifdef _WIN32
    DWORD a = GetFileAttributesA(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

static void make_dir(const char *path)
{
#ifdef _WIN32
    CreateDirectoryA(path, NULL);
#else
    mkdir(path, 0777);
#endif
}

bool util_mkdirs(const char *dir)
{
    char *p = util_xstrdup(dir);
    size_t n = strlen(p);
    bool ok;
    while (n > 1 && is_sep(p[n - 1])) p[--n] = '\0';
    for (size_t i = 1; i < n; i++) {
        if (is_sep(p[i]) && !is_sep(p[i - 1])
#ifdef _WIN32
            && p[i - 1] != ':'
#endif
        ) {
            char c = p[i];
            p[i] = '\0';
            make_dir(p);
            p[i] = c;
        }
    }
    make_dir(p);
    ok = is_dir(p);
    free(p);
    return ok;
}

/* ---- Python integers ---- */

static int digit_val(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 99;
}

/* int() skips only the C whitespace set; the \x1c to \x1f of str.strip() are not skipped. */
static bool int_isspace(int c)
{
    return c == ' ' || (c >= '\t' && c <= '\r');
}

bool util_py_int(const char *s, int base, int64_t *out)
{
    const char *end;
    bool neg = false, prefixed = false, leading_zero = false, prev_digit = false;
    uint64_t limit, acc = 0;
    if (base != 0 && (base < 2 || base > 36)) util_die("util_py_int: bad base %d", base);
    while (*s && int_isspace((unsigned char)*s)) s++;
    end = s + strlen(s);
    while (end > s && int_isspace((unsigned char)end[-1])) end--;
    if (s < end && (*s == '+' || *s == '-')) neg = *s++ == '-';
    if (end - s >= 2 && s[0] == '0') {
        int c = s[1] | 0x20, pb = c == 'x' ? 16 : c == 'o' ? 8 : c == 'b' ? 2 : 0;
        if (pb && (base == 0 || base == pb)) {
            base = pb;
            s += 2;
            prefixed = true;
        }
    }
    if (base == 0) {
        base = 10;
        leading_zero = s < end && *s == '0';
    }
    if (prefixed && s < end && *s == '_') s++;
    limit = neg ? (uint64_t)INT64_MAX + 1 : (uint64_t)INT64_MAX;
    for (; s < end; s++) {
        int d;
        if (*s == '_') {
            if (!prev_digit) return false;
            prev_digit = false;
            continue;
        }
        d = digit_val((unsigned char)*s);
        if (d >= base) return false;
        if (acc > (limit - (uint64_t)d) / (uint64_t)base) util_die("integer too large for int64: %s", s);
        acc = acc * (uint64_t)base + (uint64_t)d;
        prev_digit = true;
    }
    if (!prev_digit) return false;
    if (leading_zero && acc != 0) return false;
    *out = neg ? (int64_t)(0 - acc) : (int64_t)acc;
    return true;
}

int64_t util_py_floordiv(int64_t a, int64_t b)
{
    int64_t q;
    if (b == 0) util_die("integer division or modulo by zero");
    if (b == -1) return util_sub(0, a);
    q = a / b;
    if (a % b != 0 && ((a < 0) != (b < 0))) q--;
    return q;
}

int64_t util_py_mod(int64_t a, int64_t b)
{
    int64_t r;
    if (b == 0) util_die("integer division or modulo by zero");
    if (b == -1) return 0;
    r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) r += b;
    return r;
}

int64_t util_add(int64_t a, int64_t b)
{
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) util_die("integer overflow: %lld + %lld", (long long)a, (long long)b);
    return a + b;
}

int64_t util_sub(int64_t a, int64_t b)
{
    if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b)) util_die("integer overflow: %lld - %lld", (long long)a, (long long)b);
    return a - b;
}

int64_t util_mul(int64_t a, int64_t b)
{
    if (a != 0 && b != 0) {
        bool bad;
        if (a > 0) bad = b > 0 ? a > INT64_MAX / b : b < INT64_MIN / a;
        else bad = b > 0 ? a < INT64_MIN / b : a < INT64_MAX / b;
        if (bad) util_die("integer overflow: %lld * %lld", (long long)a, (long long)b);
    }
    return a * b;
}

int64_t util_shl(int64_t a, int64_t count)
{
    if (count < 0) util_die("negative shift count");
    if (a == 0) return 0;
    if (count > 63 || (a > 0 && a > (INT64_MAX >> count)) || (a < 0 && a < (INT64_MIN >> count)))
        util_die("integer overflow: %lld << %lld", (long long)a, (long long)count);
    return (int64_t)((uint64_t)a << count);
}

int64_t util_shr(int64_t a, int64_t count)
{
    if (count < 0) util_die("negative shift count");
    if (count > 63) return a < 0 ? -1 : 0;
    return a >> count;
}

/* ---- Python strings ---- */

bool util_py_isspace(int c)
{
    return c == ' ' || (c >= '\t' && c <= '\r') || (c >= 0x1c && c <= 0x1f);
}

static char *strip_impl(const char *s, const char *chars, bool left, bool right)
{
    const char *b = s, *e = s + strlen(s);
#define STRIP_THIS(c) (chars ? ((c) != '\0' && strchr(chars, (c)) != NULL) : util_py_isspace((unsigned char)(c)))
    if (left) while (b < e && STRIP_THIS(*b)) b++;
    if (right) while (e > b && STRIP_THIS(e[-1])) e--;
#undef STRIP_THIS
    return util_xstrndup(b, (size_t)(e - b));
}

char *util_py_strip(const char *s) { return strip_impl(s, NULL, true, true); }
char *util_py_lstrip(const char *s) { return strip_impl(s, NULL, true, false); }
char *util_py_rstrip(const char *s) { return strip_impl(s, NULL, false, true); }
char *util_py_strip_chars(const char *s, const char *chars) { return strip_impl(s, chars, true, true); }
char *util_py_lstrip_chars(const char *s, const char *chars) { return strip_impl(s, chars, true, false); }
char *util_py_rstrip_chars(const char *s, const char *chars) { return strip_impl(s, chars, false, true); }

StrList util_py_split(const char *s, const char *sep)
{
    StrList out = {0};
    size_t ls = strlen(sep);
    const char *hit;
    if (ls == 0) util_die("empty separator");
    while ((hit = strstr(s, sep)) != NULL) {
        strlist_push_n(&out, s, (size_t)(hit - s));
        s = hit + ls;
    }
    strlist_push(&out, s);
    return out;
}

StrList util_py_split_ws(const char *s)
{
    StrList out = {0};
    for (;;) {
        const char *b;
        while (*s && util_py_isspace((unsigned char)*s)) s++;
        if (!*s) break;
        b = s;
        while (*s && !util_py_isspace((unsigned char)*s)) s++;
        strlist_push_n(&out, b, (size_t)(s - b));
    }
    return out;
}

StrList util_py_splitlines(const char *s, bool keepends)
{
    StrList out = {0};
    const char *start = s;
    while (*s) {
        unsigned char c = (unsigned char)*s;
        if (c == '\n' || c == '\r' || c == '\v' || c == '\f' || (c >= 0x1c && c <= 0x1e)) {
            size_t body = (size_t)(s - start);
            s += (c == '\r' && s[1] == '\n') ? 2 : 1;
            strlist_push_n(&out, start, keepends ? (size_t)(s - start) : body);
            start = s;
        } else {
            s++;
        }
    }
    if (*start) strlist_push(&out, start);
    return out;
}

bool util_startswith(const char *s, const char *prefix)
{
    return strncmp(s, prefix, strlen(prefix)) == 0;
}

bool util_endswith(const char *s, const char *suffix)
{
    size_t ls = strlen(s), lx = strlen(suffix);
    return lx <= ls && memcmp(s + ls - lx, suffix, lx) == 0;
}

size_t util_count(const char *s, const char *sub)
{
    size_t n = 0, ls = strlen(sub);
    const char *hit;
    if (ls == 0) return strlen(s) + 1;
    while ((hit = strstr(s, sub)) != NULL) {
        n++;
        s = hit + ls;
    }
    return n;
}

char *util_replace(const char *s, const char *old_s, const char *new_s)
{
    StrBuf sb;
    size_t lo = strlen(old_s);
    const char *hit;
    sb_init(&sb);
    if (lo == 0) {
        for (; *s; s++) {
            sb_puts(&sb, new_s);
            sb_putc(&sb, *s);
        }
        sb_puts(&sb, new_s);
        return sb_take(&sb);
    }
    while ((hit = strstr(s, old_s)) != NULL) {
        sb_putn(&sb, s, (size_t)(hit - s));
        sb_puts(&sb, new_s);
        s = hit + lo;
    }
    sb_puts(&sb, s);
    return sb_take(&sb);
}

/* ---- hashing ---- */

uint64_t util_fnv1a64(const void *data, size_t len)
{
    const unsigned char *p = data;
    uint64_t h = 14695981039346656037ull;
    for (size_t i = 0; i < len; i++) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}
