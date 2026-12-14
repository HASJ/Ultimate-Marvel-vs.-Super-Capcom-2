/* balance_doc: see balance_doc.h. The document is held as lines, each with its own line end, so that a line the editor
 * does not own is written back with the bytes it was read with; the README's list of files is written the same way. */
#include "balance_doc.h"

#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "constants.h"

static const char *nz(const char *s)
{
    return s ? s : "";
}

static bool given(const char *s)
{
    return s && strcmp(s, "-");
}

static char *cat3(const char *a, const char *b, const char *c)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s%s%s", nz(a), nz(b), nz(c));
    return sb_take(&sb);
}

/* ---- the changes ---- */

void balance_change_init(BalanceChange *c, const char *input, const char *name, const char *sub, const char *field,
                         const char *old_text, const char *new_text, const char *what)
{
    memset(c, 0, sizeof *c);
    c->input = input && *input ? util_xstrdup(input) : NULL;
    c->name = name && *name && (!input || strcmp(name, input)) ? util_xstrdup(name) : NULL;
    char *prefix = sub && *sub ? cat3(sub, ": ", "") : util_xstrdup("");
    what = nz(what);
    field = nz(field);
    c->text = cat3(prefix, what, "");
    c->rest = util_xstrdup("");
    if (given(old_text) && given(new_text)) {
        StrBuf std;
        sb_init(&std);
        sb_printf(&std, "%s%s%s to %s", field, *field ? " " : "", old_text, new_text);
        if (!strncmp(what, std.s, std.len)) {
            c->key = cat3(prefix, field, *field ? " " : "");
            c->old_text = util_xstrdup(old_text);
            c->new_text = util_xstrdup(new_text);
            free(c->rest);
            c->rest = util_xstrdup(what + std.len);
        }
        sb_free(&std);
    }
    if (!c->key && *field && !strncmp(what, field, strlen(field))) c->key = cat3(prefix, field, "");
    else if (!c->key && *prefix) c->key = util_xstrdup(prefix);
    free(prefix);
}

void balance_change_free(BalanceChange *c)
{
    free(c->input);
    free(c->name);
    free(c->key);
    free(c->old_text);
    free(c->new_text);
    free(c->rest);
    free(c->text);
    memset(c, 0, sizeof *c);
}

void balance_changes_free(BalanceChangeVec *v)
{
    for (size_t i = 0; i < v->n; i++) balance_change_free(&v->v[i]);
    VEC_FREE(v);
}

void balance_result_free(BalanceResult *r)
{
    free(r->text);
    free(r->heading);
    memset(r, 0, sizeof *r);
}

/* ---- the lines ---- */

typedef struct {
    char *text; /* without its line end */
    char *eol;  /* "\n", "\r\n", "\r" or "" (the last line without one) */
    bool fresh; /* written by this apply: no later change of the same apply rewrites it */
} Line;
typedef VEC(Line) Lines;

typedef struct {
    Lines l;
    const char *eol; /* the line end of new lines */
} Doc;

static void doc_read(Doc *d, const char *text, size_t len)
{
    size_t i = 0;
    while (i < len) {
        size_t j = i;
        while (j < len && text[j] != '\n' && text[j] != '\r') j++;
        size_t e = j;
        if (j < len && text[j] == '\r') j++;
        if (j < len && text[j] == '\n' && (j == e || text[j - 1] == '\r')) j++;
        Line line = {util_xstrndup(text + i, e - i), util_xstrndup(text + e, j - e), false};
        VEC_PUSH(&d->l, line);
        i = j;
    }
    d->eol = "\n";
    for (size_t k = 0; k < d->l.n; k++)
        if (*d->l.v[k].eol) {
            d->eol = d->l.v[k].eol;
            break;
        }
}

static char *doc_text(const Doc *d, size_t *len);

static void doc_free(Doc *d)
{
    for (size_t i = 0; i < d->l.n; i++) {
        free(d->l.v[i].text);
        free(d->l.v[i].eol);
    }
    VEC_FREE(&d->l);
}

