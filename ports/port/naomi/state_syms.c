/*
 * state_syms.c  The executable's programs' names (port/tools/state_syms.py), for the state checksum that every host
 * makes the same; only netplay needs them, and a build without it (3DS, PSP) leaves them out for the memory
 */

#include <string.h>

#include "naomi_state.h"
#ifdef _WIN32
#include "patch_dll.h"
#endif

#if defined(MVC2_ARCADE) && defined(MVC2_NETPLAY)
extern const STATE_SYM arc_state_syms[];
extern const unsigned arc_state_nsyms;
#endif
#if defined(MVC2_DC) && defined(MVC2_NETPLAY)
extern const STATE_SYM dc_state_syms[];
extern const unsigned dc_state_nsyms;
#endif

const STATE_SYM* state_syms(const HOST_PROGRAM* p, unsigned* n) {
    (void)p;
#if defined(MVC2_ARCADE) && defined(MVC2_NETPLAY)
    if (p == &arc_program) {
        *n = arc_state_nsyms;
        return arc_state_syms;
    }
#endif
#if defined(MVC2_DC) && defined(MVC2_NETPLAY)
    if (p == &dc_program) {
        *n = dc_state_nsyms;
        return dc_state_syms;
    }
#ifdef _WIN32
    /* the default patch's DLL is linked from the same dc.o as the executable's own program (the patch id is a hash of
       it), so the executable's names fit it; any other patch's DLL has its own, and gets none */
    if (p != NULL && strcmp(patch_dll_active_id(), patch_dll_default_id()) == 0) {
        *n = dc_state_nsyms;
        return dc_state_syms;
    }
#endif
#endif
    *n = 0;
    return NULL;
}
