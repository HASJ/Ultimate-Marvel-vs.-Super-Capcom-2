/* Tests of state_groups (tools/move_editor/state_groups.py): lib/state_groups.c and lib/state_groups_build.c.
 *
 * The fixed cases are in state_groups_cases.inc, which handoff/py/groups_cases.py writes from the real state_groups.py: small
 * hand-made worlds (a character's actions, sequences, hit rows and attack names, a catalog, movelist rows, throw specs, throw kinds,
 * chains and links, as JSON), an operation and its arguments, and the Python's result in the line formats of lib/dump_groups.c and of
 * the printers below. Each case builds its world here, runs the operation and compares the text with the Python's. The operations:
 *   raw_label group_sym state_text group_actions shared_label phase_of funcs_of state_order header_text norm common_name
 *   anim_raw_name hit_raw_name editor_key model_actions last_hit_row same_table_as_lower ternary_links state_names
 *     the functions above _Builder, one call each
 *   anim_item hit_item add editor_entry catalog_entry setter_throw_name throw_entries throw_row new_throw follow_continuations
 *   move_it_hands_to note_twins mark_shared order_homes
 *     the _Builder methods, on a new builder of the world
 *   entry_props
 *     Entry.anims and Entry.hits of a hand-made entry
 *   build
 *     MoveTree(char_id, _Builder(...).build()), the last line of build_move_tree, then the MoveTree methods
 * After the cases come the tests of tools/move_editor/test_state_groups.py that need neither editor_data, frame_data nor Tk, ported
 * by hand on the real characters. No test reads handoff/. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "csrc.h"
#include "fixtures/dump_groups.h"
#include "fixtures/dump_walk.h"
#include "move_catalog.h"
#include "pyjson.h"
#include "pyre.h"
#include "state_groups.h"
#include "test.h"
#include "throw_states.h"
#include "util.h"

#include "state_groups_cases.inc"

/* ---- JSON access ---- */

static const PyJson *jget(const PyJson *o, const char *k)
{
    const PyJson *v = pyjson_obj_get(o, k);
    if (!v) util_die("test_state_groups: the key %s is missing", k);
    return v;
}

static const PyJson *jat(const PyJson *a, size_t i)
{
    return pyjson_arr_get(a, i);
}

static int64_t jint(const PyJson *v)
{
    return pyjson_get_int(v);
}

static const char *jstr(const PyJson *v)
{
    return pyjson_get_str(v);
}

/* A string, or NULL for a JSON null. */
static const char *jopt(const PyJson *v)
{
    return pyjson_type(v) == PYJSON_NULL ? NULL : pyjson_get_str(v);
}

static char *jdup(const PyJson *v)
{
    const char *s = jopt(v);
    return s ? util_xstrdup(s) : NULL;
}

static void jstrs(const PyJson *arr, StrList *out)
{
    for (size_t i = 0; i < pyjson_arr_len(arr); i++) strlist_push(out, jstr(jat(arr, i)));
}

static char *joined(const char *const *parts)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; parts[i]; i++) sb_puts(&sb, parts[i]);
    return sb.s;
}

static PyJson *json_of(const char *const *parts)
{
    char *text = joined(parts), *jerr = NULL;
    PyJson *v = pyjson_loads(text, strlen(text), &jerr);
    if (!v) util_die("test_state_groups: %s", jerr ? jerr : "bad JSON");
    free(text);
    return v;
}

/* ThrowInput holds string literals. */
static const char *word(const char *s)
{
    static const char *const words[] = {"ground", "crouch", "air", "HP", "HK"};
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++)
        if (!strcmp(words[i], s)) return words[i];
    util_die("test_state_groups: unknown throw input word %s", s);
    return NULL;
}

/* ---- a world ---- */

typedef struct {
    CharSourceData cd;
    McCatalog *cat;
    VEC(SgEditorMove) moves;
    ThrowSpecVec specs;
    SgThrowKinds kinds;
    SgChains chains;
    SgLinks links;
} World;

static void replace(char **dst, const char *s)
{
    free(*dst);
    *dst = util_xstrdup(s);
}

static void read_cd(World *w, const PyJson *o)
{
    const PyJson *a = jget(o, "actions"), *seqs = jget(o, "sequences"), *hits = jget(o, "hit_data"), *names = jget(o, "atck_names");
    CharSourceData *cd = &w->cd;
    cd->char_id = jint(jget(o, "char_id"));
    cd->header_comment = util_xstrdup("");
    jstrs(jget(o, "char_tbl"), &cd->char_tbl);
    for (size_t i = 0; i < pyjson_arr_len(a); i++) {
        const PyJson *x = jat(a, i);
        ActionEntry ae;
        char label[256];
        memset(&ae, 0, sizeof ae);
        ae.group = jint(jat(x, 0));
        ae.anim_idx = jint(jat(x, 1));
        ae.seq_name = util_xstrdup(jstr(jat(x, 2)));
        snprintf(label, sizeof label, "[%02lld:%02lld] %s", (long long)ae.group, (long long)ae.anim_idx, ae.seq_name);
        ae.display_label = util_xstrdup(label);
        VEC_PUSH(&cd->actions, ae);
    }
    for (size_t i = 0; i < pyjson_obj_len(seqs); i++) {
        const PyJson *items = pyjson_obj_val(seqs, i);
        CharSequence *s = util_xcalloc(1, sizeof *s);
        s->name = util_xstrdup(pyjson_obj_key(seqs, i));
        s->comment = util_xstrdup("");
        for (size_t k = 0; k < pyjson_arr_len(items); k++) {
            const PyJson *it = jat(items, k);
            SeqItem si;
            memset(&si, 0, sizeof si);
            if (!strcmp(jstr(jat(it, 0)), "next")) {
                si.kind = SEQ_ITEM_NEXT;
                si.target = util_xstrdup(jstr(jat(it, 1)));
            } else {
                si.kind = SEQ_ITEM_RAW;
                si.value = jint(jat(it, 1));
            }
            VEC_PUSH(&s->items, si);
        }
        smap_set(&cd->sequences, s->name, smap_val_p(s));
    }
    for (size_t i = 0; i < pyjson_arr_len(hits); i++) {
        const PyJson *h = jat(hits, i), *v = jget(h, "v");
        HitData hd;
        memset(&hd, 0, sizeof hd);
        for (size_t k = 0; k < C_DATA_HIT_DATA_FIELDS; k++) hd.v[k] = jint(jat(v, k));
        hd.comment = util_xstrdup(jstr(jget(h, "comment")));
        VEC_PUSH(&cd->hit_data, hd);
    }
    for (size_t i = 0; i < pyjson_arr_len(names); i++) c_data_intstr_set(&cd->atck_names, jint(jat(jat(names, i), 0)), jstr(jat(jat(names, i), 1)));
}

static void read_cat(World *w, const PyJson *o)
{
    const PyJson *ms = jget(o, "cat");
    w->cat = move_catalog_catalog_new((int)jint(jget(o, "char_id")));
    for (size_t i = 0; i < pyjson_arr_len(ms); i++) {
        const PyJson *x = jat(ms, i), *vs = jget(x, "versions"), *st = jget(x, "states"), *hs = jget(x, "hits");
        McMove *m = move_catalog_move_new(jstr(jget(x, "key")), jstr(jget(x, "name")));
        replace(&m->command, jstr(jget(x, "command")));
        replace(&m->kind, jstr(jget(x, "kind")));
        for (size_t k = 0; k < pyjson_arr_len(vs); k++) {
            const PyJson *v = jat(vs, k), *cs = jat(v, 2);
            McVersion ver;
            memset(&ver, 0, sizeof ver);
            ver.key = util_xstrdup(jstr(jat(v, 0)));
            ver.label = util_xstrdup(jstr(jat(v, 1)));
            for (size_t c = 0; c < pyjson_arr_len(cs); c++) {
                CVer cv = {(int)jint(jat(jat(cs, c), 0)), (int)jint(jat(jat(cs, c), 1))};
                VEC_PUSH(&ver.combos, cv);
            }
            VEC_PUSH(&m->versions, ver);
        }
        for (size_t k = 0; k < pyjson_arr_len(st); k++) {
            const PyJson *s = jat(st, k);
            McState *ms1 = move_catalog_state_new(jint(jget(s, "group")), jint(jget(s, "anim")));
            replace(&ms1->label, jstr(jget(s, "label")));
            jstrs(jget(s, "funcs"), &ms1->funcs);
            ms1->effect = pyjson_get_bool(jget(s, "effect"));
            VEC_PUSH(&m->states, ms1);
        }
        for (size_t k = 0; k < pyjson_arr_len(hs); k++) {
            const PyJson *h = jat(hs, k);
            McHit *mh = move_catalog_hit_new(jint(jget(h, "atck_no")));
            replace(&mh->label, jstr(jget(h, "label")));
            mh->effect = pyjson_get_bool(jget(h, "effect"));
            VEC_PUSH(&m->hits, mh);
        }
        m->form = jdup(jget(x, "form"));
        replace(&m->form_label, jstr(jget(x, "form_label")));
        jstrs(jget(x, "funcs_seen"), &m->funcs_seen);
        VEC_PUSH(&w->cat->moves, m);
    }
}