static void doc_insert(Doc *d, size_t at, char *text)
{
    if (at == d->l.n && at && !*d->l.v[at - 1].eol) { /* the last line gets a line end before a line follows it */
        free(d->l.v[at - 1].eol);
        d->l.v[at - 1].eol = util_xstrdup(d->eol);
    }
    Line line = {text, util_xstrdup(d->eol), true};
    VEC_PUSH(&d->l, line);
    memmove(&d->l.v[at + 1], &d->l.v[at], (d->l.n - at - 1) * sizeof *d->l.v);
    d->l.v[at] = line;
}

static void doc_delete(Doc *d, size_t at)
{
    free(d->l.v[at].text);
    free(d->l.v[at].eol);
    memmove(&d->l.v[at], &d->l.v[at + 1], (d->l.n - at - 1) * sizeof *d->l.v);
    d->l.n--;
}

static const char *text_of(const Doc *d, size_t i)
{
    return d->l.v[i].text;
}

static bool blank(const char *s)
{
    for (; *s; s++)
        if (*s != ' ' && *s != '\t') return false;
    return true;
}

static bool indented(const char *s)
{
    return *s == ' ' || *s == '\t';
}

/* the text of a "# " or "## " heading line after its marks, else NULL; the first line may start with a UTF-8 byte order
 * mark */
static const char *heading_text(const char *s)
{
    if (!strncmp(s, "\xEF\xBB\xBF", 3)) s += 3;
    if (!strncmp(s, "# ", 2)) return s + 2;
    if (!strncmp(s, "## ", 3)) return s + 3;
    return NULL;
}

/* the text of an item line after its bullet ("- " or "* ") and its marker ("[]", "[x]", ...), or NULL when the line is
 * no item; *marker_end (when given) is the offset of that text in the line */
static const char *item_text(const char *s, size_t *off)
{
    const char *p = s;
    while (*p == ' ' || *p == '\t') p++;
    if ((*p != '-' && *p != '*') || p[1] != ' ') return NULL;
    p += 2;
    if (*p == '[') {
        const char *close = strchr(p, ']');
        if (close && close - p <= 2) {
            p = close + 1;
            if (*p == ' ') p++;
        }
    }
    if (off) *off = (size_t)(p - s);
    return p;
}

static bool owned(const char *s)
{
    return util_endswith(s, BALANCE_DOC_SUFFIX);
}

static int lower(int c)
{
    return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c;
}

static bool ieq_n(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (lower((unsigned char)a[i]) != lower((unsigned char)b[i]) || !a[i]) return false;
    return true;
}

static bool ieq(const char *a, const char *b)
{
    size_t n = strlen(a);
    return n == strlen(b) && ieq_n(a, b, n);
}

/* text starts with word, case ignored, and the word ends there */
static bool starts_with_word(const char *text, const char *word)
{
    size_t n = strlen(word);
    if (!n || !ieq_n(text, word, n)) return false;
    char c = text[n];
    return !c || c == ' ' || c == '(' || c == ',' || c == ':' || c == ';' || c == '\t';
}

/* ---- the character's section ---- */

/* the first or last word of name is h, case ignored (a word in brackets does not count) */
static bool end_word_is(const char *name, const char *h)
{
    const char *first_end = strchr(name, ' ');
    const char *last = strrchr(name, ' ');
    size_t hn = strlen(h);
    if (!first_end) return false; /* one word: the whole name */
    if (*name != '(' && (size_t)(first_end - name) == hn && ieq_n(name, h, hn)) return true;
    last++;
    return *last != '(' && ieq(last, h);
}

static bool heading_names(const char *heading, const char *character)
{
    if (ieq(heading, character)) return true;
    if (!end_word_is(character, heading)) return false;
    for (size_t i = 0; i < CONSTANTS_N_CHARACTERS; i++) { /* a word another character's name has as well is no match */
        const char *other = constants_characters[i].name;
        if (ieq(other, character)) continue;
        if (ieq(other, heading) || end_word_is(other, heading)) return false;
    }
    return true;
}

