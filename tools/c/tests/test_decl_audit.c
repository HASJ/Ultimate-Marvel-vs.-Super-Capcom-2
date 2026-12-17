/* decl_audit (lib/decl_audit.h): the reader on small trees written for each rule (types compared as the build sees them, statics
 * local to their file, the preprocessor's inactive arms, the tsv edits, void returns), a mismatch seeded into a tree, and the
 * game's own tree, which must have no item outside the allow-list and no allow-list row that matches nothing. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "decl_audit.h"
#include "test.h"
#include "util.h"

void suite_decl_audit(void);

static int tree_count = 0;

/* A new scratch root under test_tmp(). */
static char *new_root(void)
{
    char name[40];
    snprintf(name, sizeof name, "decl_audit_%d", tree_count++);
    char *root = util_path_join(test_tmp(), name);
    util_mkdirs(root);
    return root;
}

static void put(const char *root, const char *rel, const char *text)
{
    char *path = util_path_join(root, rel);
    char *dir = util_xstrdup(path);
    char *slash = strrchr(dir, '/');
    char *bslash = strrchr(dir, '\\');
    if (bslash && (!slash || bslash > slash)) slash = bslash;
    if (slash) {
        *slash = '\0';
        util_mkdirs(dir);
    }
    CHECK(util_write_text(path, text));
    free(dir);
    free(path);
}

static const char *const TYPES =
    "typedef signed char Sint8;\ntypedef unsigned char Uint8;\ntypedef signed long Sint32;\ntypedef unsigned long Uint32;\n"
    "typedef float Float;\ntypedef struct PLAYER_WORK PLAYER_WORK;\n";

/* The items of the tree that no allow-list row covers, and the first of them (or NULL). */
static size_t unallowed(const DeclAudit *a, const DaItem **first)
{
    size_t n = 0;
    if (first) *first = NULL;
    for (size_t i = 0; i < decl_audit_count(a); i++) {
        const DaItem *it = decl_audit_item(a, i);
        if (it->allowed) continue;
        if (!n && first) *first = it;
        n++;
    }
    return n;
}

static size_t seeded(const char *def, const char *decl, const DaItem **first_out, DeclAudit **keep)
{
    char *root = new_root();
    put(root, "include/types.h", TYPES);
    put(root, "src/x.c", def);
    put(root, "src/y.c", decl);
    DeclAudit *a = decl_audit_run(root);
    size_t n = unallowed(a, first_out);
    if (keep) *keep = a;
    else decl_audit_free(a);
    free(root);
    return n;
}

