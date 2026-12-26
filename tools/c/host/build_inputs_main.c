/* gen_build_inputs: lists what the programs of a finished Ninja build were made from (lib/build_inputs.h).
 *
 *   gen_build_inputs --root REPO --build DIR --out FILE [--patch-id FILE] PROGRAM...   one list for all the programs
 *   gen_build_inputs --root REPO --build DIR --each DIR [--sure FILE] PROGRAM...       DIR/<program>.txt for each
 *
 * The port's build runs it on itself as its last step (the target mvc2_build_inputs), and so does the build of tools/c
 * (tools_c_build_inputs). A list is written only when it changes. When one cannot be made, the old one is deleted, so
 * that none stands for another build, and the exit code is 1; 2 is a usage error.
 *
 * --sure FILE is for a build that runs this only after a program was linked again: FILE is written when every list was
 * made and is sure of every file, and deleted otherwise, so that ninja, which has FILE as an output, runs this again. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <shellapi.h>

#include "build_inputs.h"
#include "util.h"

static wchar_t *wide(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = util_xmalloc((size_t)(n > 0 ? n : 1) * sizeof *w);
    w[0] = 0;
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

/* The command line in UTF-8: main's own arguments are in the ANSI code page. */
static char **utf8_args(int *argc)
{
    wchar_t **w = CommandLineToArgvW(GetCommandLineW(), argc);
    char **v;
    if (!w) util_die("the command line cannot be read");
    v = util_xcalloc((size_t)*argc + 1, sizeof *v);
    for (int i = 0; i < *argc; i++) {
        int n = WideCharToMultiByte(CP_UTF8, 0, w[i], -1, NULL, 0, NULL, NULL);
        v[i] = util_xcalloc((size_t)(n > 0 ? n : 1), 1);
        if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w[i], -1, v[i], n, NULL, NULL);
    }
    LocalFree(w);
    return v;
}

static void delete_file(const char *path)
{
    wchar_t *w = wide(path);
    DeleteFileW(w);
    free(w);
}

static int usage(const char *problem)
{
    fprintf(stderr,
            "gen_build_inputs: %s\nusage: gen_build_inputs --root REPO --build DIR (--out FILE [--patch-id FILE] | --each DIR [--sure FILE]) "
            "PROGRAM...\n",
            problem);
    return 2;
}

static bool read_patch_id(const char *path, char out[64])
{
    wchar_t *w = wide(path);
    FILE *f = _wfopen(w, L"rb");
    char line[256] = "";
    free(w);
    if (!f) return false;
    if (!fgets(line, sizeof line, f)) line[0] = '\0';
    fclose(f);
    line[strcspn(line, "\r\n")] = '\0';
    if (!line[0] || strlen(line) >= 64 || strpbrk(line, "\t ")) return false;
    strcpy(out, line);
    return true;
}

/* Writes one list and names the files it is not sure of; *sure becomes false when there are any. */
static bool make_list(BuildGraph *g, const char *const *programs, size_t n, const char *patch_id, const char *path, bool *sure)
{
    BuildInputs in;
    char *err = NULL;
    bool ok = build_graph_collect(g, programs, n, &in, &err);
    size_t unsure = 0;
    if (!ok) {
        fprintf(stderr, "gen_build_inputs: %s: %s\n", programs[0], err);
        free(err);
        return false;
    }
    strcpy(in.patch_id, patch_id);
    ok = build_inputs_write(path, &in);
    if (!ok) fprintf(stderr, "gen_build_inputs: %s cannot be written\n", path);
    for (size_t i = 0; i < in.n; i++) {
        if (!in.v[i].unsure) continue;
        *sure = false;
        if (unsure++ == 0) printf("%s: changed after the build read it, so this build proves nothing about it:\n", programs[0]);
        if (unsure <= 10) printf("  %s\n", in.v[i].path);
    }
    if (unsure > 10) printf("  and %u more\n", (unsigned)(unsure - 10));
    if (unsure) printf("  build again; a file that is still named then must be saved once more before a build\n");
    build_inputs_free(&in);
    return ok;
}

int main(void)
{
    const char *root = NULL, *build = NULL, *out = NULL, *patch = NULL, *each = NULL, *mark = NULL;
    char patch_id[64] = "", *err = NULL;
    int argc = 0, first;
    char **argv = utf8_args(&argc);
    BuildGraph *g;
    size_t n;
    bool ok = true, failed = false, sure = true;
    for (first = 1; first + 1 < argc && strncmp(argv[first], "--", 2) == 0; first += 2) {
        const char *name = argv[first], *value = argv[first + 1];
        if (strcmp(name, "--root") == 0) root = value;
        else if (strcmp(name, "--build") == 0) build = value;
        else if (strcmp(name, "--out") == 0) out = value;
        else if (strcmp(name, "--patch-id") == 0) patch = value;
        else if (strcmp(name, "--each") == 0) each = value;
        else if (strcmp(name, "--sure") == 0) mark = value;
        else return usage("an unknown option");
    }
    if (!root || !build || !out == !each || (patch && !out) || (mark && !each))
        return usage("--root, --build and one of --out and --each");
    if (first >= argc) return usage("no program");
    n = (size_t)(argc - first);

    g = build_graph_open(root, build, &err);
    if (g && patch && !read_patch_id(patch, patch_id)) {
        err = util_xstrdup("the patch id cannot be read");
        ok = false;
    }
    if (err) fprintf(stderr, "gen_build_inputs: %s\n", err);
    ok = ok && g;
    if (each) {
        wchar_t *w = wide(each);
        CreateDirectoryW(w, NULL);
        free(w);
    }
    for (size_t i = 0; i < (each ? n : 1); i++) {
        const char *const *programs = (const char *const *)argv + first + i;
        StrBuf path;
        sb_init(&path);
        if (each) {
            size_t stem = strlen(programs[0]);
            if (util_endswith(programs[0], ".exe")) stem -= 4;
            sb_printf(&path, "%s/%.*s.txt", each, (int)stem, programs[0]);
        } else {
            sb_puts(&path, out);
        }
        if (!g || !ok || !make_list(g, programs, each ? 1 : n, patch_id, path.s, &sure)) {
            delete_file(path.s);
            failed = true;
        }
        sb_free(&path);
    }
    if (!failed && !build_graph_save(g))
        fprintf(stderr, "gen_build_inputs: what this build read cannot be kept in %s\n", build); /* the lists are right */
    build_graph_close(g);
    if (mark && (failed || !sure || !util_write_bytes(mark, "", 0))) delete_file(mark);
    free(err);
    for (int i = 0; i < argc; i++) free(argv[i]);
    free(argv);
    return failed ? 1 : 0;
}
