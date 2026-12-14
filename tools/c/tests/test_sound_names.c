/* test_sound_names: lib/sound_names, on files in the scratch folder and on the disc's Ryu voice and effects banks. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sound_names.h"
#include "test.h"
#include "util.h"

void suite_sound_names(void);

static void test_kind(void)
{
    static const struct {
        int se;
        SoundKind kind;
        int no;
    } cases[] = {
        {0, SOUND_NONE, 0},      {1, SOUND_VOICE, 1},      {63, SOUND_VOICE, 63}, {64, SOUND_NONE, 0},
        {127, SOUND_NONE, 0},    {128, SOUND_EFFECT, 0},   {148, SOUND_EFFECT, 20},
        {208, SOUND_EFFECT, 80}, {209, SOUND_NONE, 0},     {255, SOUND_NONE, 0},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        int no = -1;
        CHECK_INT_EQ(sound_names_kind(cases[i].se, &no), cases[i].kind);
        CHECK_INT_EQ(no, cases[i].no);
    }
}

static const char *const WRITTEN =
    "# Voices of Ryu\n"
    "# used by: nothing above the first line is replaced\n"
    "3 use 5LP\n"
    "# used by: 5LP\n"
    "# my own note\n"
    "\n"
    "  12\theard\t  Hadouken, the long one  \r\n"
    "# used by: 236P\n";

static void test_read_write_and_keep_a_heard_line(void)
{
    char *dir = util_path_join(test_tmp(), "sound_names");
    util_mkdirs(dir);
    char *path = sound_names_path(dir, 0x00);
    CHECK(strstr(path, "char_00.txt") != NULL);
    char *effects = sound_names_path(dir, SOUND_NAMES_EFFECTS);
    CHECK(strstr(effects, "effects.txt") != NULL);
    free(effects);
    remove(path);

    SoundNames n = {0};
    char *err = NULL;
    CHECK(sound_names_load(path, &n, &err)); /* no file: an empty table */
    CHECK_INT_EQ(n.v.n, 0);

    CHECK(util_write_text(path, WRITTEN));
    CHECK(sound_names_load(path, &n, &err));
    CHECK_INT_EQ(n.v.n, 2);
    const SoundName *a = sound_names_get(&n, 3), *b = sound_names_get(&n, 12);
    CHECK(a && !a->heard && !strcmp(a->name, "5LP"));
    CHECK(b && b->heard && !strcmp(b->name, "Hadouken, the long one"));
    CHECK(sound_names_get(&n, 4) == NULL);

    /* what was read is written again, and reads the same */
    CHECK(sound_names_save(path, &n, &err));
    SoundNames again = {0};
    CHECK(sound_names_load(path, &again, &err));
    char *t1 = sound_names_render(&n), *t2 = sound_names_render(&again);
    CHECK_STR_EQ(t1, t2);
    free(t1);
    free(t2);

    /* the generator's table: the "use" line follows it, the "heard" line stays, its used-by line is replaced */
    SoundNames gen = {0};
    sound_names_init(&gen);
    sound_names_set(&gen, 3, false, "light attacks", "# used by: 5LP, 2LP\n");
    sound_names_set(&gen, 12, false, "Hadouken", "# used by: 236P, 236PP\n");
    sound_names_set(&gen, 1, false, "hurt", "");
    sound_names_merge(&again, &gen);
    CHECK_INT_EQ(again.v.n, 3);
    CHECK_INT_EQ(again.v.v[0].no, 1); /* a new line goes to its number's place */
    a = sound_names_get(&again, 3);
    b = sound_names_get(&again, 12);
    CHECK_STR_EQ(a->name, "light attacks");
    CHECK_STR_EQ(a->notes, "# used by: 5LP, 2LP\n# my own note\n");
    CHECK(b->heard);
    CHECK_STR_EQ(b->name, "Hadouken, the long one");
    CHECK_STR_EQ(b->notes, "# used by: 236P, 236PP\n");

    /* the silence comment is the generator's too: put under a line, a heard one as well, and replaced, not doubled */
    sound_names_set(&gen, 12, false, "Hadouken", "# used by: 236P, 236PP\n" SOUND_NAMES_SILENT " nothing\n");
    sound_names_merge(&again, &gen);
    sound_names_merge(&again, &gen);
    b = sound_names_get(&again, 12);
    CHECK_STR_EQ(b->name, "Hadouken, the long one");
    CHECK_STR_EQ(b->notes, "# used by: 236P, 236PP\n# silent: nothing\n");
    sound_names_set(&gen, 12, false, "Hadouken", "# used by: 236P, 236PP\n");
    sound_names_merge(&again, &gen);
    b = sound_names_get(&again, 12);
    CHECK_STR_EQ(b->notes, "# used by: 236P, 236PP\n");

    /* a person's rename: the line is "heard", the rest of the file stays */
    CHECK(sound_names_rename(dir, 0x00, 3, "  Ha!\n ", &err));
    CHECK(sound_names_load(path, &n, &err));
    a = sound_names_get(&n, 3);
    CHECK(a && a->heard);
    CHECK_STR_EQ(a->name, "Ha!");
    CHECK_STR_EQ(a->notes, "# used by: 5LP\n# my own note\n");
    CHECK_STR_EQ(n.head, "# Voices of Ryu\n# used by: nothing above the first line is replaced\n");

    CHECK(!sound_names_rename(dir, 0x00, 3, "   ", &err));
    CHECK(err != NULL);
    free(err);
    err = NULL;

    /* a line that is not a sound is refused, with its number */
    CHECK(util_write_text(path, "3 use 5LP\n4 maybe what\n"));
    CHECK(!sound_names_load(path, &n, &err));
    CHECK(err && strstr(err, "line 2"));
    CHECK_INT_EQ(n.v.n, 0);
    free(err);
    err = NULL;
    CHECK(!sound_names_rename(dir, 0x00, 3, "x", &err)); /* a file that cannot be read is not written over */
    free(err);
    char *kept = util_read_text(path);
    CHECK(kept && !strcmp(kept, "3 use 5LP\n4 maybe what\n"));
    free(kept);

    sound_names_free(&n);
    sound_names_free(&again);
    sound_names_free(&gen);
    free(path);
    free(dir);
}