static void read_moves(World *w, const PyJson *v)
{
    for (size_t i = 0; i < pyjson_arr_len(v); i++) {
        const PyJson *o = jat(v, i), *st = jget(o, "states"), *an = jget(o, "atck_no");
        SgEditorMove em;
        memset(&em, 0, sizeof em);
        em.category = jdup(jget(o, "category"));
        em.label = jdup(jget(o, "label"));
        em.input = jdup(jget(o, "input"));
        em.move_id = jdup(jget(o, "move_id"));
        for (size_t k = 0; k < pyjson_arr_len(st); k++) {
            const PyJson *s = jat(st, k);
            SgEmState x = {jint(jat(s, 0)), jint(jat(s, 1)), pyjson_get_bool(jat(s, 2))};
            VEC_PUSH(&em.states, x);
        }
        em.has_atck_no = pyjson_type(an) != PYJSON_NULL;
        em.atck_no = em.has_atck_no ? jint(an) : 0;
        em.catalog_key = jdup(jget(o, "catalog_key"));
        em.form = jdup(jget(o, "form"));
        VEC_PUSH(&w->moves, em);
    }
}

static void read_specs(World *w, const PyJson *v)
{
    for (size_t i = 0; i < pyjson_arr_len(v); i++) {
        const PyJson *o = jat(v, i), *a;
        ThrowSpec sp;
        memset(&sp, 0, sizeof sp);
        sp.catch_no = jint(jget(o, "catch_no"));
        a = jget(o, "inputs");
        for (size_t k = 0; k < pyjson_arr_len(a); k++) {
            ThrowInput t = {word(jstr(jat(jat(a, k), 0))), word(jstr(jat(jat(a, k), 1)))};
            VEC_PUSH(&sp.inputs, t);
        }
        sp.command = util_xstrdup(jstr(jget(o, "command")));
        a = jget(o, "states");
        for (size_t k = 0; k < pyjson_arr_len(a); k++) {
            ThrowState t = {jint(jat(jat(a, k), 0)), jint(jat(jat(a, k), 1))};
            VEC_PUSH(&sp.states, t);
        }
        a = jget(o, "atck_nos");
        for (size_t k = 0; k < pyjson_arr_len(a); k++) {
            int64_t r = jint(jat(a, k));
            VEC_PUSH(&sp.atck_nos, r);
        }
        jstrs(jget(o, "setters"), &sp.setters);
        jstrs(jget(o, "hands_to"), &sp.hands_to);
        VEC_PUSH(&w->specs, sp);
    }
}

static void world_load(World *w, int wi)
{
    PyJson *o = json_of(SG_WORLDS[wi]);
    const PyJson *v;
    memset(w, 0, sizeof *w);
    read_cd(w, o);
    read_cat(w, o);
    read_moves(w, jget(o, "moves"));
    read_specs(w, jget(o, "specs"));
    v = jget(o, "kinds");
    for (size_t i = 0; i < pyjson_arr_len(v); i++) {
        SgThrowKind k = {util_xstrdup(jstr(jat(jat(v, i), 0))), util_xstrdup(jstr(jat(jat(v, i), 1)))};
        VEC_PUSH(&w->kinds, k);
    }
    v = jget(o, "chains");
    for (size_t i = 0; i < pyjson_arr_len(v); i++) {
        const PyJson *c = jat(v, i), *k = jat(c, 0), *refs = jat(c, 1);
        SgChain ch;
        memset(&ch, 0, sizeof ch);
        ch.group = jint(jat(k, 0));
        ch.anim = jint(jat(k, 1));
        for (size_t r = 0; r < pyjson_arr_len(refs); r++) {
            SgRef x = {jint(jat(jat(refs, r), 0)), jint(jat(jat(refs, r), 1))};
            VEC_PUSH(&ch.refs, x);
        }
        VEC_PUSH(&w->chains, ch);
    }
    v = jget(o, "links");
    for (size_t i = 0; i < pyjson_arr_len(v); i++) {
        const PyJson *l = jat(v, i), *r = jat(l, 0);
        state_groups_link_push(&w->links, jint(jat(r, 0)), jint(jat(r, 1)), jstr(jat(l, 1)), jstr(jat(l, 2)));
    }
    pyjson_free(o);
}

static void world_free(World *w)
{
    for (size_t i = 0; i < w->moves.n; i++) state_groups_editor_move_free(&w->moves.v[i]);
    VEC_FREE(&w->moves);
    for (size_t i = 0; i < w->specs.n; i++) {
        ThrowSpec *sp = &w->specs.v[i];
        VEC_FREE(&sp->inputs);
        free(sp->command);
        VEC_FREE(&sp->states);
        VEC_FREE(&sp->atck_nos);
        strlist_free(&sp->why);
        strlist_free(&sp->setters);
        strlist_free(&sp->hands_to);
    }
    VEC_FREE(&w->specs);
    state_groups_throw_kinds_free(&w->kinds);
    state_groups_chains_free(&w->chains);
    state_groups_links_free(&w->links);
    move_catalog_catalog_free(w->cat);
    c_data_free(&w->cd);
}

static void builder_of(SgBuilder *b, const World *w)
{
    state_groups_builder_init(b, &w->cd, w->cat, w->moves.v, w->moves.n, &w->links, w->specs.v, w->specs.n, &w->kinds, &w->chains);
}

/* ---- the printers of the case lines (the twins of handoff/py/groups_cases.py) ---- */

static void put_q(StrBuf *sb, const char *s)
{
    dump_walk_put_q(sb, s ? s : "");
}

static void put_eq_q(StrBuf *sb, const char *s)
{
    sb_puts(sb, "= ");
    put_q(sb, s);
    sb_putc(sb, '\n');
}

static void put_names(StrBuf *sb, const StrList *l)
{
    dump_walk_put_names(sb, l);
}

static void put_ints(StrBuf *sb, const McIntVec *v)
{
    sb_putc(sb, '[');
    for (size_t i = 0; i < v->n; i++) sb_printf(sb, "%s%lld", i ? " " : "", (long long)v->v[i]);
    sb_putc(sb, ']');
}

static void put_refset(StrBuf *sb, const SgRefVec *v)
{
    sb_putc(sb, '[');
    for (size_t i = 0; i < v->n; i++) sb_printf(sb, "%s%lld,%lld", i ? " " : "", (long long)v->v[i].group, (long long)v->v[i].anim);
    sb_putc(sb, ']');
}

static void put_folders(StrBuf *sb, SgFolder *const *folders, size_t n)
{
    for (size_t f = 0; f < n; f++) {
        if (!folders[f]->entries.n) continue;
        sb_puts(sb, "folder ");
        put_q(sb, folders[f]->name);
        sb_printf(sb, " entries=%zu\n", folders[f]->entries.n);
        for (size_t e = 0; e < folders[f]->entries.n; e++) dump_groups_put_entry(sb, " ", folders[f]->entries.v[e]);
    }
}

static size_t folder_ix(const char *name)
{
    for (size_t i = 0; i < STATE_GROUPS_N_FOLDERS; i++)
        if (!strcmp(state_groups_folder_names[i], name)) return i;
    util_die("test_state_groups: no folder %s", name);
    return 0;
}

static void entry_pos(StrBuf *sb, const SgTree *t, const SgEntry *e)
{
    for (size_t f = 0; f < t->folders.n; f++)
        for (size_t i = 0; i < t->folders.v[f]->entries.n; i++)
            if (t->folders.v[f]->entries.v[i] == e) {
                sb_printf(sb, "%zu.%zu", f, i);
                return;
            }
    util_die("test_state_groups: an entry not in the tree");
}

