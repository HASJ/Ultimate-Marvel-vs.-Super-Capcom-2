/* src_pin: see src_pin.h. */
#include "src_pin.h"

#include <stdlib.h>
#include <string.h>

#include "csrc.h"
#include "move_catalog_src.h"
#include "util.h"

int64_t src_pin_line(const char *root, const char *file, const char *func, const char *fragment)
{
    char *rel = util_path_join("src", file), *path = util_path_join(root, rel);
    McSrc *src = move_catalog_src_load(path);
    const CFunc *fn;
    int64_t line = 0;
    if (!src) util_die("src_pin: cannot read %s (function %s, fragment \"%s\")", path, func, fragment);
    fn = csrc_func_get(&src->funcs, func);
    if (!fn) util_die("src_pin: %s has no function %s (fragment \"%s\")", file, func, fragment);
    for (size_t i = 0; i < fn->lines.n && !line; i++)
        if (strstr(fn->lines.v[i].text, fragment)) line = fn->lines.v[i].line;
    if (!line) util_die("src_pin: %s: function %s has no line with \"%s\"", file, func, fragment);
    move_catalog_src_free(src);
    free(rel);
    free(path);
    return line;
}
