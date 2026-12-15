/* gen_source_map: writes docs/source_map/, the map of the game's source names.
 *
 *   gen_source_map [--root DIR]
 *
 * The files keep the decompilation's names (plsXX_YY.c, shlXX_YY.c, setXX_YY.c), which say little at a glance, and
 * every one of them opens with a comment that says what it holds. This program collects those comments: the first
 * paragraph of a file's first comment (a block comment, or the leading `;` lines of a .src file) becomes its line in
 * the map. It reads src/, src/dc/, src/test/, include/ and data/ (not src/lib/, the libraries), and writes
 *
 *   docs/source_map/README.md             the name patterns, the shared files, and the list of characters
 *   docs/source_map/characters/XX-NAME.md one page per character: its code, headers and data
 *
 * A character's file is one whose name carries its number in hex in a known place (s_plXX.c, plsXX_YY.c, shlXX_YY.c,
 * plXX_*.h, char_XX.c...). The pages are written whole each run, with LF line ends, in name order, so a run on the
 * same sources writes the same bytes. Without --root, the root is the current directory. */
#include <ctype.h>
#include <dirent.h>
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"

#define MAX_FILES 2048

typedef struct {
    char dir[16];  /* "src", "src/dc", "src/test", "include", "data" */
    char name[64]; /* the file's name */
    char *desc;    /* the opening comment's first paragraph, or NULL */
    int chr;       /* the character's number, or -1 for a shared file */
} SrcFile;

static SrcFile files[MAX_FILES];
static int n_files;
static const char *root = ".";

static int ishex2(const char *s) { return isxdigit((unsigned char)s[0]) && isxdigit((unsigned char)s[1]); }

static int hexval2(const char *s) {
    char b[3] = {s[0], s[1], 0};
    return (int)strtol(b, NULL, 16);
}

/* the character a file belongs to, from its name, or -1 */
static int char_of(const char *dir, const char *name) {
    /* name patterns: the prefix, then two hex digits, then what must follow ("." the extension, "_" a part) */
    static const struct { const char *dir, *prefix, *after; } pats[] = {
        {"src", "s_pl", "."},       {"src", "pls", "_"},        {"src", "shl", "_"},
        {"include", "pl", "_"},     {"include", "shl", "_"},    {"data", "atck", "."},
        {"data", "char_", "."},     {"data", "frame_box", "."}, {"data", "hit_dt", "."},
        {"data", "hit_", "."},      {"data", "taiki", "."},     {"data", "wari", "."},
        {"data", "yok", "."},
    };
    for (size_t i = 0; i < sizeof pats / sizeof pats[0]; i++) {
        size_t n = strlen(pats[i].prefix);
        if (strcmp(dir, pats[i].dir) || strncmp(name, pats[i].prefix, n) || !ishex2(name + n) ||
            name[n + 2] != pats[i].after[0])
            continue;
        int id = hexval2(name + n);
        return id < CONSTANTS_N_CHARACTERS ? id : -1;
    }
    return -1;
}

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        free(b);
        return NULL;
    }
    b[n] = 0;
    fclose(f);
    return b;
}

/* appends the text [s, e) to out, as one line: runs of white space become one space */
static void append_words(char *out, size_t cap, const char *s, const char *e) {
    size_t o = strlen(out);
    if (o && out[o - 1] != ' ' && o + 1 < cap) out[o++] = ' '; /* the line before ends a word */
    for (; s < e && o + 1 < cap; s++) {
        if (isspace((unsigned char)*s)) {
            if (o && out[o - 1] != ' ') out[o++] = ' ';
        } else {
            out[o++] = *s;
        }
    }
    out[o] = 0;
}

/* the first paragraph of the opening comment, or NULL. Blank lines and preprocessor lines before it are skipped, and
   so is the file's own name where the comment starts with it ("strt2: the Dreamcast start-up's second module"). */