/* methods_lines of groups_cases.py: the MoveTree methods on `t`, with the extra name parts of `parts`. */
static void put_methods(StrBuf *sb, const SgTree *t, const PyJson *parts)
{
    static const char *const kinds[4] = {NULL, "anim", "hit", "ver"};
    SgRefVec anims;
    McIntVec rows;
    for (int k = 0; k < 4; k++) {
        SgItemPtrs it = state_groups_tree_items(t, kinds[k]);
        sb_puts(sb, "items ");
        if (kinds[k]) put_q(sb, kinds[k]);
        else sb_puts(sb, "none");
        sb_printf(sb, " %zu\n", it.n);
        for (size_t i = 0; i < it.n; i++) {
            sb_printf(sb, " %lld,%lld ", (long long)it.v[i]->ref[0], (long long)it.v[i]->ref[1]);
            put_q(sb, it.v[i]->name);
            sb_putc(sb, '\n');
        }
        VEC_FREE(&it);
    }
    anims = state_groups_tree_anims(t);
    sb_puts(sb, "anims ");
    for (size_t i = 0; i < anims.n; i++) sb_printf(sb, "%s%lld,%lld", i ? " " : "", (long long)anims.v[i].group, (long long)anims.v[i].anim);
    sb_putc(sb, '\n');
    VEC_FREE(&anims);
    rows = state_groups_tree_hit_rows(t);
    sb_puts(sb, "hit_rows ");
    put_ints(sb, &rows);
    sb_putc(sb, '\n');
    VEC_FREE(&rows);
    for (int i = 0; i < STATE_GROUPS_N_FOLDERS + 2; i++) {
        const char *name = i < STATE_GROUPS_N_FOLDERS ? state_groups_folder_names[i] : i == STATE_GROUPS_N_FOLDERS ? "No such folder" : "";
        const SgFolder *f = state_groups_tree_folder(t, name);
        sb_puts(sb, "folder ");
        put_q(sb, name);
        sb_puts(sb, " = ");
        if (!f) sb_puts(sb, "none");
        else
            for (size_t k = 0; k < t->folders.n; k++)
                if (t->folders.v[k] == f) sb_printf(sb, "%zu", k);
        sb_putc(sb, '\n');
    }
    for (int i = 0; i < STATE_GROUPS_N_FOLDERS + 1; i++) {
        const char *name = i < STATE_GROUPS_N_FOLDERS ? state_groups_folder_names[i] : "No such folder";
        StrList ps = {0};
        strlist_push(&ps, "");
        strlist_push(&ps, "zz no such part");
        jstrs(parts, &ps);
        for (size_t p = 0; p < ps.n; p++) {
            const SgEntry *e = state_groups_tree_entry(t, name, ps.v[p]);
            sb_puts(sb, "entry ");
            put_q(sb, name);
            sb_putc(sb, ' ');
            put_q(sb, ps.v[p]);
            sb_puts(sb, " = ");
            if (e) entry_pos(sb, t, e);
            else sb_puts(sb, "none");
            sb_putc(sb, '\n');
        }
        strlist_free(&ps);
    }
}

/* ---- the cases ---- */

static const McMove *move_at(const World *w, const PyJson *a)
{
    return w->cat->moves.v[jint(jget(a, "move"))];
}

static SgItem *must(SgItem *it)
{
    if (!it) util_die("test_state_groups: a case item is None");
    return it;
}

/* home_item of groups_cases.py: an item of a hand-made entry, ["anim", ref] | ["hit", [row, 0]] | ["ver", ref]. */
static SgItem *home_item(const SgBuilder *b, const PyJson *x)
{
    const char *kind = jstr(jat(x, 0));
    const PyJson *ref = jat(x, 1);
    SgItem *it;
    if (!strcmp(kind, "anim")) return must(state_groups_builder_anim_item(b, jint(jat(ref, 0)), jint(jat(ref, 1)), "home", NULL, NULL, false, NULL));
    if (!strcmp(kind, "hit")) return must(state_groups_builder_hit_item(b, jint(jat(ref, 0)), "home", NULL, NULL));
    it = state_groups_item_new("ver", jint(jat(ref, 0)), jint(jat(ref, 1)), "Light", "version L", "catalog", NULL, false, "");
    replace(&it->key, "L");
    return it;
}

static void put_item_refs(StrBuf *sb, const char *label, const SgItemPtrs *items)
{
    sb_puts(sb, label);
    for (size_t i = 0; i < items->n; i++) sb_printf(sb, "%s%lld,%lld", i ? " " : "", (long long)items->v[i]->ref[0], (long long)items->v[i]->ref[1]);
    sb_putc(sb, '\n');
}

/* An entry of note_twins, mark_shared and order_homes: [folder, key, name, items]. */
static void put_home_entries(SgBuilder *b, const PyJson *entries)
{
    for (size_t i = 0; i < pyjson_arr_len(entries); i++) {
        const PyJson *x = jat(entries, i), *items = jat(x, 3);
        SgEntry *e = state_groups_entry_new(jstr(jat(x, 1)), jstr(jat(x, 2)), "move", "", "");
        for (size_t k = 0; k < pyjson_arr_len(items); k++) {
            SgItem *it = home_item(b, jat(items, k));
            VEC_PUSH(&e->items, it);
        }
        VEC_PUSH(&b->folders[folder_ix(jstr(jat(x, 0)))]->entries, e);
    }
}