/* the heading line of the character, or d->l.n */
static size_t find_heading(const Doc *d, const char *character, char **spelled)
{
    for (size_t i = 0; i < d->l.n; i++) {
        const char *h = heading_text(text_of(d, i));
        if (!h) continue;
        char *trimmed = util_py_strip(h);
        bool hit = heading_names(trimmed, character);
        if (hit && spelled) *spelled = trimmed;
        else free(trimmed);
        if (hit) return i;
    }
    return d->l.n;
}

static size_t section_end(const Doc *d, size_t h)
{
    size_t e = h + 1;
    while (e < d->l.n && !heading_text(text_of(d, e))) e++;
    return e;
}

/* the line after the last line of [from, to) that is not blank (from when all are) */
static size_t after_last_text(const Doc *d, size_t from, size_t to)
{
    size_t k = to;
    while (k > from + 1 && blank(text_of(d, k - 1))) k--;
    return k;
}

static size_t add_heading(Doc *d, const char *character)
{
    size_t n = d->l.n;
    if (n && !blank(text_of(d, n - 1))) doc_insert(d, n++, util_xstrdup(""));
    doc_insert(d, n, cat3("# ", character, ""));
    return n;
}

/* ---- the move's item ---- */

static bool is_top_item(const char *s)
{
    return !indented(s) && item_text(s, NULL) != NULL;
}

/* the end of the item at i: the first line after it that starts at the margin, or the section's end */
static size_t item_end(const Doc *d, size_t i, size_t e)
{
    size_t j = i + 1;
    while (j < e && (blank(text_of(d, j)) || indented(text_of(d, j)))) j++;
    return j;
}

static bool item_is_move(const char *t, const BalanceChange *c)
{
    if (!c->input) return starts_with_word(t, "General");
    return starts_with_word(t, c->input) || (c->name && starts_with_word(t, c->name));
}

/* the top-level item of the change's move in the section [h, e), or e; an item that starts with the input wins over
 * one that starts with the name */
static size_t find_item(const Doc *d, size_t h, size_t e, const BalanceChange *c)
{
    size_t by_name = e;
    for (size_t i = h + 1; i < e; i++) {
        if (!is_top_item(text_of(d, i))) continue;
        const char *t = item_text(text_of(d, i), NULL);
        if (c->input ? starts_with_word(t, c->input) : starts_with_word(t, "General")) return i;
        if (by_name == e && item_is_move(t, c)) by_name = i;
    }
    return by_name;
}

static size_t add_item(Doc *d, size_t h, size_t e, const BalanceChange *c)
{
    size_t at = after_last_text(d, h, e);
    if (at == h + 1) doc_insert(d, at++, util_xstrdup("")); /* a heading with nothing under it yet */
    StrBuf sb;
    sb_init(&sb);
    if (c->input) {
        sb_printf(&sb, "- %s", c->input);
        if (c->name) sb_printf(&sb, " (%s)", c->name);
    } else {
        sb_puts(&sb, "- General");
    }
    sb_puts(&sb, BALANCE_DOC_SUFFIX);
    doc_insert(d, at, sb_take(&sb));
    return at;
}

/* the body of an owned child line: its text without the suffix (malloc'ed), or NULL */
static char *owned_body(const char *line)
{
    if (!indented(line) || !owned(line)) return NULL;
    const char *t = item_text(line, NULL);
    if (!t) return NULL;
    return util_xstrndup(t, strlen(t) - strlen(BALANCE_DOC_SUFFIX));
}

/* the owned child line of the item [i, j) with the change's identity (not one this apply wrote), or j */
static size_t find_owned(const Doc *d, size_t i, size_t j, const BalanceChange *c)
{
    for (size_t k = i + 1; k < j; k++) {
        if (d->l.v[k].fresh) continue;
        char *body = owned_body(text_of(d, k));
        bool hit = body && (c->key ? !strncmp(body, c->key, strlen(c->key)) : !strcmp(body, c->text));
        free(body);
        if (hit) return k;
    }
    return j;
}

