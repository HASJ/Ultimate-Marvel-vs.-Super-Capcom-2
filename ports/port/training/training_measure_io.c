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

int tm_parse_jobs(const char* path, TM_JOB** out_jobs, int* out_n) {
    FILE* f = fopen(path, "rb");
    char line[512];
    TM_JOB* jobs = NULL;
    int n = 0, cap = 0, cur = -1, first = 1, lineno = 0;

    if (f == NULL) {
        return 0;
    }
    while (fgets(line, sizeof line, f) != NULL) {
        char* fld[8];
        int nf = 0;
        char* p = line;
        size_t len = strlen(line);
        char what[48];
        lineno++;
        snprintf(what, sizeof what, "line %d", lineno);
        if (len == sizeof line - 1 && line[len - 1] != '\n') {
            int c;
            /* a line this long is cut here: the rest of it is not a line of its own */
            while ((c = fgetc(f)) != EOF && c != '\n') {
            }
            tm_log_fail(what, "the line is longer than 510 bytes and is dropped");
            continue;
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
        } else if (strcmp(fld[0], "JOB") == 0 && nf >= 6 && cur >= 0) {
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
            snprintf(j->sec, sizeof j->sec, "%s", fld[2]);
            snprintf(j->input, sizeof j->input, "%s", fld[3]);
            snprintf(j->guard, sizeof j->guard, "%s", fld[4]);
            snprintf(j->setup, sizeof j->setup, "%s", fld[5]);
            /* the check reads the field whole, not the copy cut to the setup field */
            if (!training_measure_setup_check(fld[5], j->bad, sizeof j->bad)) {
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