static void run_builder_case(const World *w, const char *op, const PyJson *a, StrBuf *sb)
{
    SgBuilder b;
    builder_of(&b, w);
    if (!strcmp(op, "anim_item")) {
        const PyJson *ref = jget(a, "ref");
        StrList funcs = {0};
        SgItem *it;
        jstrs(jget(a, "funcs"), &funcs);
        it = state_groups_builder_anim_item(&b, jint(jat(ref, 0)), jint(jat(ref, 1)), jstr(jget(a, "via")), jstr(jget(a, "label")), &funcs,
                                            pyjson_get_bool(jget(a, "effect")), jstr(jget(a, "note")));
        dump_groups_put_item(sb, "", it);
        state_groups_item_free(it);
        strlist_free(&funcs);
    } else if (!strcmp(op, "hit_item")) {
        SgItem *it = state_groups_builder_hit_item(&b, jint(jget(a, "row")), jstr(jget(a, "via")), jstr(jget(a, "label")), jstr(jget(a, "note")));
        dump_groups_put_item(sb, "", it);
        state_groups_item_free(it);
    } else if (!strcmp(op, "add")) {
        const PyJson *items = jget(a, "items");
        SgEntry *e = state_groups_entry_new("k", "n", "move", "", "");
        for (size_t i = 0; i < pyjson_arr_len(items); i++) {
            const PyJson *ref = jat(jat(items, i), 1);
            if (!strcmp(jstr(jat(jat(items, i), 0)), "anim"))
                state_groups_builder_add(&b, e, state_groups_builder_anim_item(&b, jint(jat(ref, 0)), jint(jat(ref, 1)), "walk", NULL, NULL, false, NULL));
            else
                state_groups_builder_add(&b, e, state_groups_builder_hit_item(&b, jint(jat(ref, 0)), "walk", NULL, NULL));
        }
        dump_groups_put_entry(sb, "", e);
        sb_puts(sb, "claimed_anims ");
        put_refset(sb, &b.claimed_anims);
        sb_puts(sb, "\nclaimed_rows ");
        put_ints(sb, &b.claimed_rows);
        sb_putc(sb, '\n');
        state_groups_entry_free(e);
    } else if (!strcmp(op, "editor_entry")) {
        SgEntry *e = state_groups_builder_editor_entry(&b, &w->moves.v[jint(jget(a, "em"))]);
        dump_groups_put_entry(sb, "", e);
        state_groups_entry_free(e);
    } else if (!strcmp(op, "catalog_entry")) {
        const PyJson *ms = jget(a, "moves");
        for (size_t i = 0; i < pyjson_arr_len(ms); i++) {
            SgEntry *e = state_groups_builder_catalog_entry(&b, w->cat->moves.v[jint(jat(ms, i))]);
            dump_groups_put_entry(sb, "", e);
            state_groups_entry_free(e);
            sb_puts(sb, "grab_owned ");
            put_names(sb, &b.grab_owned);
            sb_putc(sb, '\n');
        }
    } else if (!strcmp(op, "setter_throw_name")) {
        char *r = state_groups_builder_setter_throw_name(&b, jstr(jget(a, "func")));
        put_eq_q(sb, r);
        free(r);
    } else if (!strcmp(op, "throw_entries")) {
        const PyJson *ems = jget(a, "ems");
        SgFolder *f = b.folders[folder_ix("Throws")];
        for (size_t i = 0; i < pyjson_arr_len(ems); i++) {
            SgEntry *e = state_groups_builder_editor_entry(&b, &w->moves.v[jint(jat(ems, i))]);
            VEC_PUSH(&f->entries, e);
        }
        state_groups_builder_throw_entries(&b);
        sb_puts(sb, "folder ");
        put_q(sb, f->name);
        sb_printf(sb, " entries=%zu\n", f->entries.n);
        for (size_t e = 0; e < f->entries.n; e++) dump_groups_put_entry(sb, " ", f->entries.v[e]);
        for (size_t i = 0; i < b.throw_rank.n; i++) {
            sb_puts(sb, "rank ");
            put_q(sb, b.throw_rank.v[i].key);
            sb_printf(sb, " %lld\n", (long long)b.throw_rank.v[i].val);
        }
    } else if (!strcmp(op, "throw_row")) {
        const PyJson *fr = jget(a, "free");
        StrMap free_entries = {0};
        SgEntryPtrs own = {0};
        SgEntry *r;
        for (size_t i = 0; i < pyjson_arr_len(fr); i++) {
            SgEntry *e = state_groups_entry_new(jstr(jat(jat(fr, i), 0)), "", "move", jstr(jat(jat(fr, i), 1)), "");
            VEC_PUSH(&own, e);
            smap_set(&free_entries, e->key, smap_val_p(e));
        }
        r = state_groups_builder_throw_row(&b, &w->specs.v[jint(jget(a, "spec"))], jstr(jget(a, "kind")), &free_entries);
        if (r) put_eq_q(sb, r->key);
        else sb_puts(sb, "= none\n");
        for (size_t i = 0; i < own.n; i++) state_groups_entry_free(own.v[i]);
        VEC_FREE(&own);
        smap_free(&free_entries);
    } else if (!strcmp(op, "new_throw")) {
        SgEntry *e = state_groups_new_throw(&w->specs.v[jint(jget(a, "spec"))], jstr(jget(a, "kind")));
        dump_groups_put_entry(sb, "", e);
        state_groups_entry_free(e);
    } else if (!strcmp(op, "follow_continuations")) {
        const PyJson *refs = jget(a, "refs"), *claim = jget(a, "claim");
        SgEntry *e = state_groups_entry_new("k", "n", "move", "", "");
        VEC_PUSH(&b.folders[folder_ix(jstr(jget(a, "folder")))]->entries, e);
        for (size_t i = 0; i < pyjson_arr_len(refs); i++)
            state_groups_builder_add(&b, e, state_groups_builder_anim_item(&b, jint(jat(jat(refs, i), 0)), jint(jat(jat(refs, i), 1)), "throw", NULL, NULL,
                                                                           false, NULL));
        for (size_t i = 0; i < pyjson_arr_len(claim); i++) state_groups_refset_add(&b.claimed_anims, jint(jat(jat(claim, i), 0)), jint(jat(jat(claim, i), 1)));
        state_groups_builder_follow_continuations(&b);
        dump_groups_put_entry(sb, "", e);
    } else if (!strcmp(op, "move_it_hands_to")) {
        static const char *const keys[2] = {"specials", "hypers"};
        static const char *const folders[2] = {"Specials", "Hypers"};
        SgEntry *r;
        for (int k = 0; k < 2; k++) {
            const PyJson *ks = jget(a, keys[k]);
            for (size_t i = 0; i < pyjson_arr_len(ks); i++) {
                SgEntry *e = state_groups_entry_new(jstr(jat(ks, i)), jstr(jat(ks, i)), "move", "", "");
                VEC_PUSH(&b.folders[folder_ix(folders[k])]->entries, e);
            }
        }
        r = state_groups_builder_move_it_hands_to(&b, &w->specs.v[jint(jget(a, "spec"))]);
        if (r) put_eq_q(sb, r->key);
        else sb_puts(sb, "= none\n");
    } else if (!strcmp(op, "entry_props")) {
        const PyJson *items = jget(a, "items");
        SgEntry *e = state_groups_entry_new("k", "n", "move", "", "");
        SgItemPtrs an, hi;
        for (size_t k = 0; k < pyjson_arr_len(items); k++) {
            SgItem *it = home_item(&b, jat(items, k));
            VEC_PUSH(&e->items, it);
        }
        an = state_groups_entry_anims(e);
        hi = state_groups_entry_hits(e);
        put_item_refs(sb, "anims ", &an);
        put_item_refs(sb, "hits ", &hi);
        VEC_FREE(&an);
        VEC_FREE(&hi);
        state_groups_entry_free(e);
    } else if (!strcmp(op, "note_twins") || !strcmp(op, "mark_shared") || !strcmp(op, "order_homes")) {
        const PyJson *rank = pyjson_obj_get(a, "rank");
        put_home_entries(&b, jget(a, "entries"));
        for (size_t i = 0; rank && i < pyjson_arr_len(rank); i++) move_catalog_keyint_set(&b.throw_rank, jstr(jat(jat(rank, i), 0)), jint(jat(jat(rank, i), 1)));
        if (!strcmp(op, "note_twins")) state_groups_builder_note_twins(&b, b.folders, STATE_GROUPS_N_FOLDERS);
        else if (!strcmp(op, "mark_shared")) state_groups_mark_shared(b.folders, STATE_GROUPS_N_FOLDERS);
        else state_groups_builder_order_homes(&b);
        put_folders(sb, b.folders, STATE_GROUPS_N_FOLDERS);
    } else if (!strcmp(op, "build")) {
        /* the last line of build_move_tree, MoveTree(char_id, _Builder(...).build()), with the world's inputs */
        SgTree *t = state_groups_build_move_tree((int)w->cd.char_id, &w->cd, w->cat, w->moves.v, w->moves.n, &w->links, w->specs.v, w->specs.n,
                                                 &w->kinds, &w->chains, NULL);
        dump_groups_put_tree(sb, t);
        put_methods(sb, t, jget(a, "parts"));
        state_groups_tree_free(t);
    } else {
        util_die("test_state_groups: unknown operation %s", op);
    }
    state_groups_builder_free(&b);
}

static void run_case(const SgCase *tc, StrBuf *sb)
{
    World w;
    PyJson *a = json_of(tc->args);
    const char *op = tc->op;
    SgActs all = {0};
    world_load(&w, tc->world);
    for (size_t i = 0; i < w.cd.actions.n; i++) VEC_PUSH(&all, &w.cd.actions.v[i]);
    if (!strcmp(op, "raw_label")) {
        char *r = state_groups_raw_label(&w.cd.actions.v[jint(jget(a, "act"))]);
        put_eq_q(sb, r);
        free(r);
    } else if (!strcmp(op, "group_sym")) {
        char *r = state_groups_group_sym(jint(jget(a, "group")));
        put_eq_q(sb, r);
        free(r);
    } else if (!strcmp(op, "state_text")) {
        char *r = state_groups_state_text(&w.cd.actions.v[jint(jget(a, "act"))], jstr(jget(a, "move_name")), jstr(jget(a, "phase")), jstr(jget(a, "via")));
        put_eq_q(sb, r);
        free(r);
    } else if (!strcmp(op, "group_actions")) {
        SgActionRows rows = state_groups_group_actions(all.v, all.n, pyjson_get_bool(jget(a, "cat")) ? w.cat : NULL,
                                                       pyjson_get_bool(jget(a, "links")) ? &w.links : NULL);
        for (size_t i = 0; i < rows.n; i++) dump_groups_put_row(sb, &rows.v[i], w.cd.actions.v);
        state_groups_rows_free(&rows);
    } else if (!strcmp(op, "shared_label")) {
        const PyJson *ref = jget(a, "ref");
        put_eq_q(sb, state_groups_shared_label(w.cat, jint(jat(ref, 0)), jint(jat(ref, 1))));
    } else if (!strcmp(op, "phase_of")) {
        char *r = state_groups_phase_of(jstr(jget(a, "fn")), move_at(&w, a));
        put_eq_q(sb, r);
        free(r);
    } else if (!strcmp(op, "funcs_of")) {
        const PyJson *ref = jget(a, "ref");
        StrList r = state_groups_funcs_of(move_at(&w, a), jint(jat(ref, 0)), jint(jat(ref, 1)), pyjson_get_bool(jget(a, "links")) ? &w.links : NULL);
        sb_puts(sb, "= ");
        put_names(sb, &r);
        sb_putc(sb, '\n');
        strlist_free(&r);
    } else if (!strcmp(op, "state_order")) {
        const PyJson *ref = jget(a, "ref");
        int64_t r[2];
        state_groups_state_order(move_at(&w, a), jint(jat(ref, 0)), jint(jat(ref, 1)), r);
        sb_printf(sb, "= %lld %lld\n", (long long)r[0], (long long)r[1]);
    } else if (!strcmp(op, "header_text")) {
        const PyJson *refs = jget(a, "refs");
        SgRefVec v = {0};
        char *r;
        for (size_t i = 0; i < pyjson_arr_len(refs); i++) {
            SgRef x = {jint(jat(jat(refs, i), 0)), jint(jat(jat(refs, i), 1))};
            VEC_PUSH(&v, x);
        }
        r = state_groups_header_text(move_at(&w, a), v.v, v.n);
        put_eq_q(sb, r);
        free(r);
        VEC_FREE(&v);
    } else if (!strcmp(op, "norm")) {
        char *r = state_groups_norm(jstr(jget(a, "text")));
        put_eq_q(sb, r);
        free(r);
    } else if (!strcmp(op, "common_name")) {
        const PyJson *ref = jget(a, "ref");
        put_eq_q(sb, state_groups_common_name(jint(jat(ref, 0)), jint(jat(ref, 1))));
    } else if (!strcmp(op, "anim_raw_name")) {
        char *r = state_groups_anim_raw_name(jint(jget(a, "group")), jint(jget(a, "anim")), jopt(jget(a, "seq")));
        put_eq_q(sb, r);
        free(r);
    } else if (!strcmp(op, "hit_raw_name")) {
        char *r = state_groups_hit_raw_name(jint(jget(a, "row")), jopt(jget(a, "name")));
        put_eq_q(sb, r);
        free(r);
    } else if (!strcmp(op, "editor_key")) {
        char *r = state_groups_editor_key(&w.moves.v[jint(jget(a, "em"))]);
        put_eq_q(sb, r);
        free(r);
    } else if (!strcmp(op, "model_actions")) {
        SgActs r = state_groups_model_actions(&w.cd);
        sb_puts(sb, "= [");
        for (size_t i = 0; i < r.n; i++) sb_printf(sb, "%s%lld", i ? " " : "", (long long)(r.v[i] - w.cd.actions.v));
        sb_puts(sb, "]\n");
        VEC_FREE(&r);
    } else if (!strcmp(op, "last_hit_row")) {
        sb_printf(sb, "= %lld\n", (long long)state_groups_last_hit_row(w.cd.hit_data.v, w.cd.hit_data.n));
    } else if (!strcmp(op, "same_table_as_lower")) {
        sb_printf(sb, "= %lld\n", (long long)state_groups_same_table_as_lower(&w.cd, jint(jget(a, "group"))));
    } else if (!strcmp(op, "ternary_links")) {
        SgLinks r = state_groups_ternary_links(test_root(), (int)w.cd.char_id, w.cat);
        for (size_t i = 0; i < r.n; i++) {
            sb_printf(sb, "link %lld,%lld ", (long long)r.v[i].group, (long long)r.v[i].anim);
            put_q(sb, r.v[i].key);
            sb_putc(sb, ' ');
            put_q(sb, r.v[i].func);
            sb_putc(sb, '\n');
        }
        state_groups_links_free(&r);
    } else if (!strcmp(op, "state_names")) {
        size_t n;
        const SgStateName *names = state_groups_state_names(&n);
        for (size_t i = 0; i < n; i++) {
            sb_printf(sb, "name %lld,%lld ", (long long)names[i].group, (long long)names[i].anim);
            put_q(sb, names[i].name);
            sb_puts(sb, " src=");
            put_q(sb, names[i].src);
            sb_puts(sb, " func=");
            put_q(sb, names[i].func);
            sb_puts(sb, " snippets=");
            put_names(sb, &names[i].snippets);
            sb_putc(sb, '\n');
        }
    } else {
        run_builder_case(&w, op, a, sb);
    }
    VEC_FREE(&all);
    world_free(&w);
    pyjson_free(a);
}