/* the line k with its text replaced by body, its indent, bullet and marker kept */
static void rewrite(Doc *d, size_t k, const char *body)
{
    size_t off = 0;
    item_text(text_of(d, k), &off);
    StrBuf sb;
    sb_init(&sb);
    sb_putn(&sb, text_of(d, k), off);
    sb_printf(&sb, "%s%s", body, BALANCE_DOC_SUFFIX);
    free(d->l.v[k].text);
    d->l.v[k].text = sb_take(&sb);
    d->l.v[k].fresh = true;
}

/* one change into the section of heading h */
static void apply_one(Doc *d, size_t h, const BalanceChange *c, BalanceResult *r)
{
    size_t e = section_end(d, h);
    size_t i = find_item(d, h, e, c);
    if (i < e) {
        size_t j = item_end(d, i, e);
        size_t k = find_owned(d, i, j, c);
        if (k < j) {
            char *body = owned_body(text_of(d, k));
            const char *after = body + (c->key ? strlen(c->key) : 0);
            const char *to = c->old_text ? strstr(after, " to ") : NULL;
            if (to) { /* the first old value stays */
                char *first = util_xstrndup(after, (size_t)(to - after));
                if (!strcmp(first, c->new_text)) {
                    doc_delete(d, k);
                    r->removed++;
                    j--;
                    bool empty = true; /* an owned move item with no child left goes too */
                    for (size_t q = i + 1; q < j && empty; q++) empty = blank(text_of(d, q));
                    if (empty && owned(text_of(d, i))) doc_delete(d, i);
                } else {
                    StrBuf sb;
                    sb_init(&sb);
                    sb_printf(&sb, "%s%s to %s%s", nz(c->key), first, c->new_text, nz(c->rest));
                    rewrite(d, k, sb.s);
                    sb_free(&sb);
                    r->written++;
                }
                free(first);
            } else if (strcmp(body, c->text)) {
                rewrite(d, k, c->text);
                r->written++;
            }
            free(body);
            return;
        }
    } else {
        i = add_item(d, h, e, c);
        e = section_end(d, h);
    }
    size_t at = after_last_text(d, i, item_end(d, i, e));
    doc_insert(d, at, cat3("  - [x] ", c->text, BALANCE_DOC_SUFFIX));
    r->written++;
}

bool balance_doc_apply(const char *text, size_t len, const char *character, const BalanceChange *changes, size_t n,
                       BalanceResult *out)
{
    memset(out, 0, sizeof *out);
    if (!character || !*character) return false;
    Doc d = {0};
    doc_read(&d, text, len);
    size_t h = find_heading(&d, character, &out->heading);
    if (h == d.l.n && n) {
        h = add_heading(&d, character);
        out->heading = util_xstrdup(character);
        out->new_heading = true;
    }
    if (!out->heading) out->heading = util_xstrdup(character);
    for (size_t i = 0; i < n; i++) apply_one(&d, h, &changes[i], out);
    out->text = doc_text(&d, &out->len);
    doc_free(&d);
    return true;
}

/* ---- the character's file ---- */

/* the file name of a character with no document yet: its name in lower case, each run of other characters a '-' */
static char *file_name(const char *character)
{
    StrBuf sb;
    sb_init(&sb);
    bool gap = false;
    for (const char *p = character; *p; p++) {
        int c = lower((unsigned char)*p);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            if (gap && sb.len) sb_putc(&sb, '-');
            sb_putc(&sb, (char)c);
            gap = false;
        } else {
            gap = true;
        }
    }
    sb_puts(&sb, ".md");
    return sb_take(&sb);
}

/* the document at path has a heading that names the character */
static bool file_names(const char *path, const char *character)
{
    size_t len = 0;
    unsigned char *text = util_read_bytes(path, &len);
    if (!text) return false;
    Doc d = {0};
    doc_read(&d, (const char *)text, len);
    bool hit = find_heading(&d, character, NULL) < d.l.n;
    doc_free(&d);
    free(text);
    return hit;
}

static const char *group_of(const char *character);

/* the folder of the character's documents: BALANCE_DOC_DIR/<its company in lower case> ("docs/balance/capcom"), or
   BALANCE_DOC_DIR itself for a character of neither company (malloc'ed) */
