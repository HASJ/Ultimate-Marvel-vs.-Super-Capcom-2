/* The two input_log calls that lib/util.c makes, empty, for the host generators (gen_unifont, gen_patch_api).
   Neither generator writes a stamp or a log, and the real lib/input_log.c needs sha256.c and a hash library that
   gen_unifont would otherwise gain. input_log.h is included so that the compiler checks both signatures; a third
   input_log_* call added to util.c is a link error here. */
#include "input_log.h"

void input_log_note_read(const char *path)
{
    (void)path;
}

void input_log_note_dir(const char *dir, const char *pattern, const StrList *names)
{
    (void)dir;
    (void)pattern;
    (void)names;
}
