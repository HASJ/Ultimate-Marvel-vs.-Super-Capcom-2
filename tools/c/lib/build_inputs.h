/* build_inputs: what a program was made from. It walks a finished Ninja build back from the program and lists every file
 * of the repository that the build read, each with its content hash (code_hash.h), the compiler and its options as one
 * hash, and the finished programs themselves.
 *
 * The rule is "unknown means rerun": what the walk does not understand (docs/lib/build_inputs.md lists it) is an error,
 * and a file that may have changed after the build read it is marked unsure. No input is left out in silence.
 *
 * The file, build_inputs.txt, is UTF-8 with LF line ends and one tab between the fields:
 *   MVC2BUILDINPUTS 1
 *   O <hash>            the compiler and the options
 *   P <patch id>        the port only
 *   X <hash> <name>     one line per finished program, sorted by name
 *   I <hash> <path>     one line per file, sorted by path; U instead of I for an unsure one, whose hash is 64 zeros
 *                       when the file could not be read
 *   E <count>           how many I and U lines there are
 *
 * It is also compiled into the host tools of the port build (host/CMakeLists.txt). Windows only. */
#ifndef MVC2TOOLS_BUILD_INPUTS_H
#define MVC2TOOLS_BUILD_INPUTS_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char *path; /* relative to the repository, with '/'; for a program its file name */
    char hex[65];
    bool unsure; /* it may have changed after the build read it */
} BuildInput;

typedef struct {
    BuildInput *v;
    size_t n;
    BuildInput *programs;
    size_t nprograms;
    char options[65];
    char patch_id[64]; /* "" when there is none; build_graph_collect leaves it so and the caller fills it in */
} BuildInputs;

/* A build folder read once, to collect for several programs. Paths are UTF-8; the folder lies inside root. A call that
 * fails sets *err to a malloc'ed message. */
typedef struct BuildGraph BuildGraph;
BuildGraph *build_graph_open(const char *root, const char *build_dir, char **err);
/* outputs are file names as the build knows them (relative to the build folder, or absolute). */
bool build_graph_collect(BuildGraph *g, const char *const *outputs, size_t noutputs, BuildInputs *out, char **err);
void build_graph_close(BuildGraph *g);

/* The three calls above for one program. */
bool build_inputs_collect(const char *root, const char *build_dir, const char *output, BuildInputs *out, char **err);
/* Writes the file, through a temporary one, only when its text changes. */
bool build_inputs_write(const char *path, const BuildInputs *in);
/* False, with *err set, for a file that is missing, cut off or not exactly of the form above. */
bool build_inputs_read(const char *path, BuildInputs *out, char **err);
void build_inputs_free(BuildInputs *in);

#endif