static char *company_dir(const char *character)
{
    const char *group = group_of(character);
    if (!group) return util_xstrdup(BALANCE_DOC_DIR);
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s/", BALANCE_DOC_DIR);
    for (const char *p = group; *p; p++) sb_putc(&sb, (char)lower((unsigned char)*p));
    return sb_take(&sb);
}

char *balance_doc_rel_path(const char *root, const char *character)
{
    char *rel_dir = company_dir(character);
    char *dir = util_path_join(root, rel_dir);
    StrList files = util_list_dir(dir, "*.md");
    char *name = NULL;
    for (size_t i = 0; i < files.n && !name; i++) {
        char *path = util_path_join(dir, files.v[i]);
        if (file_names(path, character)) name = util_xstrdup(files.v[i]);
        free(path);
    }
    if (!name) name = file_name(character);
    char *rel = cat3(rel_dir, "/", name);
    free(name);
    strlist_free(&files);
    free(dir);
    free(rel_dir);
    return rel;
}

char *balance_doc_path(const char *root, const char *character)
{
    char *rel = balance_doc_rel_path(root, character);
    char *p = util_path_join(root, rel);
    free(rel);
#ifdef _WIN32
    for (char *s = p; *s; s++)
        if (*s == '/') *s = '\\';
#endif
    return p;
}

/* ---- the file ---- */

static char *err_fmt(const char *what, const char *path)
{
    return cat3(what, ": ", path);
}

static bool read_only(const char *path)
{
#ifdef _WIN32
    DWORD attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_READONLY);
#else
    (void)path;
    return false;
#endif
}

/* the text through a temporary file in the same folder (path + ".<process id>.tmp") renamed over path */
static bool write_over(const char *path, const char *text, size_t len)
{
    StrBuf tmp;
    sb_init(&tmp);
#ifdef _WIN32
    sb_printf(&tmp, "%s.%lu.tmp", path, (unsigned long)GetCurrentProcessId());
    bool ok = util_write_bytes(tmp.s, text, len) &&
              MoveFileExA(tmp.s, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) (void)DeleteFileA(tmp.s);
#else
    sb_printf(&tmp, "%s.%ld.tmp", path, (long)getpid());
    bool ok = util_write_bytes(tmp.s, text, len) && rename(tmp.s, path) == 0;
    if (!ok) (void)remove(tmp.s);
#endif
    sb_free(&tmp);
    return ok;
}

static char *doc_text(const Doc *d, size_t *len)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < d->l.n; i++) sb_printf(&sb, "%s%s", d->l.v[i].text, d->l.v[i].eol);
    *len = sb.len;
    return sb_take(&sb);
}

/* the folder of a new document (its company's, under BALANCE_DOC_DIR), made when the folder above it is there: a missing
   BALANCE_DOC_DIR still fails the write */
static void make_company_folder(const char *path)
{
    char *dir = util_xstrdup(path);
    char *cut = NULL;
    for (char *s = dir; *s; s++)
        if (*s == '/' || *s == '\\') cut = s;
    if (cut) {
        *cut = 0;
        char *up = util_xstrdup(dir);
        char *upcut = NULL;
        for (char *s = up; *s; s++)
            if (*s == '/' || *s == '\\') upcut = s;
        if (upcut) *upcut = 0;
        if (!util_file_exists(dir) && upcut && util_file_exists(up)) (void)util_mkdirs(dir);
        free(up);
    }
    free(dir);
}

bool balance_doc_update_file(const char *path, const char *character, const BalanceChange *changes, size_t n,
                             BalanceResult *out, char **err)
{
    memset(out, 0, sizeof *out);
    *err = NULL;
    if (read_only(path)) {
        *err = err_fmt("The balance document is read-only", path);
        return false;
    }
    size_t len = 0;
    unsigned char *text = NULL;
    const bool existed = util_file_exists(path);
    if (existed) { /* a character with no document yet: an empty one */
        text = util_read_bytes(path, &len);
        if (!text) {
            *err = err_fmt("The balance document cannot be read", path);
            return false;
        }
    }
    if (!balance_doc_apply(text ? (const char *)text : "", len, character, changes, n, out)) {
        free(text);
        *err = err_fmt("No heading can be placed for a character without a name in", path);
        return false;
    }
    bool same = out->len == len && (!len || !memcmp(out->text, text, len));
    free(text);
    if (same) return true;
    if (!existed) make_company_folder(path);
    if (!write_over(path, out->text, out->len)) {
        balance_result_free(out);
        *err = err_fmt("The balance document cannot be written", path);
        return false;
    }
    out->new_file = !existed;
    return true;
}