static void test_cases(void)
{
    size_t n = sizeof SG_CASES / sizeof SG_CASES[0];
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < n; i++) {
        const SgCase *tc = &SG_CASES[i];
        int before = test_failures;
        char *want = joined(tc->expected);
        sb_clear(&sb);
        run_case(tc, &sb);
        CHECK_STR_EQ(sb.s, want);
        free(want);
        if (test_failures != before) printf("  case %zu: %s (%s)\n", i, tc->label, tc->op);
    }
    sb_free(&sb);
    move_catalog_src_cache_clear();
}

/* ---- the tests of test_state_groups.py, on the real characters ---- */

enum { RYU = 0x00, MEGA_MAN = 0x1C, SENTINEL = 0x34 };

/* rows_for(cid): the rows, the links, the character data and the catalog. */
typedef struct {
    int cid;
    CharSourceData cd;
    McCatalog *cat;
    SgLinks links;
    SgActs acts;
    SgActionRows rows;
} Rows;

static void rows_load(Rows *r, int cid)
{
    char *lerr = NULL, *err = NULL, *odir = move_catalog_override_dir(test_root());
    McActions acts = {0};
    memset(r, 0, sizeof *r);
    r->cid = cid;
    if (!c_data_load_character(test_root(), cid, &r->cd, &lerr)) util_die("load_character(%02x): %s", (unsigned)cid, lerr ? lerr : "");
    for (size_t a = 0; a < r->cd.actions.n; a++) {
        McAction ma;
        ma.group = r->cd.actions.v[a].group;
        ma.anim = r->cd.actions.v[a].anim_idx;
        ma.seq_name = util_xstrdup(r->cd.actions.v[a].seq_name);
        ma.comment = util_xstrdup("");
        VEC_PUSH(&acts, ma);
        VEC_PUSH(&r->acts, &r->cd.actions.v[a]);
    }
    r->cat = move_catalog_build_catalog(test_root(), cid, &acts, true, NULL, odir, &err);
    if (!r->cat) util_die("build_catalog(%02x): %s", (unsigned)cid, err ? err : "");
    move_catalog_actions_free(&acts);
    free(odir);
    r->links = state_groups_ternary_links(test_root(), cid, r->cat);
    r->rows = state_groups_group_actions(r->acts.v, r->acts.n, r->cat, &r->links);
}

static void rows_free(Rows *r)
{
    state_groups_rows_free(&r->rows);
    VEC_FREE(&r->acts);
    state_groups_links_free(&r->links);
    move_catalog_catalog_free(r->cat);
    c_data_free(&r->cd);
}

/* blocks(rows): header text -> the state rows listed under it, in insertion order. */
typedef VEC(const SgActionRow *) RowPtrs;
typedef struct {
    const char *head;
    RowPtrs rows;
} Block;
typedef VEC(Block) Blocks;

static Blocks blocks_of(const SgActionRows *rows)
{
    Blocks out = {0};
    ptrdiff_t cur = -1;
    for (size_t i = 0; i < rows->n; i++) {
        const SgActionRow *r = &rows->v[i];
        if (!r->action) {
            cur = -1;
            for (size_t b = 0; b < out.n; b++)
                if (!strcmp(out.v[b].head, r->text)) cur = (ptrdiff_t)b;
            if (cur < 0) {
                Block nb;
                memset(&nb, 0, sizeof nb);
                nb.head = r->text;
                VEC_PUSH(&out, nb);
                cur = (ptrdiff_t)out.n - 1;
            }
        } else if (r->move_key[0] && cur >= 0) {
            VEC_PUSH(&out.v[cur].rows, r);
        } else {
            cur = -1;
        }
    }
    return out;
}

static void blocks_free(Blocks *b)
{
    for (size_t i = 0; i < b->n; i++) VEC_FREE(&b->v[i].rows);
    VEC_FREE(b);
}

/* block_named(rows, name): the one block whose header holds `name`, copied out (head and rows). */
static bool block_named(const Rows *r, const char *name, const char **head, RowPtrs *rows)
{
    Blocks bl = blocks_of(&r->rows);
    size_t found = 0, at = 0;
    for (size_t i = 0; i < bl.n; i++)
        if (strstr(bl.v[i].head, name)) {
            found++;
            at = i;
        }
    CHECK_INT_EQ(found, 1);
    memset(rows, 0, sizeof *rows);
    if (found == 1) {
        *head = bl.v[at].head;
        for (size_t i = 0; i < bl.v[at].rows.n; i++) VEC_PUSH(rows, bl.v[at].rows.v[i]);
    }
    blocks_free(&bl);
    if (found != 1) printf("  block_named(%02x, %s): %zu blocks\n", (unsigned)r->cid, name, found);
    return found == 1;
}

static bool is(const SgActionRow *r, int64_t g, int64_t a)
{
    return r->action->group == g && r->action->anim_idx == a;
}

/* by_ref[ref] of a block (the last row with it), or NULL. */
static const SgActionRow *row_of(const RowPtrs *rows, int64_t g, int64_t a)
{
    const SgActionRow *got = NULL;
    for (size_t i = 0; i < rows->n; i++)
        if (is(rows->v[i], g, a)) got = rows->v[i];
    return got;
}

/* refs(block).index(ref), or -1. */
static ptrdiff_t index_of(const RowPtrs *rows, int64_t g, int64_t a)
{
    for (size_t i = 0; i < rows->n; i++)
        if (is(rows->v[i], g, a)) return (ptrdiff_t)i;
    return -1;
}

static int ref_cmp(const void *x, const void *y)
{
    const SgRef *a = x, *b = y;
    if (a->group != b->group) return a->group < b->group ? -1 : 1;
    return a->anim < b->anim ? -1 : a->anim > b->anim;
}

/* sorted(refs(block)) as text "g,a g,a ...". */
static char *sorted_refs(const RowPtrs *rows)
{
    SgRefVec v = {0};
    StrBuf sb;
    for (size_t i = 0; i < rows->n; i++) {
        SgRef x = {rows->v[i]->action->group, rows->v[i]->action->anim_idx};
        VEC_PUSH(&v, x);
    }
    if (v.n) qsort(v.v, v.n, sizeof v.v[0], ref_cmp);
    sb_init(&sb);
    for (size_t i = 0; i < v.n; i++) sb_printf(&sb, "%s%lld,%lld", i ? " " : "", (long long)v.v[i].group, (long long)v.v[i].anim);
    VEC_FREE(&v);
    return sb.s;
}