static char *opening_comment(const char *text, const char *name) {
    const char *p = text;
    for (;;) { /* skip blank and # lines */
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p != '#') break;
        while (*p && *p != '\n') p++;
    }
    char buf[4096] = "";
    if (p[0] == '/' && p[1] == '*') {
        const char *end = strstr(p + 2, "*/");
        if (!end) return NULL;
        /* the first paragraph: up to a line with only white space (or a leading * of a boxed comment) */
        const char *s = p + 2, *line = s;
        while (line < end) {
            const char *nl = memchr(line, '\n', (size_t)(end - line));
            const char *le = nl ? nl : end;
            const char *t = line;
            while (t < le && (isspace((unsigned char)*t) || *t == '*')) t++;
            if (t == le && line != s) break; /* a blank line ends the paragraph */
            append_words(buf, sizeof buf, t, le);
            if (!nl) break;
            line = nl + 1;
        }
    } else if (*p == ';') {
        while (*p == ';') {
            const char *le = strchr(p, '\n');
            if (!le) le = p + strlen(p);
            const char *t = p + 1;
            while (t < le && isspace((unsigned char)*t)) t++;
            if (t == le) break;
            append_words(buf, sizeof buf, t, le);
            p = *le ? le + 1 : le;
            while (*p == ' ' || *p == '\t') p++;
        }
    } else {
        return NULL;
    }
    size_t stem = strcspn(name, ".");
    if (!_strnicmp(buf, name, stem) && buf[stem] == ':' && buf[stem + 1] == ' ')
        memmove(buf, buf + stem + 2, strlen(buf + stem + 2) + 1);
    size_t n = strlen(buf);
    while (n && buf[n - 1] == ' ') buf[--n] = 0;
    if (!n) return NULL;
    if (islower((unsigned char)buf[0])) buf[0] = (char)toupper((unsigned char)buf[0]);
    return strdup(buf);
}

/* the line of a file that cannot open with a comment */
static const struct { const char *dir, *name, *desc; } notes[] = {
    {"include", "button_timing.h",
     "The largest gap, in frames (0 to 3), between the two presses of a PP dash, a KK super jump or a normal tag, "
     "and the latest frame of a normal a dash cancels (BUTTON_GAP_FRAMES; pl_com.c action_pair_ck, pl_main.c "
     "pl_nml_atck_kara_ok). The move editor's Build > Button Timing... rewrites it and refuses a file with any other "
     "line, so it has no comment."},
};

static int has_ext(const char *name, const char *const *exts) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0;
    for (; *exts; exts++)
        if (!strcmp(dot, *exts)) return 1;
    return 0;
}

static void scan(const char *dir, const char *const *exts) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s", root, dir);
    DIR *d = opendir(path);
    if (!d) {
        fprintf(stderr, "gen_source_map: cannot open %s\n", path);
        exit(1);
    }
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!has_ext(e->d_name, exts) || strlen(e->d_name) >= sizeof files[0].name) continue;
        if (n_files == MAX_FILES) {
            fprintf(stderr, "gen_source_map: more than %d files\n", MAX_FILES);
            exit(1);
        }
        SrcFile *f = &files[n_files++];
        snprintf(f->dir, sizeof f->dir, "%s", dir);
        snprintf(f->name, sizeof f->name, "%s", e->d_name);
        snprintf(path, sizeof path, "%s/%s/%s", root, dir, e->d_name);
        char *text = read_file(path);
        f->desc = text ? opening_comment(text, e->d_name) : NULL;
        free(text);
        for (size_t i = 0; !f->desc && i < sizeof notes / sizeof notes[0]; i++)
            if (!strcmp(dir, notes[i].dir) && !strcmp(e->d_name, notes[i].name)) f->desc = strdup(notes[i].desc);
        f->chr = char_of(dir, e->d_name);
    }
    closedir(d);
}

static int cmp_file(const void *a, const void *b) {
    const SrcFile *x = a, *y = b;
    int c = strcmp(x->dir, y->dir);
    return c ? c : strcmp(x->name, y->name);
}

/* a character's page name: "00-ryu", "39-wolverine-bone", "0c-m-bison" */
static void slug(char *out, size_t cap, const char *name) {
    size_t o = 0;
    for (const char *s = name; *s && o + 1 < cap; s++) {
        if (isalnum((unsigned char)*s)) out[o++] = (char)tolower((unsigned char)*s);
        else if (o && out[o - 1] != '-') out[o++] = '-';
    }
    while (o && out[o - 1] == '-') o--;
    out[o] = 0;
}

