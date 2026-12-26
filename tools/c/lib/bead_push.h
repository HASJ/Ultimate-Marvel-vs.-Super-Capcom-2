/* bead_push: brings the GitHub issues that mirror the beads up to date, touching only the beads that changed.
 *
 * `bd github sync --push-only` (bd 1.3.4) looks up one cache entry per bead, and on an embedded store every look-up opens
 * the whole Dolt database again: with 1187 beads that is 161 s of processor time and 16.7 GB of reads to push one bead,
 * with the store's only lock taken all along. Here the beads are read in one `bd list`, and what was pushed last is kept
 * in one file beside the store, so the store is free while GitHub answers.
 *
 * An issue gets the title, body, state and labels that bd gives it (internal/github/mapping.go of bd 1.3.4). Windows only. */
#ifndef MVC2TOOLS_BEAD_PUSH_H
#define MVC2TOOLS_BEAD_PUSH_H

#include <stdbool.h>

#include "pyjson.h"
#include "util.h"

typedef struct {
    const char *store;       /* the folder that holds .beads */
    const char *repo;        /* OWNER/NAME */
    const char *former_repo; /* its name before a rename, which older links still carry, or NULL */
    const char *bd, *gh;     /* the programs */
    bool dry_run;            /* says what would be pushed; writes nothing, on GitHub or here */
    bool all;                /* reads every issue from GitHub, not only those that changed there since the last push */
} BeadPushOptions;

/* The issue that a bead (an object of `bd list --json`) asks for: {"title", "body", "state", "labels"}, the labels
 * sorted. The caller frees it. */
PyJson *bead_push_wanted(const PyJson *bead);
/* The same four fields of an issue as GitHub's REST API gives it. */
PyJson *bead_push_have(const PyJson *issue);
/* The number of the issue that a link names when it is one of repo or former_repo (may be NULL), else 0. */
int64_t bead_push_number(const char *link, const char *repo, const char *former_repo);

/* Pushes. The report goes to out, the problems to err. 0, or 1 when something could not be pushed or read. */
int bead_push_run(const BeadPushOptions *o, StrBuf *out, StrBuf *err);

#endif