/* ---- the README's list of files ---- */

/* the group of the character's side, or NULL */
static const char *group_of(const char *character)
{
    for (size_t i = 0; i < CONSTANTS_N_CHARACTERS; i++) {
        if (!ieq(constants_characters[i].name, character)) continue;
        if (constants_characters[i].side == CONST_SIDE_CAPCOM) return "Capcom";
        return constants_characters[i].side == CONST_SIDE_MARVEL ? "Marvel" : NULL;
    }
    return NULL;
}

/* the name [from, to) of a list line against name, case ignored, as strcmp orders them */
static int name_order(const char *from, const char *to, const char *name)
{
    for (; from < to && *name; from++, name++) {
        int a = lower((unsigned char)*from), b = lower((unsigned char)*name);
        if (a != b) return a - b;
    }
    return from < to ? 1 : *name ? -1 : 0;
}

/* the line of the group's "- <group>" item, or d->l.n */
static size_t find_group(const Doc *d, const char *group)
{
    for (size_t i = 0; i < d->l.n; i++) {
        if (!is_top_item(text_of(d, i))) continue;
        char *t = util_py_strip(item_text(text_of(d, i), NULL));
        bool hit = ieq(t, group);
        free(t);
        if (hit) return i;
    }
    return d->l.n;
}

/* where the character's line goes among the lines under the group's line g */
static size_t list_place(const Doc *d, size_t g, const char *character)
{
    size_t at = g + 1;
    for (size_t k = g + 1; k < d->l.n; k++) {
        const char *s = text_of(d, k);
        if (blank(s)) continue;
        if (!indented(s)) break;
        const char *t = item_text(s, NULL);
        const char *close = t && *t == '[' ? strchr(t, ']') : NULL;
        if (close && name_order(t + 1, close, character) > 0) break;
        at = k + 1;
    }
    return at;
}

BalanceList balance_doc_list_add(const char *root, const char *character, const char *file)
{
    char *path = util_path_join(root, BALANCE_DOC_LIST);
    size_t len = 0;
    unsigned char *text = util_file_exists(path) ? util_read_bytes(path, &len) : NULL;
    if (!text) {
        BalanceList r = util_file_exists(path) ? BALANCE_LIST_NOT_WRITTEN : BALANCE_LIST_NO_README;
        free(path);
        return r;
    }
    Doc d = {0};
    doc_read(&d, (const char *)text, len);
    free(text);
    BalanceList r = BALANCE_LIST_ADDED;
    char *link = cat3("](", file, ")");
    for (size_t i = 0; i < d.l.n && r == BALANCE_LIST_ADDED; i++)
        if (item_text(text_of(&d, i), NULL) && strstr(text_of(&d, i), link)) r = BALANCE_LIST_THERE;
    free(link);
    const char *group = group_of(character);
    const size_t g = group ? find_group(&d, group) : d.l.n;
    if (r == BALANCE_LIST_ADDED && g == d.l.n) r = BALANCE_LIST_NO_GROUP;
    if (r == BALANCE_LIST_ADDED) {
        StrBuf line;
        sb_init(&line);
        sb_printf(&line, "  - [%s](%s)", character, file);
        doc_insert(&d, list_place(&d, g, character), sb_take(&line));
        size_t n = 0;
        char *out = doc_text(&d, &n);
        if (read_only(path) || !write_over(path, out, n)) r = BALANCE_LIST_NOT_WRITTEN;
        free(out);
    }
    doc_free(&d);
    free(path);
    return r;
}