static bool has_ref(const RowPtrs *rows, int64_t g, int64_t a)
{
    return index_of(rows, g, a) >= 0;
}

static void check_row(const SgActionRow *r, const char *via, const char *has, const char *lacks)
{
    CHECK(r != NULL);
    if (!r) return;
    CHECK_STR_EQ(r->via, via);
    if (has) CHECK(strstr(r->text, has) != NULL);
    if (lacks) CHECK(strstr(r->text, lacks) == NULL);
}

static Rows g_ryu, g_mm, g_sentinel;

/* GroupingInvariantTests */
static void test_every_state_is_one_row_and_headers_are_not_selectable(void)
{
    const Rows *all[2] = {&g_ryu, &g_mm};
    for (int c = 0; c < 2; c++) {
        const Rows *r = all[c];
        SgRefVec seen = {0}, want = {0};
        bool dup = false, same;
        for (size_t i = 0; i < r->rows.n; i++) {
            const SgActionRow *row = &r->rows.v[i];
            if (row->action) {
                SgRef x = {row->action->group, row->action->anim_idx};
                VEC_PUSH(&seen, x);
            } else {
                char *t = util_py_rstrip(row->text);
                size_t n = strlen(t);
                CHECK(!strncmp(row->text, "\xe2\x96\xbc ", 4));
                CHECK(n && t[n - 1] == ')');
                free(t);
            }
        }
        for (size_t i = 0; i < r->cd.actions.n; i++) {
            SgRef x = {r->cd.actions.v[i].group, r->cd.actions.v[i].anim_idx};
            VEC_PUSH(&want, x);
        }
        if (seen.n) qsort(seen.v, seen.n, sizeof seen.v[0], ref_cmp);
        if (want.n) qsort(want.v, want.n, sizeof want.v[0], ref_cmp);
        for (size_t i = 1; i < seen.n; i++) dup |= !ref_cmp(&seen.v[i - 1], &seen.v[i]);
        CHECK(!dup);
        same = seen.n == want.n;
        for (size_t i = 0; same && i < seen.n; i++) same = !ref_cmp(&seen.v[i], &want.v[i]);
        CHECK(same);
        VEC_FREE(&seen);
        VEC_FREE(&want);
    }
}

static void test_without_a_catalog_the_list_is_the_raw_one(void)
{
    SgActionRows rows = state_groups_group_actions(g_ryu.acts.v, g_ryu.acts.n, NULL, NULL);
    CHECK_INT_EQ(rows.n, g_ryu.cd.actions.n);
    for (size_t i = 0; i < rows.n && i < g_ryu.cd.actions.n; i++) CHECK_STR_EQ(rows.v[i].text, g_ryu.cd.actions.v[i].display_label);
    state_groups_rows_free(&rows);
}

/* RyuTests */
static void test_shinkuu_hadouken_is_one_block(void)
{
    const char *head = NULL;
    RowPtrs b;
    if (block_named(&g_ryu, "Shinkuu Hadouken  [236+PP]", &head, &b)) {
        char *s = sorted_refs(&b);
        CHECK(strstr(head, "Char_Super") != NULL);
        CHECK(strstr(head, "Char_Effect") != NULL);
        CHECK_STR_EQ(s, "22,4 22,5 23,0 23,2"); /* 22:6 and 22:7, the air beam, are the air row's (air_variant) */
        for (size_t i = 1; i < b.n; i++) CHECK(b.v[i - 1]->action->group <= b.v[i]->action->group);
        free(s);
    }
    VEC_FREE(&b);
}

static void test_the_beams_stance_ternary_is_decided_by_the_walk(void)
{
    const char *head = NULL;
    RowPtrs b;
    CHECK(!state_groups_links_get(&g_ryu.links, 22, 5));
    CHECK(!state_groups_links_get(&g_ryu.links, 22, 7));
    if (block_named(&g_ryu, "Shinkuu Hadouken  [236+PP]", &head, &b)) {
        check_row(row_of(&b, 22, 5), "walk", "via shinkuu_beam", "?:");
        check_row(row_of(&b, 22, 4), "walk", "via shinkuu_init", "?:");
    }
    VEC_FREE(&b);
    if (block_named(&g_ryu, "Shinkuu Hadouken (air)", &head, &b)) {
        check_row(row_of(&b, 22, 7), "walk", "via shinkuu_beam", "?:");
        check_row(row_of(&b, 22, 6), "walk", "via shinkuu_init", "?:");
    }
    VEC_FREE(&b);
}

static void test_effect_states_are_named_by_the_move_that_spawns_them(void)
{
    const char *head = NULL;
    RowPtrs b;
    if (block_named(&g_ryu, "Shinkuu Hadouken  [236+PP]", &head, &b)) {
        size_t n = 0;
        for (size_t i = 0; i < b.n; i++) {
            if (b.v[i]->action->group != 23) continue;
            n++;
            CHECK(strstr(b.v[i]->text, "[projectile/effect]") != NULL);
            CHECK(strstr(b.v[i]->text, "Shinkuu Hadouken") != NULL);
            CHECK(strstr(b.v[i]->text, "via pls00_01_init") != NULL);
        }
        CHECK_INT_EQ(n, 2);
    }
    VEC_FREE(&b);
}

static void test_hadouken_shot_belongs_to_the_ground_hadouken_only(void)
{
    const char *head = NULL;
    RowPtrs ground, air;
    bool g = block_named(&g_ryu, "Hadouken  [236+P]", &head, &ground), a = block_named(&g_ryu, "Air Hadouken", &head, &air);
    if (g) CHECK(has_ref(&ground, 21, 13));
    if (a) {
        char *s = sorted_refs(&air);
        CHECK(!has_ref(&air, 21, 13));
        CHECK_STR_EQ(s, "21,14 21,15");
        free(s);
    }
    VEC_FREE(&ground);
    VEC_FREE(&air);
}

static void test_unlinked_states_keep_their_raw_name(void)
{
    size_t n = 0;
    for (size_t i = 0; i < g_ryu.rows.n; i++) {
        const SgActionRow *r = &g_ryu.rows.v[i];
        char pre[32];
        if (!r->action || r->action->group != 25) continue;
        n++;
        CHECK_STR_EQ(r->move_key, "");
        CHECK_STR_EQ(r->via, "");
        snprintf(pre, sizeof pre, "[25:%02lld]", (long long)r->action->anim_idx);
        CHECK(!strncmp(r->text, pre, strlen(pre)));
    }
    CHECK(n > 0);
}

static void test_common_states_the_code_names_are_labelled_in_words(void)
{
    const char *t02 = NULL, *t04 = NULL;
    for (size_t i = 0; i < g_ryu.rows.n; i++) {
        const SgActionRow *r = &g_ryu.rows.v[i];
        if (r->action && is(r, 0, 2)) t02 = r->text;
        if (r->action && is(r, 0, 4)) t04 = r->text;
    }
    CHECK(t02 && t04);
    if (!t02 || !t04) return;
    CHECK(!strncmp(t02, "[00:02] Walk forward", strlen("[00:02] Walk forward")));
    CHECK(strstr(t02, "pl00_stand_02") != NULL);
    CHECK(strstr(t04, "Walk") == NULL);
}

static void test_shared_common_states_are_not_copied_into_a_move(void)
{
    for (size_t i = 0; i < g_ryu.rows.n; i++) {
        const SgActionRow *r = &g_ryu.rows.v[i];
        if (r->action && r->action->group < STATE_GROUPS_SHARED_BELOW) CHECK_STR_EQ(r->move_key, "");
    }
}

/* MegaManTests */
static void test_hyper_mega_man_lists_all_its_parts_together(void)
{
    static const int64_t want[][2] = {{22, 0}, {22, 3}, {22, 4}, {22, 5}, {22, 6}, {22, 1}, {23, 11}, {27, 43}};
    const char *head = NULL;
    RowPtrs b;
    if (block_named(&g_mm, "Hyper Mega Man  [236+PP]", &head, &b)) {
        for (size_t i = 0; i < sizeof want / sizeof want[0]; i++) CHECK(has_ref(&b, want[i][0], want[i][1]));
        CHECK(!state_groups_links_get(&g_mm.links, 22, 1));
        CHECK(!state_groups_links_get(&g_mm.links, 22, 2));
        CHECK(strstr(head, "Char_Super") != NULL);
        CHECK(strstr(head, "Char_Effect") != NULL);
        CHECK(strstr(head, "Group 27") != NULL);
    }
    VEC_FREE(&b);
    /* 22:2, the wait in the air, is the air row's (air_variant) */
    if (block_named(&g_mm, "Hyper Mega Man (air)", &head, &b)) CHECK(has_ref(&b, 22, 2));
    VEC_FREE(&b);
}