void suite_decl_audit(void)
{
    const DaItem *it;
    DeclAudit *a;

    /* the same function, written differently: names dropped, Sint32 is int, const is ignored, a pointer is a pointer */
    CHECK_INT_EQ(seeded("void set_it( PLAYER_WORK *pl_w, Sint32 no )\n{\n}\n",
                        "extern void set_it( struct PLAYER_WORK *p, const int n ) ;\n", NULL, NULL),
                 0);
    CHECK_INT_EQ(seeded("void set_it( PLAYER_WORK *pl_w, void *p )\n{\n}\n", "extern void set_it( Float *a, Uint8 *b );\n", NULL, NULL),
                 0);
    /* a seeded mismatch: an argument of another width is one item, naming the declaration that differs */
    CHECK_INT_EQ(seeded("void set_it( PLAYER_WORK *pl_w, int no )\n{\n}\n", "extern void set_it( PLAYER_WORK *pl_w, Uint8 no );\n", &it, &a), 1);
    if (it) {
        CHECK_STR_EQ(it->name, "set_it");
        CHECK_STR_EQ(it->file_a, "src/x.c");
        CHECK_STR_EQ(it->file_b, "src/y.c");
        CHECK_INT_EQ(it->line_b, 1);
        CHECK(it->allowed == NULL);
    }
    CHECK_INT_EQ(decl_audit_failures(a), decl_audit_count(a) + decl_audit_stale(a));
    decl_audit_free(a);
    /* a different count of arguments, a different return type, a float where an int is */
    CHECK_INT_EQ(seeded("void f1( int a, int b )\n{\n}\n", "extern void f1( int a );\n", NULL, NULL), 1);
    CHECK_INT_EQ(seeded("Uint8 f2( int a )\n{\n return 0 ;\n}\n", "extern int f2( int a );\n", NULL, NULL), 1);
    CHECK_INT_EQ(seeded("void f3( Float a )\n{\n}\n", "extern void f3( int a );\n", NULL, NULL), 1);
    /* `()` says nothing about the arguments; a declaration of `void` return says nothing about what is returned; a definition
     * that returns nothing against a declaration that promises a value is wrong */
    CHECK_INT_EQ(seeded("void f4( int a )\n{\n}\n", "extern void f4() ;\n", NULL, NULL), 0);
    CHECK_INT_EQ(seeded("int f5( int a )\n{\n return a ;\n}\n", "extern void f5( int a );\n", NULL, NULL), 0);
    CHECK_INT_EQ(seeded("void f6( int a )\n{\n}\n", "extern int f6( int a );\n", NULL, NULL), 1);
    /* a static function is compared only inside its file: the same static name in two files may differ */
    CHECK_INT_EQ(seeded("static void h( int a )\n{\n}\n", "static void h( Uint8 a )\n{\n}\n", NULL, NULL), 0);
    CHECK_INT_EQ(seeded("static void h( int a );\nstatic void h( int a )\n{\n}\n", "static void h( Uint8 a );\n", NULL, NULL), 0);
    /* the prototype and the definition of a static in one file are compared */
    CHECK_INT_EQ(seeded("static void h( int a );\nstatic void h( Uint8 a )\n{\n}\n", "", NULL, NULL), 1);
    /* the arm of the preprocessor the build does not take is not read; the one it takes is */
    CHECK_INT_EQ(seeded("void g( int a )\n{\n}\n", "#ifndef TARGET_DC\nextern void g( Uint8 a );\n#endif\n", NULL, NULL), 0);
    CHECK_INT_EQ(seeded("void g( int a )\n{\n}\n", "#ifdef HOST_PORT\nextern void g( Uint8 a );\n#endif\n", NULL, NULL), 1);
    CHECK_INT_EQ(seeded("void g( int a )\n{\n}\n", "#if BUILD_DATE >= 20000529 && !defined( NOPE )\nextern void g( Uint8 a );\n#else\n#endif\n", NULL, NULL), 1);
    CHECK_INT_EQ(seeded("void g( int a )\n{\n}\n", "/* extern void g( Uint8 a ); */\n// extern void g( Uint8 a );\n", NULL, NULL), 0);
    /* an initialised variable, a function pointer and a table are not functions */
    CHECK_INT_EQ(seeded("void g( int a )\n{\n}\n", "static int v = g( 1 );\nvoid ( *tbl[] )( Uint8 a ) = { 0 };\nstatic Uint8 g_tbl[3] = { 1, 2, 3 };\n", NULL, NULL), 0);
    /* a header's prototype and a module's hand extern are compared too, and a definition in two modules */
    {
        char *root = new_root();
        put(root, "include/types.h", TYPES);
        put(root, "include/p.h", "extern void k( Uint8 a );\n");
        put(root, "src/x.c", "void k( int a )\n{\n}\n");
        a = decl_audit_run(root);
        CHECK_INT_EQ(unallowed(a, &it), 1);
        if (it) {
            CHECK_STR_EQ(it->file_b, "include/p.h");
            CHECK_STR_EQ(it->file_a, "src/x.c");
        }
        decl_audit_free(a);
        free(root);
    }
    /* a file that src/dc replaces is not read; src/dc's own, but strt2.c, are */
    {
        char *root = new_root();
        put(root, "include/types.h", TYPES);
        put(root, "src/x.c", "void m( Uint8 a )\n{\n}\n");
        put(root, "src/dc/x.c", "void m( int a )\n{\n}\n");
        put(root, "src/dc/strt2.c", "void m( Float a )\n{\n}\n");
        put(root, "src/y.c", "extern void m( int a );\n");
        a = decl_audit_run(root);
        CHECK_INT_EQ(unallowed(a, NULL), 0);
        CHECK_INT_EQ(decl_audit_modules(a), 2);
        decl_audit_free(a);
        free(root);
    }
    /* the edit rows the build applies to a declaration (routine `-`): one that makes the hand extern agree, and a row that
     * does not find its text the number of times it says */
    {
        char *root = new_root();
        put(root, "include/types.h", TYPES);
        put(root, "src/x.c", "void n( int a )\n{\n}\n");
        put(root, "src/y.c", "extern void n( Uint8 a ) ;\n");
        put(root, "ports/port/data/board_reads.tsv", "y\t-\textern void n( Uint8 a ) ;\textern void n( int a ) ;\t1\n");
        a = decl_audit_run(root);
        CHECK_INT_EQ(unallowed(a, NULL), 0);
        CHECK_INT_EQ(decl_audit_edit_misses(a), 0);
        decl_audit_free(a);
        put(root, "ports/port/data/board_reads.tsv", "y\t-\textern void n( Uint8 a ) ;\textern void n( int a ) ;\t2\n");
        a = decl_audit_run(root);
        CHECK_INT_EQ(decl_audit_edit_misses(a), 1);
        CHECK(decl_audit_edit_miss(a, 0) != NULL && strstr(decl_audit_edit_miss(a, 0), "board_reads.tsv line 1") != NULL);
        decl_audit_free(a);
        free(root);
    }

    /* the game's own tree: nothing outside the allow-list, and no row of it left over */
    a = decl_audit_run(test_root());
    CHECK(decl_audit_modules(a) > 700);
    CHECK(decl_audit_decls(a) > 20000);
    size_t bad = unallowed(a, &it);
    CHECK_INT_EQ(bad, 0);
    if (bad) {
        for (size_t i = 0; i < decl_audit_count(a); i++) {
            const DaItem *x = decl_audit_item(a, i);
            if (!x->allowed)
                fprintf(stderr, "decl_audit: %s\n    %s:%d  %s\n    %s:%d  %s\n", x->name, x->file_a, x->line_a, x->text_a, x->file_b,
                        x->line_b, x->text_b);
        }
    }
    CHECK_INT_EQ(decl_audit_edit_misses(a), 0);
    CHECK_INT_EQ(decl_audit_stale(a), 0);
    for (size_t i = 0;; i++) {
        const char *file, *reason;
        const char *name = decl_audit_allow_name(i, &file, &reason);
        if (!name) break;
        if (decl_audit_allow_stale(a, i)) fprintf(stderr, "decl_audit: the allow-list row %s (%s) matches nothing\n", name, file);
        CHECK(reason != NULL && *reason);
    }
    decl_audit_free(a);
}