/* writes the text for Markdown: * and < would start emphasis or HTML, | nothing here but kept safe */
static void put_md(FILE *f, const char *s) {
    for (; *s; s++) {
        if (*s == '*' || *s == '<' || *s == '|') fputc('\\', f);
        fputc(*s, f);
    }
}

static void put_entry(FILE *f, const SrcFile *x, const char *link_prefix) {
    fprintf(f, "- [`%s`](%s%s/%s): ", x->name, link_prefix, x->dir, x->name);
    if (x->desc) put_md(f, x->desc);
    else fputs("(the file opens with no comment)", f);
    fputc('\n', f);
}

static FILE *open_out(const char *rel) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s", root, rel);
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "gen_source_map: cannot write %s\n", path);
        exit(1);
    }
    return f;
}

static const char *side_dir(int side) { return side == CONST_SIDE_MARVEL ? "marvel" : "capcom"; }

static void write_section(FILE *f, const char *dir, const char *heading, const char *intro) {
    fprintf(f, "\n## %s\n\n%s\n\n", heading, intro);
    for (int i = 0; i < n_files; i++)
        if (files[i].chr < 0 && !strcmp(files[i].dir, dir)) put_entry(f, &files[i], "../../");
}

static void write_readme(void) {
    FILE *f = open_out("docs/source_map/README.md");
    fputs("# Source map\n\n"
          "What each of the game's source files holds, one line per file, taken from the comment the file opens "
          "with. The files keep the decompilation's names (Capcom's own where the ROMs kept them, such as "
          "`flashing.c`); this map says what the numbered ones mean instead of renaming them.\n\n"
          "Generated by `tools/c/build/gen_source_map` (source `tools/c/cmd/gen_source_map.c`) from `src/`, "
          "`src/dc/`, `src/test/`, `include/` and `data/`; `src/lib/` (Sega's and the NAOMI libraries) is left out. "
          "Run it from the repository's root after a file is added, renamed or its opening comment changed; do not "
          "edit these pages by hand. `docs/HOW_THE_GAME_WORKS.md` explains how the parts work together.\n\n"
          "## Name patterns\n\n"
          "`XX` is a number in hex, `YY` a part number.\n\n"
          "| Pattern | What it is |\n"
          "|---|---|\n"
          "| `src/s_plXX.c` | character XX's module: its command checks, normals, specials, hyper combos, throws "
          "and partner moves |\n"
          "| `src/plsXX_YY.c` | character XX's player effect YY: a work that rides on or follows the fighter (copies of "
          "the sprite, marks, helpers, parts of a move) |\n"
          "| `src/shlXX_YY.c` | character XX's shot YY: a fireball, beam or other thrown or summoned attack |\n"
          "| `include/plXX_*.h` | character XX's animation numbers, special moves and constants |\n"
          "| `data/char_XX.c`, `hit_XX.c`, `frame_boxXX.c`, `hit_dtXX.c`, `atckXX.c`, `taikiXX.c`, `wariXX.c`, "
          "`yokXX.c` | character XX's animations, boxes, hit data, attacks and the computer's scripts |\n"
          "| `src/setXX_YY.c` | stage XX's object YY |\n"
          "| `src/dmXX_YY.c` | a damage work (work kind 10): it rides on a fighter while a hit, a hold or a special "
          "state lasts (the colour flashes of an element, keeping him in place); `dm_efN.c` are their sparks |\n"
          "| `src/efXX*.c` | an effect of work kind XX (`ef05` the select scene's, `ef06` the hyper combo's "
          "background, `ef12` the fight's front words) |\n"
          "| `src/atXX_*.c` | the attract demos |\n"
          "| `src/dc/dmXX_*.c` | the home version's screens: `dm0c` the main menu and options, `dm0d` the network "
          "lobby, `dm0f` SECRET FACTOR, the shop and the rankings, `dm10` and `dm11` the memory card |\n"
          "| `*_ef.c`, `*_efN.c` | an effect: a work that draws something for a scene or a fighter |\n",
          f);

    write_section(f, "src", "Shared code (`src/`)", "Everything that is not one character's.");
    write_section(f, "src/dc", "The Dreamcast's code (`src/dc/`)",
                  "Built for the Dreamcast and the PC port in place of their namesakes in `src/`, and the home "
                  "version's own menus.");
    write_section(f, "src/test", "The test program (`src/test/`)", "The arcade board's test mode.");
    write_section(f, "include", "Shared headers (`include/`)", "Every header that is not one character's.");
    write_section(f, "data", "Shared data (`data/`)", "Data that is not one character's.");

    fputs("\n## Characters\n\nEach character's code, headers and data are on a page of its own.\n\n"
          "| No. | Character | Files |\n|---|---|---|\n",
          f);
    for (int c = 0; c < CONSTANTS_N_CHARACTERS; c++) {
        const ConstChar *ch = &constants_characters[c];
        char s[64];
        slug(s, sizeof s, ch->name);
        int n = 0;
        for (int i = 0; i < n_files; i++) n += files[i].chr == ch->id;
        fprintf(f, "| %02x | [%s](characters/%02x-%s.md) | %d |\n", ch->id, ch->name, ch->id, s, n);
    }
    fclose(f);
}

