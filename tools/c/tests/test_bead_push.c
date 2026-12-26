/* Tests of bead_push.c: whole pushes against a bd and a gh that are batch files of this test. They note how they were
 * called and answer from files, so nothing reaches GitHub or a real store. */
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "bead_push.h"
#include "test.h"

static char dir[600]; /* the store's folder; the fakes and their files are in it too */

static char *at(const char *name)
{
    static char path[4][700];
    static int k;
    k = (k + 1) % 4;
    snprintf(path[k], sizeof path[k], "%s\\%s", dir, name);
    return path[k];
}

static void put(const char *name, const char *text) { CHECK(util_write_bytes(at(name), text, strlen(text))); }

/* The file's text without line ends turned into "|"; "" when it is not there. The file goes. */
static char *take(const char *name)
{
    static char *kept;
    char *text = util_read_text(at(name));
    free(kept);
    kept = util_replace(text ? text : "", "\n", "|");
    free(text);
    DeleteFileA(at(name));
    return kept;
}

/* bd's answer, GitHub's changed issues, and what the run printed last. */
static int push(const char *beads, const char *there, bool dry, char *last, size_t last_len)
{
    BeadPushOptions o = {0};
    char bd[700], gh[700];
    StrBuf out, err;
    StrList lines;
    int rc;
    put("beads.json", beads);
    put("there.json", there);
    snprintf(bd, sizeof bd, "%s", at("bd.bat"));
    snprintf(gh, sizeof gh, "%s", at("gh.bat"));
    o.store = dir;
    o.repo = "me/new";
    o.former_repo = "me/old";
    o.bd = bd;
    o.gh = gh;
    o.dry_run = dry;
    sb_init(&out);
    sb_init(&err);
    rc = bead_push_run(&o, &out, &err);
    lines = util_py_splitlines(out.s, false);
    snprintf(last, last_len, "%s", lines.n ? lines.v[lines.n - 1] : "");
    strlist_free(&lines);
    sb_free(&out);
    sb_free(&err);
    return rc;
}

#define BEAD(id, title, status, link) \
    "{\"id\":\"" id "\",\"title\":\"" title "\",\"description\":\"d\",\"status\":\"" status "\",\"issue_type\":\"bug\"," \
    "\"priority\":2,\"labels\":[\"z\",\"category::docs\"]" link "}"
#define LINK(repo, n) ",\"external_ref\":\"https://github.com/" repo "/issues/" n "\""
#define ISSUE(n, title, state) \
    "{\"number\":" n ",\"title\":\"" title "\",\"body\":\"d\",\"state\":\"" state "\",\"labels\":[{\"name\":\"z\"}," \
    "{\"name\":\"type::bug\"},{\"name\":\"priority::medium\"},{\"name\":\"category::docs\"}]}"