static void test_phases_are_named_and_walk_order_is_kept(void)
{
    const char *head = NULL;
    RowPtrs b;
    if (block_named(&g_mm, "Hyper Mega Man  [236+PP]", &head, &b)) {
        const SgActionRow *r0 = row_of(&b, 22, 0), *r3 = row_of(&b, 22, 3), *r4 = row_of(&b, 22, 4), *r5 = row_of(&b, 22, 5);
        CHECK(r0 && r3 && r4 && r5);
        if (r0 && r3 && r4 && r5) {
            CHECK(strstr(r0->text, "start-up") != NULL);
            CHECK(strstr(r3->text, "main start-up") != NULL);
            CHECK(strstr(r4->text, "main") != NULL);
            CHECK(strstr(r5->text, "end start-up") != NULL);
        }
        CHECK(index_of(&b, 22, 0) < index_of(&b, 22, 3));
        CHECK(index_of(&b, 22, 3) < index_of(&b, 22, 4));
        CHECK(index_of(&b, 22, 6) >= 0 && index_of(&b, 22, 6) < index_of(&b, 23, 11));
    }
    VEC_FREE(&b);
}

static void test_wait_states_are_linked_by_the_stance_walks(void)
{
    const char *head = NULL, *st1 = NULL, *st2 = NULL;
    RowPtrs b;
    const McMove *move = NULL;
    if (block_named(&g_mm, "Hyper Mega Man  [236+PP]", &head, &b)) {
        for (size_t i = 0; i < b.n; i++) {
            const SgActionRow *r = b.v[i];
            CHECK_STR_EQ(r->via, "walk");
            if (is(r, 22, 1) || is(r, 22, 2)) {
                CHECK(strstr(r->text, "via hyper_rock_wait") != NULL);
                CHECK(strstr(r->text, "?:") == NULL);
            }
        }
    }
    VEC_FREE(&b);
    for (size_t i = 0; i < g_mm.cat->moves.n; i++) {
        const McMove *mv = g_mm.cat->moves.v[i];
        if (strcmp(mv->key, "sp_hyper_rock") && strcmp(mv->key, "sp_hyper_rock_air")) continue;
        move = mv;
        for (size_t k = 0; k < mv->states.n; k++) {
            const McState *s = mv->states.v[k];
            if (s->group == 22 && s->anim == 1 && !strcmp(mv->key, "sp_hyper_rock")) st1 = s->stance;
            if (s->group == 22 && s->anim == 2 && !strcmp(mv->key, "sp_hyper_rock_air")) st2 = s->stance;
        }
    }
    CHECK(move != NULL);
    CHECK(st1 && st2);
    if (st1) CHECK_STR_EQ(st1, "ground");
    if (st2) CHECK_STR_EQ(st2, "air");
}

/* SentinelTests */
static void test_ternary_targets_are_marked_and_say_how_they_were_linked(void)
{
    const char *head = NULL;
    RowPtrs b;
    static const int64_t tern[2][2] = {{21, 1}, {21, 15}}, walk[2][2] = {{21, 0}, {21, 14}};
    for (int i = 0; i < 2; i++) {
        const SgLink *l = state_groups_links_get(&g_sentinel.links, tern[i][0], tern[i][1]);
        CHECK(l != NULL);
        if (!l) continue;
        CHECK_STR_EQ(l->key, "sp_rocket");
        CHECK_STR_EQ(l->func, "rocket_wait");
    }
    /* the ground row and its air row (air_variant) together: a state only the air command plays is the air row's */
    RowPtrs a = {0};
    bool g = block_named(&g_sentinel, "Special: Rocket Punch  [236+P]", &head, &b);
    bool ga = block_named(&g_sentinel, "Special: Rocket Punch (air)", &head, &a);
    if (g && ga) {
        for (int i = 0; i < 2; i++) {
            const SgActionRow *r = row_of(&b, tern[i][0], tern[i][1]);
            check_row(r ? r : row_of(&a, tern[i][0], tern[i][1]), "ternary", "via rocket_wait (either branch of a ?:)", NULL);
            r = row_of(&b, walk[i][0], walk[i][1]);
            check_row(r ? r : row_of(&a, walk[i][0], walk[i][1]), "walk", "via rocket_init", "?:");
        }
    }
    VEC_FREE(&b);
    VEC_FREE(&a);
}

static void test_the_neighbouring_move_is_not_mixed_in(void)
{
    const char *head = NULL;
    RowPtrs mm, drill;
    bool a = block_named(&g_mm, "Hyper Mega Man  [236+PP]", &head, &mm), d = block_named(&g_mm, "Rush Drill", &head, &drill);
    if (a && d) {
        for (size_t i = 0; i < mm.n; i++) CHECK(!has_ref(&drill, mm.v[i]->action->group, mm.v[i]->action->anim_idx));
        CHECK(has_ref(&drill, 22, 7));
    }
    VEC_FREE(&mm);
    VEC_FREE(&drill);
}

/* AliasGroupTests.test_alias_and_extra_groups_are_not_animations_of_their_own */
static void test_alias_and_extra_groups_are_not_animations_of_their_own(void)
{
    CharSourceData cd;
    char *lerr = NULL;
    SgActs kept;
    SgRefVec set = {0};
    if (!c_data_load_character(test_root(), 0x12, &cd, &lerr)) util_die("load_character(12): %s", lerr ? lerr : "");
    kept = state_groups_model_actions(&cd);
    for (size_t i = 0; i < kept.n; i++) {
        CHECK(kept.v[i]->group < STATE_GROUPS_ANIM_GROUPS);
        state_groups_refset_add(&set, kept.v[i]->group, kept.v[i]->anim_idx);
    }
    CHECK(set.n < cd.actions.n + 1);
    VEC_FREE(&set);
    VEC_FREE(&kept);
    c_data_free(&cd);
}

/* NameTableTests */

/* c_function_body(text, name) of the Python test. */
static char *c_function_body(const char *text, const char *name)
{
    PyRe *block = pyre_compile("/\\*.*?\\*/", PYRE_S, NULL), *line = pyre_compile("//[^\\n]*", 0, NULL), *def;
    char *t1 = pyre_sub(block, " ", text, 0), *t2 = pyre_sub(line, " ", t1, 0), *esc = pyre_escape(name), *body = NULL;
    StrBuf pat;
    PyReMatch *m;
    sb_init(&pat);
    sb_printf(&pat, "^[ \\t]*(?:static[ \\t]+)?[A-Za-z_][\\w \\t\\*]*?\\b%s[ \\t]*\\([^;{}]*\\)[ \\t]*\\n?[ \\t]*\\{", esc);
    def = pyre_compile(pat.s, PYRE_M, NULL);
    m = pyre_search(def, t2, 0, PYRE_END);
    if (m) {
        size_t end = (size_t)pyre_m_end(m, 0), i = end, len = strlen(t2);
        int depth = 1;
        while (depth && i < len) {
            depth += (t2[i] == '{') - (t2[i] == '}');
            i++;
        }
        if (!depth) {
            char *raw = util_xstrndup(t2 + end - 1, i - (end - 1));
            body = state_groups_norm(raw);
            free(raw);
        }
        pyre_match_free(m);
    }
    pyre_free(def);
    pyre_free(block);
    pyre_free(line);
    sb_free(&pat);
    free(esc);
    free(t1);
    free(t2);
    return body;
}

static void test_every_name_cites_its_code(void)
{
    size_t n;
    const SgStateName *names = state_groups_state_names(&n);
    StrMap cache = {0};
    for (size_t i = 0; i < n; i++) {
        SmapVal v;
        char *body;
        CHECK(names[i].snippets.n > 0);
        if (!smap_get(&cache, names[i].src, &v)) {
            char *path = util_path_join(test_root(), names[i].src);
            char *text = util_read_text(path);
            if (!text) util_die("test_state_groups: cannot read %s", path);
            free(path);
            v = smap_val_p(text);
            smap_set(&cache, names[i].src, v);
        }
        body = c_function_body(v.p, names[i].func);
        CHECK(body != NULL);
        for (size_t k = 0; body && k < names[i].snippets.n; k++) {
            bool ok = strstr(body, names[i].snippets.v[k]) != NULL;
            CHECK(ok);
            if (!ok) printf("  %lld,%lld %s: %s:%s no longer holds %s\n", (long long)names[i].group, (long long)names[i].anim, names[i].name,
                            names[i].src, names[i].func, names[i].snippets.v[k]);
        }
        free(body);
    }
    {
        size_t it = 0;
        const char *key;
        SmapVal v;
        while (smap_next(&cache, &it, &key, &v)) free(v.p);
    }
    smap_free(&cache);
}

