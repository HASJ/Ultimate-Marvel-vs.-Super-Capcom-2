/*
 * training_measure_io.c  The job file and the results file
 *
 * tm_parse_jobs reads a job file (training_measure_fmt.h: TM_MAGIC_JOB, a CHAR line then JOB lines) and checks every setup
 * (training_measure_setup_check); tm_write_result writes one RES row (TM_RES_ROW_FORMAT). Split out of training_measure.c.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "naomi_host.h"
#include "training_measure_fmt.h"
#include "training_measure_int.h"

/* The job file's lines are tab-separated. A field that does not fit its buffer (the move id TM_ID_FIELD, the input and the setup
   TM_FIELD) or a line longer than TM_LINE is never cut: the job is kept with its `err` set, training_measure_run_cli prints
   "JOBERR <id> field too long" (or "line too long") for it in the results file and does not run it. A cut field used to run
   as if it were the whole one (round 2's 16 presses that stopped after 7). A job whose input or setup has a malformed token
   (tm_input_check, tm_f5_check) is refused the same way, with the reason as `err`; one whose setup has a token the harness does not
   read (training_measure_setup_check) has `bad` set and its row is BAD_SETUP. */
int tm_parse_jobs(const char* path, TM_JOB** out_jobs, int* out_n) {
    FILE* f = fopen(path, "rb");
    char line[TM_LINE];
    TM_JOB* jobs = NULL;
    int n = 0, cap = 0, cur = -1, first = 1, lineno = 0;

    if (f == NULL) {
        return 0;
    }
    while (fgets(line, sizeof line, f) != NULL) {
        char* fld[8];
        int nf = 0, too_long = 0;
        char* p = line;
        size_t len = strlen(line);
        char what[48];
        lineno++;
        snprintf(what, sizeof what, "line %d", lineno);
        if (len + 1 == sizeof line && line[len - 1] != '\n') {
            /* the line fills the buffer and goes on: drop the rest of it (up to its newline), the job it belongs to is refused */
            int c;
            too_long = 1;
            while ((c = fgetc(f)) != EOF && c != '\n') {
            }
        }
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = 0;
        }
        if (first) {
            first = 0;
            if (strcmp(line, TM_MAGIC_JOB) != 0) {
                fclose(f);
                return 0;
            }
            continue;
        }
        fld[nf++] = p;
        while (nf < 8 && (p = strchr(p, '\t')) != NULL) {
            *p++ = 0;
            fld[nf++] = p;
        }
        if (strcmp(fld[0], "CHAR") == 0 && nf >= 2) {
            cur = (int)strtol(fld[1], NULL, 16);
            if (too_long) {
                tm_log_fail(what, "the line is longer than the job file's limit and is cut");
            }
        } else if (strcmp(fld[0], "JOB") == 0 && (nf >= 6 || (too_long && nf >= 2)) && cur >= 0) {
            TM_JOB* j;
            if (n == cap) {
                cap = cap ? cap * 2 : 256;
                jobs = (TM_JOB*)realloc(jobs, (size_t)cap * sizeof *jobs);
                if (jobs == NULL) {
                    fclose(f);
                    return 0;
                }
            }
            j = &jobs[n++];
            memset(j, 0, sizeof *j);
            j->char_id = cur;
            snprintf(j->move_id, sizeof j->move_id, "%s", fld[1]);
            if (nf >= 6) { /* a line cut by the buffer may end before its sixth field */
                snprintf(j->sec, sizeof j->sec, "%s", fld[2]);
                snprintf(j->input, sizeof j->input, "%s", fld[3]);
                snprintf(j->guard, sizeof j->guard, "%s", fld[4]);
                snprintf(j->setup, sizeof j->setup, "%s", fld[5]);
            }
            if (too_long) {
                j->err = "line too long";
            } else if (strlen(fld[1]) >= sizeof j->move_id || (nf >= 6 && (strlen(fld[3]) >= sizeof j->input || strlen(fld[5]) >= TM_FIELD))) {
                /* the setup has TM_SETUP_EXTRA more room for the tokens the harness adds to it, but the file's own does not use it */
                j->err = "field too long";
            }
            /* a setup with a token the harness does not read: the field was not cut, so the check reads the whole of it */
            if (j->err == NULL && !training_measure_setup_check(j->setup, j->bad, sizeof j->bad)) {
                tm_log_fail(what, j->bad);
            } else {
                j->bad[0] = 0;
            }
        } else if (strcmp(fld[0], "JOB") == 0) {
            /* the job has no row in the results: a reader matches the rows to its own jobs */
            tm_log_fail(what, cur < 0 ? "a JOB line before any CHAR line is dropped" : "a JOB line with fewer than six fields is dropped");
        }
    }
    fclose(f);
    {
        int ji;
        for (ji = 0; ji < n; ji++) {
            /* set here, not while reading: the array moves when it grows, and err points into the job's own errmsg */
            if (jobs[ji].err != NULL) {
                continue;
            }
            if (tm_job_is_sweep(&jobs[ji])) {
                /* each pass is checked as the job it will be (tm_sweep_validate) */
                if (!tm_sweep_validate(&jobs[ji])) {
                    jobs[ji].err = jobs[ji].errmsg;
                }
                continue;
            }
            if (strchr(jobs[ji].input, '{') != NULL || strchr(jobs[ji].setup, '{') != NULL) {
                snprintf(jobs[ji].errmsg, sizeof jobs[ji].errmsg, "a '{' in the input or the setup of a job with no sweep: token ({<name>} is a sweep's value)");
                jobs[ji].err = jobs[ji].errmsg;
                continue;
            }
            if (!tm_f5_check(jobs[ji].setup, jobs[ji].errmsg, sizeof jobs[ji].errmsg)) {
                jobs[ji].err = jobs[ji].errmsg;
            } else if (!tm_input_check(jobs[ji].input, jobs[ji].errmsg, sizeof jobs[ji].errmsg)) {
                jobs[ji].err = jobs[ji].errmsg;
            }
        }
    }
    *out_jobs = jobs;
    *out_n = n;
    return 1;
}

void tm_write_result(FILE* out, const TM_JOB* job, const TM_RESULT* r) {
    char st[12] = "-", act[12] = "-", hits[12] = "-", rec[12] = "-";
    if (strcmp(r->status, "OK") == 0) {
        if (r->st >= 0) {
            snprintf(st, sizeof st, "%d", r->st);
            snprintf(act, sizeof act, "%d", r->act);
            snprintf(hits, sizeof hits, "%d", r->hits);
        }
        snprintf(rec, sizeof rec, "%d", r->rec);
    }
    /* the twelfth and thirteenth fields, the outcomes against an airborne P2 and a P2 lying down, are empty where they were not
       tried: a reader of the first eleven is not disturbed, and a file written before they existed reads as "not tried" */
    fprintf(out, TM_RES_ROW_FORMAT, job->char_id, job->move_id, r->status, st, act,
            hits, rec, r->hit, r->blk, r->note, r->air, r->down);

    fflush(out);
}