static void test_bank_numbers(void)
{
    char *path = util_path_join(test_root(), "ports/build-dist/disc/PL00_VOI.BIN");
    if (!util_file_exists(path)) {
        fprintf(stderr, "  sound_names: no PL00_VOI.BIN under ports/build-dist/disc, bank case not run\n");
        free(path);
        return;
    }
    SoundNumbers numbers = {0};
    char *err = NULL;
    CHECK(sound_names_bank_numbers(path, &numbers, &err));
    CHECK_INT_EQ(numbers.n, 44);
    if (numbers.n == 44) {
        CHECK_INT_EQ(numbers.v[0], 0);
        CHECK_INT_EQ(numbers.v[43], 43);
    }
    VEC_FREE(&numbers);
    free(path);
}

/* Ryu's bank and the effects' on the disc: which numbers play nothing. 6 is an entry that asks the driver for nothing,
 * 44 a number past the table. */
static void test_silent_numbers(void)
{
    char *disc = util_path_join(test_root(), SOUND_NAMES_DISC_DIR);
    char *voices = sound_names_bank_path(disc, 0x00), *effects = sound_names_bank_path(disc, SOUND_NAMES_EFFECTS);
    CHECK(strstr(voices, "PL00_VOI.BIN") != NULL);
    CHECK(strstr(effects, "SE_COMN.BIN") != NULL);
    SoundSilent s;
    char *err = NULL;
    /* no file, and a file that is no bank: nothing is called silent */
    char *none = util_path_join(test_tmp(), "no_bank.bin");
    remove(none);
    s.no[6] = true;
    CHECK(!sound_names_bank_silent(none, 0x00, &s, &err));
    CHECK(err != NULL && !s.no[6]);
    free(err);
    err = NULL;
    CHECK(util_write_text(none, "DTPK but nothing else"));
    CHECK(!sound_names_bank_silent(none, 0x00, &s, &err));
    CHECK(err != NULL && !s.no[6]);
    free(err);
    err = NULL;
    free(none);
    if (!util_file_exists(voices) || !util_file_exists(effects)) {
        fprintf(stderr, "  sound_names: no banks under ports/build-dist/disc, silent case not run\n");
    } else {
        CHECK(!sound_names_bank_silent(voices, 0x01, &s, &err)); /* Ryu's bank answers only as Ryu's */
        CHECK(err != NULL);
        free(err);
        err = NULL;
        CHECK(sound_names_bank_silent(voices, 0x00, &s, &err));
        CHECK(!s.no[0]);
        CHECK(s.no[6]);
        CHECK(!s.no[21]);
        CHECK(s.no[44]);
        CHECK(s.no[255]);
        CHECK(sound_names_bank_silent(effects, SOUND_NAMES_EFFECTS, &s, &err));
        int silent = 0;
        for (int no = 0; no <= SOUND_NAMES_EFFECT_MAX; no++) silent += s.no[no];
        CHECK_INT_EQ(silent, 17);
        CHECK(!s.no[20]);
    }
    free(voices);
    free(effects);
    free(disc);
}

void suite_sound_names(void)
{
    test_kind();
    test_read_write_and_keep_a_heard_line();
    test_bank_numbers();
    test_silent_numbers();
}