static void test_names_are_unique(void)
{
    size_t n;
    const SgStateName *names = state_groups_state_names(&n);
    for (size_t i = 0; i < n; i++)
        for (size_t k = 0; k < i; k++) CHECK(strcmp(names[i].name, names[k].name) != 0);
}

/* The animation strip of a move entry holds its animation states and never an effect state. */
static void test_the_strip_holds_the_non_effect_animation_states_of_a_move(void)
{
    SgEntry move = {0}, other = {0};
    move.kind = "move";
    other.kind = "hit_effect";
    SgItem anim = {0}, eff = {0}, ver = {0};
    anim.kind = "anim";
    eff.kind = "anim";
    eff.effect = true;
    ver.kind = "ver";
    CHECK(state_groups_item_in_strip(&move, &anim));
    CHECK(!state_groups_item_in_strip(&move, &eff));
    CHECK(!state_groups_item_in_strip(&move, &ver));
    CHECK(!state_groups_item_in_strip(&other, &anim));
    CHECK(!state_groups_item_in_strip(NULL, &anim));
    CHECK(!state_groups_item_in_strip(&move, NULL));
}

/* An "anim" item of the entry, played by the routine `fn`. */
static SgItem *branch_anim(SgEntry *e, int64_t group, int64_t anim, const char *fn)
{
    StrList fns = {0};
    if (fn) strlist_push(&fns, fn);
    SgItem *it = state_groups_item_new("anim", group, anim, "state", "state", "code", &fns, false, "");
    strlist_free(&fns);
    VEC_PUSH(&e->items, it);
    return it;
}

/* A move whose code plays its two versions through `{ ill, jill }` (Morrigan's sp_illusion_jmp, the trailing comma
 * included): the entry is split into a Ground branch (ill's states, then the shared fin's) and an Air branch (jill's, then
 * fin's), each in play order; a move whose only air-only state is a common one (the jump fall 01:09) is not split. */
static void test_a_move_with_a_ground_and_an_air_routine_is_split_into_two_branches(void)
{
    const char *src = "void sp_ill( PLAYER_WORK *pl_w )\n{\n"
                      "\tstatic void ( *sp_ill_jmp[])( PLAYER_WORK *pl_w ) = {\n\t\till, jill,\n\t};\n"
                      "\tsp_ill_jmp[pl_w->type]( pl_w ) ;\n}\n"
                      "static void ill( PLAYER_WORK *pl_w )\n{\n\tpl_char_set( pl_w, Char_Super, 5 ) ;\n"
                      "\tpl_char_set( pl_w, Char_Super, 6 ) ;\n\tfin( pl_w ) ;\n}\n"
                      "static void jill( PLAYER_WORK *pl_w )\n{\n\tpl_char_set( pl_w, Char_Super, 14 ) ;\n\tfin( pl_w ) ;\n}\n"
                      "static void fin( PLAYER_WORK *pl_w )\n{\n\tpl_char_set( pl_w, Char_Super, 19 ) ;\n}\n";
    StrMap funcs = csrc_parse_functions(src);
    McCatalog *cat = move_catalog_catalog_new(3);
    McMove *m = move_catalog_move_new("sp_ill", "Illusion");
    const char *seen[] = {"sp_ill", "ill", "jill", "fin"};
    for (size_t i = 0; i < 4; i++) strlist_push(&m->funcs_seen, seen[i]);
    VEC_PUSH(&cat->moves, m);
    McMove *drain = move_catalog_move_new("sp_drain", "Drain");
    McState *fall = move_catalog_state_new(1, 9), *rush = move_catalog_state_new(21, 23);
    free(fall->stance);
    fall->stance = util_xstrdup("air");
    free(rush->stance);
    rush->stance = util_xstrdup("ground");
    VEC_PUSH(&drain->states, fall);
    VEC_PUSH(&drain->states, rush);
    VEC_PUSH(&cat->moves, drain);

    SgArms arms = state_groups_move_arms(m, &funcs);
    CHECK_INT_EQ(arms.roots.n, 2);
    if (arms.roots.n == 2) {
        CHECK_STR_EQ(arms.roots.v[0], "ill");
        CHECK_STR_EQ(arms.roots.v[1], "jill");
    }
    StrList air = {0};
    strlist_push(&air, "jill");
    SgRefVec air_states = state_groups_routine_states(&air, &funcs);
    CHECK(air_states.n == 1 && air_states.v[0].group == 22 && air_states.v[0].anim == 14);
    VEC_FREE(&air_states);
    strlist_free(&air);

    SgTree *t = util_xcalloc(1, sizeof *t);
    SgFolder *f = state_groups_folder_new("Hypers");
    VEC_PUSH(&t->folders, f);
    SgEntry *e = state_groups_entry_new("sp_ill@", "Illusion", "move", "", "");
    VEC_PUSH(&f->entries, e);
    /* the entry lists them in another order than the routines play them */
    SgItem *s19 = branch_anim(e, 22, 19, "fin"), *s14 = branch_anim(e, 22, 14, "jill"), *s5 = branch_anim(e, 22, 5, "ill");
    SgItem *s6 = branch_anim(e, 22, 6, "ill");
    SgEntry *d = state_groups_entry_new("sp_drain@", "Drain", "move", "", "");
    VEC_PUSH(&f->entries, d);
    branch_anim(d, 21, 23, NULL);
    branch_anim(d, 1, 9, NULL);
    state_groups_arms_free(&arms);

    state_groups_split_branches(t, cat, &funcs);
    CHECK(state_groups_entry_split(e));
    CHECK(!state_groups_entry_split(d));
    const SgItem *g = state_groups_entry_branch(e, SG_BRANCH_GROUND), *a = state_groups_entry_branch(e, SG_BRANCH_AIR);
    CHECK(g && a);
    if (g && a) {
        CHECK_STR_EQ(g->kind, "branch");
        CHECK_STR_EQ(g->key, "ground");
        CHECK_STR_EQ(a->key, "air");
        CHECK(g->n_members == 3 && g->members[0] == s5 && g->members[1] == s6 && g->members[2] == s19);
        CHECK(a->n_members == 2 && a->members[0] == s14 && a->members[1] == s19);
    }
    CHECK_INT_EQ(s5->branch, SG_BRANCH_GROUND);
    CHECK_INT_EQ(s14->branch, SG_BRANCH_AIR);
    CHECK_INT_EQ(s19->branch, SG_BRANCH_GROUND | SG_BRANCH_AIR);
    SgItemPtrs strip = state_groups_strip_items(e, SG_BRANCH_AIR);
    CHECK(strip.n == 2 && strip.v[0] == s14);
    VEC_FREE(&strip);
    strip = state_groups_strip_items(e, 0); /* 0 is the Ground branch */
    CHECK(strip.n == 3 && strip.v[0] == s5);
    VEC_FREE(&strip);
    strip = state_groups_strip_items(d, SG_BRANCH_AIR); /* not split: the whole strip, in entry order */
    CHECK_INT_EQ(strip.n, 2);
    VEC_FREE(&strip);
    /* a second pass leaves a split entry as it is */
    size_t n_items = e->items.n;
    state_groups_split_branches(t, cat, &funcs);
    CHECK_INT_EQ(e->items.n, n_items);

    state_groups_tree_free(t);
    move_catalog_catalog_free(cat);
    csrc_funcs_free(&funcs);
}

void suite_state_groups(void);
void suite_state_groups(void)
{
    test_the_strip_holds_the_non_effect_animation_states_of_a_move();
    test_a_move_with_a_ground_and_an_air_routine_is_split_into_two_branches();
    test_cases();
    rows_load(&g_ryu, RYU);
    rows_load(&g_mm, MEGA_MAN);
    rows_load(&g_sentinel, SENTINEL);
    test_every_state_is_one_row_and_headers_are_not_selectable();
    test_without_a_catalog_the_list_is_the_raw_one();
    test_shinkuu_hadouken_is_one_block();
    test_the_beams_stance_ternary_is_decided_by_the_walk();
    test_effect_states_are_named_by_the_move_that_spawns_them();
    test_hadouken_shot_belongs_to_the_ground_hadouken_only();
    test_unlinked_states_keep_their_raw_name();
    test_common_states_the_code_names_are_labelled_in_words();
    test_shared_common_states_are_not_copied_into_a_move();
    test_hyper_mega_man_lists_all_its_parts_together();
    test_phases_are_named_and_walk_order_is_kept();
    test_wait_states_are_linked_by_the_stance_walks();
    test_ternary_targets_are_marked_and_say_how_they_were_linked();
    test_the_neighbouring_move_is_not_mixed_in();
    test_alias_and_extra_groups_are_not_animations_of_their_own();
    test_every_name_cites_its_code();
    test_names_are_unique();
    rows_free(&g_ryu);
    rows_free(&g_mm);
    rows_free(&g_sentinel);
    move_catalog_src_cache_clear();
}