void suite_bead_push(void)
{
    static const char A[] = BEAD("a", "same", "open", LINK("me/old", "1"));
    char bat[2000], beads[4000], last[200];
    snprintf(dir, sizeof dir, "%s\\bead_push", test_tmp());
    for (char *c = dir; *c; c++)
        if (*c == '/') *c = '\\';
    CHECK(util_mkdirs(at(".beads")));
    DeleteFileA(at(".beads\\github-push.json"));
    snprintf(bat, sizeof bat,
             "@echo off\r\n>>\"%s\\bd.log\" echo %%*\r\nif %%1==list type \"%s\\beads.json\"\r\n"
             "if %%1==update if exist \"%s\\bd.fails\" exit /b 1\r\n", dir, dir, dir);
    put("bd.bat", bat);
    snprintf(bat, sizeof bat,
             "@echo off\r\n>>\"%s\\gh.log\" echo %%3 %%4\r\nif %%3==GET type \"%s\\there.json\" & exit /b 0\r\n"
             "type %%6 >>\"%s\\bodies.log\"\r\necho.>>\"%s\\bodies.log\"\r\necho {\"number\":9}\r\n", dir, dir, dir, dir);
    put("gh.bat", bat);

    /* a first run: one issue is right (under the repository's old name), one has an old title, one is open though its
     * bead is closed, one bead links elsewhere, one has no issue */
    snprintf(beads, sizeof beads, "[%s,%s,%s,%s,%s]", A, BEAD("b", "new title", "in_progress", LINK("me/new", "2")),
             BEAD("c", "c", "closed", LINK("me/new", "3")), BEAD("f", "f", "open", LINK("other/repo", "1")),
             BEAD("n", "n", "open", ""));
#define THERE "[[" ISSUE("1", "same", "open") "," ISSUE("2", "old", "open") "],[" ISSUE("3", "c", "open") "]]"
    CHECK_INT_EQ(push(beads, THERE, true, last, sizeof last), 0);
    CHECK_STR_EQ(last, "3 of 5 beads would be pushed");
    CHECK_STR_EQ(take("gh.log"), "GET repos/me/new/issues|");
    CHECK(!util_file_exists(at(".beads\\github-push.json")));
    take("bd.log");
    CHECK_INT_EQ(push(beads, THERE, false, last, sizeof last), 0);
    CHECK_STR_EQ(last, "3 of 5 beads pushed");
    CHECK_STR_EQ(take("gh.log"),
                 "GET repos/me/new/issues|PATCH repos/me/new/issues/2|PATCH repos/me/new/issues/3|POST repos/me/new/issues|");
    CHECK_STR_EQ(take("bd.log"), "list --all --json --limit 0 --readonly|"
                                 "update n --external-ref https://github.com/me/new/issues/9|");
    CHECK_STR_EQ(take("bodies.log"),
                 "{\"title\": \"new title\", \"body\": \"d\", \"state\": \"open\", \"labels\": [\"category::docs\", "
                 "\"priority::medium\", \"status::in_progress\", \"type::bug\", \"z\"]}|"
                 "{\"title\": \"c\", \"body\": \"d\", \"state\": \"closed\", \"labels\": [\"category::docs\", "
                 "\"priority::medium\", \"type::bug\", \"z\"]}|"
                 "{\"title\": \"n\", \"body\": \"d\", \"labels\": [\"category::docs\", \"priority::medium\", \"type::bug\", \"z\"]}|");

    /* nothing changed: one read of the store, one of GitHub */
    snprintf(beads, sizeof beads, "[%s]", A);
    CHECK_INT_EQ(push(beads, "[[]]", false, last, sizeof last), 0);
    CHECK_STR_EQ(last, "0 of 1 beads pushed");
    CHECK_STR_EQ(take("gh.log"), "GET repos/me/new/issues|");
    CHECK_STR_EQ(take("bd.log"), "list --all --json --limit 0 --readonly|");

    /* an issue that a pull request closed while its bead is open is opened again */
    CHECK_INT_EQ(push(beads, "[[" ISSUE("1", "same", "closed") "]]", false, last, sizeof last), 0);
    CHECK_STR_EQ(take("gh.log"), "GET repos/me/new/issues|PATCH repos/me/new/issues/1|");

    /* a new bead whose link cannot be written fails the run, and the next one makes no second issue; it is closed by
     * then, which an issue cannot be when it is made */
    put("bd.fails", "");
    CHECK_INT_EQ(push("[" BEAD("m", "m", "open", "") "]", "[[]]", false, last, sizeof last), 1);
    CHECK_STR_EQ(take("gh.log"), "GET repos/me/new/issues|POST repos/me/new/issues|");
    DeleteFileA(at("bd.fails"));
    CHECK_INT_EQ(push("[" BEAD("m", "m", "closed", "") "]", "[[]]", false, last, sizeof last), 0);
    CHECK_STR_EQ(take("gh.log"), "GET repos/me/new/issues|PATCH repos/me/new/issues/9|");

    /* a bead made and closed between two pushes: the issue is made and then closed */
    CHECK_INT_EQ(push("[" BEAD("k", "k", "closed", "") "]", "[[]]", false, last, sizeof last), 0);
    CHECK_STR_EQ(take("gh.log"), "GET repos/me/new/issues|POST repos/me/new/issues|PATCH repos/me/new/issues/9|");

    CHECK_INT_EQ(bead_push_number("https://github.com/ME/new/issues/12", "me/new", NULL), 12);
    CHECK_INT_EQ(bead_push_number("https://github.com/me/newer/issues/12", "me/new", NULL), 0);
    CHECK_INT_EQ(bead_push_number("https://github.com/me/new/issues/12x", "me/new", NULL), 0);
}