static void write_char_section(FILE *f, int id, const char *dir, const char *heading) {
    int any = 0;
    for (int i = 0; i < n_files; i++) {
        if (files[i].chr != id || strcmp(files[i].dir, dir)) continue;
        if (!any) fprintf(f, "\n## %s\n\n", heading);
        any = 1;
        put_entry(f, &files[i], "../../../");
    }
}

static void write_char(const ConstChar *ch) {
    char s[64], rel[256], bal[512];
    slug(s, sizeof s, ch->name);
    snprintf(rel, sizeof rel, "docs/source_map/characters/%02x-%s.md", ch->id, s);
    FILE *f = open_out(rel);
    fprintf(f, "# %s (character %02x)\n\n", ch->name, ch->id);
    fputs("Generated by `tools/c/build/gen_source_map` from each file's opening comment; see [the source "
          "map](../README.md) for the name patterns.",
          f);
    snprintf(bal, sizeof bal, "%s/docs/balance/%s/%s.md", root, side_dir(ch->side), s);
    FILE *b = fopen(bal, "rb");
    if (b) {
        fclose(b);
        fprintf(f, " The mod's changes to %s are in [the balance docs](../../balance/%s/%s.md).", ch->name,
                side_dir(ch->side), s);
    }
    fputc('\n', f);
    write_char_section(f, ch->id, "src", "Code (`src/`)");
    write_char_section(f, ch->id, "include", "Headers (`include/`)");
    write_char_section(f, ch->id, "data", "Data (`data/`)");
    fclose(f);
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--root") && i + 1 < argc) root = argv[++i];
        else {
            fputs("usage: gen_source_map [--root DIR]\n"
                  "Writes docs/source_map/ (README.md and characters/XX-NAME.md) from the opening comment of each\n"
                  "file in src/, src/dc/, src/test/, include/ and data/. Without --root, the root is the current\n"
                  "directory.\n",
                  stderr);
            return 2;
        }
    }
    static const char *const code_exts[] = {".c", ".h", ".src", NULL};
    static const char *const h_exts[] = {".h", NULL};
    static const char *const c_exts[] = {".c", NULL};
    scan("src", code_exts);
    scan("src/dc", code_exts);
    scan("src/test", code_exts);
    scan("include", h_exts);
    scan("data", c_exts);
    qsort(files, (size_t)n_files, sizeof files[0], cmp_file);

    char path[512];
    snprintf(path, sizeof path, "%s/docs/source_map", root);
    _mkdir(path);
    snprintf(path, sizeof path, "%s/docs/source_map/characters", root);
    _mkdir(path);
    write_readme();
    for (int c = 0; c < CONSTANTS_N_CHARACTERS; c++) write_char(&constants_characters[c]);

    int none = 0;
    for (int i = 0; i < n_files; i++) none += !files[i].desc;
    printf("gen_source_map: %d files, %d characters, %d without an opening comment\n", n_files,
           CONSTANTS_N_CHARACTERS, none);
    return 0;
}
