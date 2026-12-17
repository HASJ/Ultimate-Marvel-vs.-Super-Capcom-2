/* decl_audit: finds two different declarations of one function in the game's source.
 *
 * The game is compiled with `-std=gnu89 -w`, so a missing prototype or a prototype that disagrees with the definition is
 * never reported: the call is compiled with the arguments the wrong declaration promises (a `Uint8` read as an `int`).
 * decl_audit reads every module as the DC program is built (the `.c` files of `src` without the ones `src/dc` replaces, and those of `src/dc`
 * without `strt2.c`; ports/CMakeLists.txt), with the edits of ports/port/data/{board_reads,arg_order,unset_locals}.tsv
 * whose routine is `-` applied (the declarations the build corrects), and the headers of `include` and `src` and
 * the port's `port_prefix.h` and `naomi_host.h` (the host's hooks).
 *
 * From each file (comments and the preprocessor's inactive arms taken out, with TARGET_DC, HOST_PORT and
 * BUILD_DATE=20000529 defined) it takes the function prototypes, `extern` declarations and definitions at file scope.
 * It drops the parameter names and compares the types as the build sees them: Sint8, Uint8, ... and `signed char` are one
 * type, `int`, `long` and Sint32 are one (32 bits), `const` is ignored, all pointers are one type, an empty parameter list
 * `()` matches any list, and a declaration that returns `void` agrees with any return.
 * A non-static function is compared across every file, with its definition when it has one; a static one only inside its
 * own file (845 static names repeat). Every declaration that differs from the reference one is an item.
 *
 * It is a reader of this source's style and not a C parser: a declaration it cannot read (a function pointer, a macro
 * that makes a function) is left out, never reported. Items on names in the allow-list (lib/decl_audit.c) carry the reason
 * and do not count as failures. */
#ifndef MVC2TOOLS_DECL_AUDIT_H
#define MVC2TOOLS_DECL_AUDIT_H

#include <stdbool.h>
#include <stddef.h>

typedef struct DeclAudit DeclAudit;

typedef struct {
    const char *name;
    const char *file_a; /* the reference: the definition, or the first declaration (by file name) */
    int line_a;
    const char *text_a; /* the declaration as written, tokens joined by a space */
    const char *file_b; /* the one that differs from it */
    int line_b;
    const char *text_b;
    const char *allowed; /* the allow-list's reason, or NULL when the item is a failure */
} DaItem;

/* Reads the tree under root (the repository root, or a folder with the same `src` and `include`). Free with decl_audit_free. */
DeclAudit *decl_audit_run(const char *root);
void decl_audit_free(DeclAudit *a);

size_t decl_audit_count(const DeclAudit *a);          /* the items, sorted by function name, then file and line */
const DaItem *decl_audit_item(const DeclAudit *a, size_t i);
size_t decl_audit_failures(const DeclAudit *a);       /* the items without an allow-list reason, the edit misses and the stale rows */
size_t decl_audit_files(const DeclAudit *a);          /* files read: modules and headers */
size_t decl_audit_modules(const DeclAudit *a);        /* of them, the modules the DC program builds */
size_t decl_audit_decls(const DeclAudit *a);          /* declarations and definitions read */
/* Edit rows of the tsv files that did not find their text as many times as they say: each is a failure (the build stops on it). */
size_t decl_audit_edit_misses(const DeclAudit *a);
const char *decl_audit_edit_miss(const DeclAudit *a, size_t i);

/* The allow-list: the n-th row's function name, the file of the declaration that differs and the reason; NULL past the
 * last. A row that no item matched is stale (the declaration was corrected, or the row never matched): it is a failure too,
 * so that the list shrinks with the code. */
const char *decl_audit_allow_name(size_t i, const char **file, const char **reason);
bool decl_audit_allow_stale(const DeclAudit *a, size_t i);
size_t decl_audit_stale(const DeclAudit *a);

#endif
