/* state_groups_build.c: `_Builder` and `build_move_tree` of state_groups.py. See state_groups.h. */
#include "state_groups.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pyre.h"

#define ANGLE "\xe2\x80\xba" /* U+203A */

static int folder_index(const char *name)
{
    for (int i = 0; i < STATE_GROUPS_N_FOLDERS; i++)
        if (!strcmp(state_groups_folder_names[i], name)) return i;
    util_die("state_groups: no folder %s", name);
    return -1;
}

static SgFolder *bf(const SgBuilder *b, const char *name)
{
    return b->folders[folder_index(name)];
}

static bool same_opt(const char *a, const char *b)
{
    if (!a || !b) return a == b;
    return !strcmp(a, b);
}

/* The sort key (i.kind == "hit", i.effect) of an entry's items. */
static int item_hit_effect_cmp(const void *pa, const void *pb, void *ctx)
{
    const SgItem *a = pa, *b = pb;
    int ka = !strcmp(a->kind, "hit") * 2 + a->effect, kb = !strcmp(b->kind, "hit") * 2 + b->effect;
    (void)ctx;
    return ka < kb ? -1 : ka > kb ? 1 : 0;
}

static void sort_items(SgEntry *e)
{
    state_groups_stable_sort((void **)e->items.v, e->items.n, item_hit_effect_cmp, NULL);
}

void state_groups_chains_free(SgChains *c)
{
    for (size_t i = 0; i < c->n; i++) VEC_FREE(&c->v[i].refs);
    VEC_FREE(c);
}

void state_groups_throw_kinds_free(SgThrowKinds *k)
{
    for (size_t i = 0; i < k->n; i++) {
        free(k->v[i].input);
        free(k->v[i].kind);
    }
    VEC_FREE(k);
}

static const SgChain *chain_get(const SgChains *c, int64_t group, int64_t anim)
{
    for (size_t i = 0; c && i < c->n; i++)
        if (c->v[i].group == group && c->v[i].anim == anim) return &c->v[i];
    return NULL;
}

static const char *throw_kind_get(const SgThrowKinds *k, const char *input)
{
    for (size_t i = 0; k && i < k->n; i++)
        if (!strcmp(k->v[i].input, input)) return k->v[i].kind;
    return NULL;
}

/* ---- the builder ---- */

void state_groups_builder_init(SgBuilder *b, const CharSourceData *cd, const McCatalog *cat, const SgEditorMove *moves, size_t nmoves,
                               const SgLinks *links, const ThrowSpec *throws, size_t nthrows, const SgThrowKinds *throw_kinds,
                               const SgChains *chains)
{
    memset(b, 0, sizeof *b);
    b->chains = chains;
    b->throws = throws;
    b->nthrows = nthrows;
    b->throw_kinds = throw_kinds;
    b->cd = cd;
    b->cat = cat;
    b->moves = moves;
    b->nmoves = nmoves;
    b->links = links;
    b->acts = state_groups_model_actions(cd);
    state_groups_refindex_build(&b->by_ref, b->acts.v, b->acts.n);
    b->n_rows = state_groups_last_hit_row(cd->hit_data.v, cd->hit_data.n);
    for (int i = 0; i < STATE_GROUPS_N_FOLDERS; i++) b->folders[i] = state_groups_folder_new(state_groups_folder_names[i]);
}

void state_groups_builder_free(SgBuilder *b)
{
    strlist_free(&b->grab_owned);
    move_catalog_keyint_free(&b->throw_rank);
    VEC_FREE(&b->acts);
    VEC_FREE(&b->by_ref);
    for (int i = 0; i < STATE_GROUPS_N_FOLDERS; i++) state_groups_folder_free(b->folders[i]);
    VEC_FREE(&b->claimed_anims);
    VEC_FREE(&b->claimed_rows);
    memset(b, 0, sizeof *b);
}

const ActionEntry *state_groups_builder_by_ref(const SgBuilder *b, int64_t group, int64_t anim)
{
    int64_t i = state_groups_refindex_find(&b->by_ref, group, anim);
    return i < 0 ? NULL : b->acts.v[i];
}

/* -- items -- */

SgItem *state_groups_builder_anim_item(const SgBuilder *b, int64_t group, int64_t anim, const char *via, const char *label,
                                       const StrList *funcs, bool effect, const char *note)
{
    const ActionEntry *act = state_groups_builder_by_ref(b, group, anim);
    const char *name;
    char *raw;
    SgItem *it;
    if (!act) return NULL;
    raw = state_groups_anim_raw_name(group, anim, act->seq_name);
    if (!label || (group < STATE_GROUPS_SHARED_BELOW && !effect)) label = "";
    name = state_groups_common_name(group, anim);
    if (!name[0]) name = label[0] ? label : raw;
    it = state_groups_item_new("anim", group, anim, name, raw, via, funcs, effect, note);
    free(raw);
    return it;
}

SgItem *state_groups_builder_hit_item(const SgBuilder *b, int64_t row, const char *via, const char *label, const char *note)
{
    char *raw;
    StrBuf name;
    SgItem *it;
    if (!(0 <= row && row < b->n_rows)) return NULL;
    raw = state_groups_hit_raw_name(row, c_data_intstr_get(&b->cd->atck_names, row));
    sb_init(&name);
    sb_printf(&name, "Hit row %lld", (long long)row);
    if (label && label[0]) sb_printf(&name, ": %s", label);
    it = state_groups_item_new("hit", row, 0, name.s, raw, via, NULL, false, note);
    sb_free(&name);
    free(raw);
    return it;
}

void state_groups_builder_add(SgBuilder *b, SgEntry *e, SgItem *item)
{
    if (!item) return;
    for (size_t i = 0; i < e->items.n; i++)
        if (!strcmp(e->items.v[i]->kind, item->kind) && e->items.v[i]->ref[0] == item->ref[0] && e->items.v[i]->ref[1] == item->ref[1]) {
            state_groups_item_free(item);
            return;
        }
    VEC_PUSH(&e->items, item);
    if (!strcmp(item->kind, "anim")) state_groups_refset_add(&b->claimed_anims, item->ref[0], item->ref[1]);
    else state_groups_intset_add(&b->claimed_rows, item->ref[0]);
}

/* -- moves -- */

SgEntry *state_groups_builder_editor_entry(SgBuilder *b, const SgEditorMove *em)
{
    char *key = state_groups_editor_key(em);
    SgEntry *e = state_groups_entry_new(key, em->label, "move", em->input, "");
    free(key);
    for (size_t i = 0; i < em->states.n; i++) {
        const SgEmState *s = &em->states.v[i];
        const SgChain *c;
        if (s->effect) continue;
        state_groups_builder_add(b, e, state_groups_builder_anim_item(b, s->group, s->anim, "movelist", "", NULL, false, ""));
        c = chain_get(b->chains, s->group, s->anim);
        for (size_t k = 0; c && k < c->refs.n; k++)
            state_groups_builder_add(b, e, state_groups_builder_anim_item(b, c->refs.v[k].group, c->refs.v[k].anim, "chain", "", NULL, false, ""));
    }
    for (size_t i = 0; i < em->states.n; i++) {
        const SgEmState *s = &em->states.v[i];
        if (!s->effect) continue;
        state_groups_builder_add(b, e, state_groups_builder_anim_item(b, s->group, s->anim, "movelist", "", NULL, true, ""));
    }
    if (em->has_atck_no) state_groups_builder_add(b, e, state_groups_builder_hit_item(b, em->atck_no, "movelist", "", ""));
    return e;
}

static bool strlists_meet(const StrList *a, const StrList *b)
{
    for (size_t i = 0; i < a->n; i++)
        if (move_catalog_strset_has(b, a->v[i])) return true;
    return false;
}

SgEntry *state_groups_builder_catalog_entry(SgBuilder *b, const McMove *m)
{
    StrBuf key, name;
    SgEntry *e;
    const McState **st;
    sb_init(&key);
    sb_init(&name);
    sb_printf(&key, "%s@%s", m->key, m->form ? m->form : "");
    sb_printf(&name, "%s", m->name);
    if (m->form && m->form[0]) sb_printf(&name, " [%s]", m->form_label[0] ? m->form_label : m->form);
    e = state_groups_entry_new(key.s, name.s, "move", m->command, "");
    sb_free(&key);
    sb_free(&name);
    /* the states sorted by effect, stably */
    st = util_xcalloc(m->states.n ? m->states.n : 1, sizeof *st);
    {
        size_t k = 0;
        for (int pass = 0; pass < 2; pass++)
            for (size_t i = 0; i < m->states.n; i++)
                if ((m->states.v[i]->effect ? 1 : 0) == pass) st[k++] = m->states.v[i];
    }
    for (size_t i = 0; i < m->states.n; i++)
        state_groups_builder_add(b, e, state_groups_builder_anim_item(b, st[i]->group, st[i]->anim, "walk", st[i]->label, &st[i]->funcs,
                                                                      st[i]->effect, ""));
    free(st);
    for (size_t i = 0; b->links && i < b->links->n; i++) {
        const SgLink *l = &b->links->v[i];
        bool own = false;
        if (strcmp(l->key, m->key)) continue;
        for (size_t k = 0; k < m->states.n && !own; k++) own = m->states.v[k]->group == l->group && m->states.v[k]->anim == l->anim;
        if (!own) {
            StrBuf lbl;
            char *ph = move_catalog_phase_label(l->func, m->key, "");
            StrList funcs = {0};
            sb_init(&lbl);
            sb_printf(&lbl, "%s: %s", m->name, ph);
            strlist_push(&funcs, l->func);
            state_groups_builder_add(b, e, state_groups_builder_anim_item(b, l->group, l->anim, "ternary", lbl.s, &funcs, false, ""));
            strlist_free(&funcs);
            sb_free(&lbl);
            free(ph);
        }
    }
    for (size_t i = 0; i < m->hits.n; i++) {
        const McHit *h = m->hits.v[i];
        state_groups_builder_add(b, e, state_groups_builder_hit_item(b, h->atck_no, "catalog", h->label, h->effect ? "projectile / effect" : ""));
    }
    for (size_t i = 0; i < b->nmoves; i++) {
        const SgEditorMove *em = &b->moves[i];
        if (!strcmp(em->catalog_key, m->key) && (!strcmp(em->category, "Specials") || !strcmp(em->category, "Hypers")) &&
            same_opt(em->form, m->form) && em->has_atck_no)
            state_groups_builder_add(b, e, state_groups_builder_hit_item(b, em->atck_no, "movelist", "", ""));
    }
    for (size_t i = 0; i < b->nthrows; i++) { /* a special or hyper that grabs: its throw's states belong to it (rule 3) */
        const ThrowSpec *sp = &b->throws[i];
        if (!sp->setters.n || !strlists_meet(&sp->setters, &m->funcs_seen)) continue;
        for (size_t k = 0; k < sp->setters.n; k++)
            if (move_catalog_strset_has(&m->funcs_seen, sp->setters.v[k])) move_catalog_strset_add(&b->grab_owned, sp->setters.v[k]);
        for (size_t k = 0; k < sp->states.n; k++)
            state_groups_builder_add(b, e, state_groups_builder_anim_item(b, sp->states.v[k].group, sp->states.v[k].anim, "throw", "", NULL, false, ""));
        for (size_t k = 0; k < sp->atck_nos.n; k++)
            state_groups_builder_add(b, e, state_groups_builder_hit_item(b, sp->atck_nos.v[k], "throw", "", ""));
    }
    sort_items(e);
    bool grouped = false, distinct = false;
    for (size_t i = 0; i < b->nmoves; i++) {
        const SgEditorMove *em = &b->moves[i];
        if (strcmp(em->category, "Hypers") || strcmp(em->catalog_key, m->key) ||
            !same_opt(em->form, m->form)) continue;
        if (em->grouped_hyper) grouped = true;
        else distinct = true;
    }
    if (m->versions.n > 1 && !(grouped && !distinct)) {
        SgItemPtrs vers = {0};
        for (size_t n = 0; n < m->versions.n; n++) {
            const McVersion *v = &m->versions.v[n];
            StrBuf raw;
            SgItem *it;
            if (!strcmp(v->key, "*")) continue;
            sb_init(&raw);
            sb_printf(&raw, "version %s", v->key);
            it = state_groups_item_new("ver", (int64_t)n, 0, v->label, raw.s, "catalog", NULL, false, "");
            free(it->key);
            it->key = util_xstrdup(v->key);
            sb_free(&raw);
            VEC_PUSH(&vers, it);
        }
        for (size_t i = 0; i < e->items.n; i++) VEC_PUSH(&vers, e->items.v[i]);
        VEC_FREE(&e->items);
        e->items = vers;
    }
    return e;
}

/* -- throws -- */

static bool code_word(const char *w)
{
    static const char *const words[] = {"move", "hold", "set", "catch", "throw", "start", "end", "init", "wait", "main", "sub", "ck", "chk"};
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++)
        if (!strcmp(words[i], w)) return true;
    return false;
}

static char *ascii_lower(const char *s)
{
    char *o = util_xstrdup(s);
    for (char *p = o; *p; p++) *p = (char)tolower((unsigned char)*p);
    return o;
}

char *state_groups_builder_setter_throw_name(const SgBuilder *b, const char *func)
{
    PyReSplit parts = pyre_split(pyre_cached("[_\\d]+", 0), func, 0);
    StrList words = {0};
    StrBuf sb;
    for (size_t i = 0; i < parts.n; i++)
        if (parts.v[i] && parts.v[i][0] && !code_word(parts.v[i])) strlist_push(&words, parts.v[i]);
    pyre_split_free(&parts);
    for (size_t i = 0; words.n && i < b->cat->moves.n; i++) {
        const McMove *m = b->cat->moves.v[i];
        char *lname;
        PyReFindall toks;
        bool hit = false;
        if (!strcmp(m->key, STATE_GROUPS_UNASSIGNED_KEY)) continue;
        lname = ascii_lower(m->name);
        toks = pyre_findall(pyre_cached("[a-z]+", 0), lname, 0, strlen(lname));
        for (size_t w = 0; w < words.n && !hit; w++) {
            char *lw = ascii_lower(words.v[w]);
            for (size_t t = 0; t < toks.n && !hit; t++) hit = !strcmp(toks.v[t], lw);
            free(lw);
        }
        pyre_findall_free(&toks);
        free(lname);
        if (hit) {
            char *base = pyre_sub(pyre_cached("\\s*\\(.*\\)$", 0), "", m->name, 0);
            sb_init(&sb);
            sb_printf(&sb, "%s Throw", base);
            free(base);
            strlist_free(&words);
            return sb_take(&sb);
        }
    }
    sb_init(&sb);
    for (size_t w = 0; w < words.n; w++) {
        const char *p = words.v[w];
        if (w) sb_putc(&sb, ' ');
        sb_putc(&sb, (char)toupper((unsigned char)p[0]));
        for (p++; *p; p++) sb_putc(&sb, (char)tolower((unsigned char)*p));
    }
    sb_printf(&sb, words.n ? " Throw" : "Throw");
    strlist_free(&words);
    return sb_take(&sb);
}

static int throw_order(const char *kind)
{
    if (!strcmp(kind, "ground")) return 0;
    if (!strcmp(kind, "crouch")) return 1;
    if (!strcmp(kind, "air")) return 2;
    return 3;
}

/* A throw made for (kind, buttons, states), for a later spec with the same three. */
typedef struct {
    const char *kind;
    const char *btn[2];
    size_t nbtn;
    const ThrowSpec *sp;
    SgEntry *e;
} Made;

static bool same_states(const ThrowSpec *a, const ThrowSpec *b)
{
    if (a->states.n != b->states.n) return false;
    for (size_t i = 0; i < a->states.n; i++)
        if (a->states.v[i].group != b->states.v[i].group || a->states.v[i].anim != b->states.v[i].anim) return false;
    return true;
}

void state_groups_builder_throw_entries(SgBuilder *b)
{
    SgFolder *throws = bf(b, "Throws");
    StrMap free_entries = {0};
    VEC(Made) made = {0};
    for (size_t i = 0; i < throws->entries.n; i++) smap_set(&free_entries, throws->entries.v[i]->key, smap_val_p(throws->entries.v[i]));
    for (size_t s = 0; s < b->nthrows; s++) {
        const ThrowSpec *sp = &b->throws[s];
        const char *kinds[3];
        size_t nk = throw_states_stances(sp, kinds);
        if (nk == 0 && sp->command && sp->command[0]) kinds[nk++] = "command";
        for (size_t k = 0; k < nk; k++) {
            const char *kind = kinds[k];
            SgEntry *e = state_groups_builder_throw_row(b, sp, kind, &free_entries);
            Made tw;
            Made *twin = NULL;
            int64_t rank, cur;
            memset(&tw, 0, sizeof tw);
            tw.kind = kind;
            tw.nbtn = throw_states_buttons(sp, kind, tw.btn);
            tw.sp = sp;
            for (size_t i = 0; i < made.n; i++) {
                Made *x = &made.v[i];
                bool same = !strcmp(x->kind, kind) && x->nbtn == tw.nbtn && same_states(x->sp, sp);
                for (size_t j = 0; same && j < tw.nbtn; j++) same = !strcmp(x->btn[j], tw.btn[j]);
                if (same) twin = x; /* made[twin] = e overwrites: the last one is the value */
            }
            if (!e && strcmp(kind, "command") && sp->states.n && twin) {
                e = twin->e;
            } else if (!e) {
                e = state_groups_new_throw(sp, kind);
                tw.e = e;
                if (twin) *twin = tw;
                else VEC_PUSH(&made, tw);
                VEC_PUSH(&throws->entries, e);
            } else {
                smap_del(&free_entries, e->key);
            }
            for (size_t i = 0; i < sp->states.n; i++)
                state_groups_builder_add(b, e, state_groups_builder_anim_item(b, sp->states.v[i].group, sp->states.v[i].anim, "throw", "", NULL, false, ""));
            for (size_t i = 0; i < sp->atck_nos.n; i++)
                state_groups_builder_add(b, e, state_groups_builder_hit_item(b, sp->atck_nos.v[i], "throw", "", ""));
            rank = throw_order(kind) * 100 + sp->catch_no;
            if (!move_catalog_keyint_get(&b->throw_rank, e->key, &cur)) cur = 1000000;
            move_catalog_keyint_set(&b->throw_rank, e->key, cur < rank ? cur : rank);
        }
    }
    VEC_FREE(&made);
    smap_free(&free_entries);
}

SgEntry *state_groups_builder_throw_row(const SgBuilder *b, const ThrowSpec *sp, const char *kind, const StrMap *free_entries)
{
    size_t it = 0;
    const char *key;
    SmapVal val;
    if (!strcmp(kind, "ground")) return NULL; /* the universal 4/6+HP and 4/6+HK are not on the movelist */
    while (smap_next(free_entries, &it, &key, &val)) {
        SgEntry *e = val.p;
        if (!strcmp(kind, "command")) {
            if (!strcmp(e->input, sp->command ? sp->command : "")) return e;
        } else {
            const char *tk = throw_kind_get(b->throw_kinds, e->input);
            if (tk && !strcmp(tk, kind)) {
                /* set(sp.buttons(kind)) & set(e.input.split("+")[-1].split("/")) */
                const char *btn[2], *last = strrchr(e->input, '+');
                size_t nb = throw_states_buttons(sp, kind, btn);
                last = last ? last + 1 : e->input;
                for (size_t j = 0; j < nb; j++) {
                    size_t len = strlen(btn[j]);
                    for (const char *p = last;;) {
                        const char *q = strchr(p, '/');
                        size_t plen = q ? (size_t)(q - p) : strlen(p);
                        if (plen == len && !strncmp(p, btn[j], len)) return e;
                        if (!q) break;
                        p = q + 1;
                    }
                }
            }
        }
    }
    return NULL;
}

SgEntry *state_groups_new_throw(const ThrowSpec *sp, const char *kind)
{
    StrBuf key, name, input, btn;
    SgEntry *e;
    const char *b[2];
    size_t nb = 0;
    sb_init(&key);
    sb_init(&name);
    sb_init(&input);
    sb_init(&btn);
    if (strcmp(kind, "command")) nb = throw_states_buttons(sp, kind, b);
    for (size_t i = 0; i < nb; i++) sb_printf(&btn, "%s%s", i ? "/" : "", b[i]);
    sb_printf(&key, "throw:%lld:%s", (long long)sp->catch_no, kind);
    if (!strcmp(kind, "ground")) {
        sb_printf(&name, "Ground Throw (%s)", btn.s);
        sb_printf(&input, "4/6+%s", btn.s);
    } else if (!strcmp(kind, "crouch")) {
        sb_printf(&name, "Crouching Throw (%s)", btn.s);
        sb_printf(&input, "crouching %s", btn.s);
    } else if (!strcmp(kind, "air")) {
        sb_printf(&name, "Air Throw (%s)", btn.s);
        sb_printf(&input, "jumping %s", btn.s);
    } else {
        sb_printf(&name, "Command Throw");
        sb_printf(&input, "%s", sp->command ? sp->command : "");
    }
    e = state_groups_entry_new(key.s, name.s, "move", input.s, "");
    sb_free(&key);
    sb_free(&name);
    sb_free(&input);
    sb_free(&btn);
    return e;
}

/* -- build -- */

typedef struct {
    char *key;
    SgEntryPtrs entries;
    bool popped;
} Followups;

typedef struct {
    const char *folder, *name;
    SgEntry *e;
} Home;
typedef VEC(Home) HomeVec;

static SgEntry *home(HomeVec *homes, const char *folder, const char *name, const char *kind, const char *raw)
{
    Home h;
    for (size_t i = 0; i < homes->n; i++)
        if (!strcmp(homes->v[i].folder, folder) && !strcmp(homes->v[i].name, name)) return homes->v[i].e;
    StrBuf key;
    sb_init(&key);
    sb_printf(&key, "%s:%s", folder, name);
    h.folder = folder;
    h.name = name;
    h.e = state_groups_entry_new(key.s, name, kind, "", raw);
    sb_free(&key);
    VEC_PUSH(homes, h);
    return h.e;
}

static char *group_raw(int64_t g)
{
    StrBuf sb;
    char *sym = state_groups_group_sym(g);
    sb_init(&sb);
    sb_printf(&sb, "%s (group %lld)", sym, (long long)g);
    free(sym);
    return sb_take(&sb);
}

static void add_throw_items(SgBuilder *b, SgEntry *e, const ThrowSpec *sp)
{
    for (size_t i = 0; i < sp->states.n; i++)
        state_groups_builder_add(b, e, state_groups_builder_anim_item(b, sp->states.v[i].group, sp->states.v[i].anim, "throw", "", NULL, false, ""));
    for (size_t i = 0; i < sp->atck_nos.n; i++) state_groups_builder_add(b, e, state_groups_builder_hit_item(b, sp->atck_nos.v[i], "throw", "", ""));
}

/* Strike calls dispatch through a runtime type table in shl38_00.c. The
 * catalog walk cannot infer the helper states from the caller's pose. */
static void commando_helper(SgBuilder *b, const SgEditorMove *em, const char *input,
                            const char *name, int hit, const SgRef *refs, size_t count)
{
    SgEditorMove variant = *em;
    variant.input = (char *)input;
    variant.label = (char *)name;
    variant.has_atck_no = false;
    SgEntry *e = state_groups_builder_editor_entry(b, &variant);
    for (size_t i = 0; i < count; i++)
        state_groups_builder_add(b, e, state_groups_builder_anim_item(b, refs[i].group, refs[i].anim,
                                 "shl38_00", "", NULL, true, ""));
    state_groups_builder_add(b, e, state_groups_builder_hit_item(b, hit, "shl38_00", "", ""));
    if (hit == 0x59)
        state_groups_builder_add(b, e, state_groups_builder_hit_item(b, 0x5a, "shl38_00", "Explosion", ""));
    VEC_PUSH(&bf(b, "Specials")->entries, e);
}

static bool commando_strike(SgBuilder *b, const SgEditorMove *em)
{
    static const SgRef missile[] = {{21,24},{21,25},{21,26},{21,27},{21,30},{21,28},{21,29},{21,19}};
    static const SgRef sho[] = {{20,3},{20,8},{25,8},{25,10},{25,4},{25,9}}; /* jump in, throw, shuriken, its wave, stuck, explosion */
    static const SgRef genity[] = {{20,28},{20,9}}; /* the spin, leaving */
    static const SgRef flame[] = {{20,15},{20,17},{20,20},{20,30},{20,21}};
    bool air = !strcmp(em->catalog_key, "sp_strike_air");
    if (!air && strcmp(em->catalog_key, "sp_strike")) return false;
    const char *cmd = air && !strncmp(em->input, "air ", 4) ? em->input + 4 : em->input;
    if (!strcmp(cmd, "22+K"))
        commando_helper(b, em, em->input, em->label, 0x44, missile, sizeof missile / sizeof *missile);
    else if (!strcmp(cmd, "22+P")) {
        commando_helper(b, em, air ? "air 22+LP" : "22+LP", "Captain Squad: Sho (Shurikens)", 0x59, sho, sizeof sho / sizeof *sho);
        commando_helper(b, em, air ? "air 22+HP" : "22+HP", "Captain Squad: Genity (Rising Arc)", 0x5b, genity, sizeof genity / sizeof *genity);
    } else if (!strcmp(cmd, "22+LP+HP"))
        commando_helper(b, em, em->input, em->label, 0x5c, flame, sizeof flame / sizeof *flame);
    else return false;
    return true;
}

static void drop_item(SgEntry *e, const char *kind, int64_t r0, int64_t r1)
{
    for (size_t i = 0; i < e->items.n; i++) {
        SgItem *it = e->items.v[i];
        if (strcmp(it->kind, kind) || it->ref[0] != r0 || it->ref[1] != r1) continue;
        state_groups_item_free(it);
        memmove(&e->items.v[i], &e->items.v[i + 1], (e->items.n - i - 1) * sizeof *e->items.v);
        e->items.n--;
        return;
    }
}

/* What the catalog walk cannot see in Captain Commando's specials: the helpers of 236+K come from the type table
 * of shl38_00.c; air 214+P and air 214+K are wrappers around the ground routines, so the walk gives them the
 * ground move's states too; and the last hit of each Captain Kick is picked by a nested condition. Runs before
 * the branches are split, so dropping an item here is safe. */
static void commando_catalog_fix(SgBuilder *b, const McMove *m, SgEntry *e)
{
    if (!strcmp(m->key, "sp_strike") || !strcmp(m->key, "sp_strike_air")) {
        static const SgRef sho[] = {{21,18},{21,20},{21,21},{20,3}};
        static const SgRef genity[] = {{21,22},{20,9}};
        for (size_t i = 0; i < sizeof sho / sizeof *sho; i++)
            state_groups_builder_add(b, e, state_groups_builder_anim_item(b, sho[i].group, sho[i].anim, "shl38_00", "Sho (LK)", NULL, true, ""));
        for (size_t i = 0; i < sizeof genity / sizeof *genity; i++)
            state_groups_builder_add(b, e, state_groups_builder_anim_item(b, genity[i].group, genity[i].anim, "shl38_00", "Genity (HK)", NULL, true, ""));
        state_groups_builder_add(b, e, state_groups_builder_hit_item(b, 0x42, "shl38_00", "Sho (LK)", ""));
        state_groups_builder_add(b, e, state_groups_builder_hit_item(b, 0x43, "shl38_00", "Genity (HK)", ""));
    } else if (!strcmp(m->key, "sp_jdfire")) {
        drop_item(e, "anim", 21, 0);
        drop_item(e, "anim", 21, 2);
        drop_item(e, "hit", 48, 0);
        drop_item(e, "hit", 74, 0);
        state_groups_builder_add(b, e, state_groups_builder_anim_item(b, 21, 39, "shl38_00", "Flame, LP (25 degrees down)", NULL, true, ""));
        state_groups_builder_add(b, e, state_groups_builder_anim_item(b, 21, 40, "shl38_00", "Flame, HP (35 degrees down)", NULL, true, ""));
    } else if (!strcmp(m->key, "sp_jkick")) {
        drop_item(e, "anim", 21, 32);
        drop_item(e, "anim", 21, 34);
        drop_item(e, "anim", 21, 35);
        state_groups_builder_add(b, e, state_groups_builder_hit_item(b, 0x5d, "code", "Heavy Kick (HK), last hit: wall bounce", ""));
    } else if (!strcmp(m->key, "sp_kick"))
        state_groups_builder_add(b, e, state_groups_builder_hit_item(b, 86, "code", "Heavy Kick (HK), last hit", ""));
}

SgFolderPtrs state_groups_builder_build(SgBuilder *b)
{
    VEC(Followups) followups = {0};
    SgEntryPtrs taunts = {0};
    HomeVec homes = {0};
    SgRefVec listed = {0};
    VEC(SgEntry *) by_group = {0}; /* sorted by group below */
    SgEntry *rows;
    SgFolder *folders[STATE_GROUPS_N_FOLDERS];
    SgFolderPtrs out = {0};
    /* the movelist's rows */
    for (size_t i = 0; i < b->nmoves; i++) {
        const SgEditorMove *em = &b->moves[i];
        SgEntry *e;
        if (b->cd->char_id == 0x38 && commando_strike(b, em)) continue;
        if (!strcmp(em->category, "Specials") || !strcmp(em->category, "Hypers")) continue; /* one entry per catalog move, below */
        e = state_groups_builder_editor_entry(b, em);
        if (b->cd->char_id == 0x38 && (!strcmp(em->move_id, "cmd_j_6hp") || !strcmp(em->move_id, "cmd_j_8hp"))) {
            bool up = !strcmp(em->move_id, "cmd_j_8hp");
            if (up) {
                free(e->input);
                e->input = util_xstrdup("j.8HP / j.9HP");
            }
            state_groups_builder_add(b, e, state_groups_builder_anim_item(b, 23, up ? 20 : 19,
                                     "rival", "Electric punch", NULL, true, ""));
        }
        if (!strcmp(em->category, "Follow-ups")) {
            const McMove *parent = NULL;
            Followups *fu = NULL;
            for (size_t k = 0; k < b->cat->moves.n && !parent; k++)
                if (!strcmp(b->cat->moves.v[k]->key, em->catalog_key)) parent = b->cat->moves.v[k];
            if (parent) {
                StrBuf sb;
                sb_init(&sb);
                sb_printf(&sb, "%s " ANGLE " %s", parent->name, em->label);
                free(e->name);
                e->name = sb_take(&sb);
            }
            for (size_t k = 0; k < followups.n && !fu; k++)
                if (!strcmp(followups.v[k].key, em->catalog_key)) fu = &followups.v[k];
            if (!fu) {
                Followups n = {util_xstrdup(em->catalog_key), {0}, false};
                VEC_PUSH(&followups, n);
                fu = &followups.v[followups.n - 1];
            }
            VEC_PUSH(&fu->entries, e);
        } else if (!strcmp(em->category, "Assists")) {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "Assist %s: %s", em->input, em->label);
            free(e->name);
            e->name = sb_take(&sb);
            free(e->input);
            e->input = util_xstrdup(em->input);
            VEC_PUSH(&bf(b, "Assists & tag")->entries, e);
        } else {
            const char *fn = state_groups_category_folder(em->category);
            VEC_PUSH(&bf(b, fn ? fn : "Command normals")->entries, e);
        }
    }
    state_groups_builder_throw_entries(b);
    /* the catalog's moves */
    for (size_t i = 0; i < b->cat->moves.n; i++) {
        const McMove *m = b->cat->moves.v[i];
        SgEntry *e;
        bool any = false, all = true;
        SgFolder *folder;
        if (!strcmp(m->key, STATE_GROUPS_UNASSIGNED_KEY)) continue;
        e = state_groups_builder_catalog_entry(b, m);
        if (b->cd->char_id == 0x38) commando_catalog_fix(b, m, e);
        for (size_t k = 0; k < e->items.n; k++) {
            if (strcmp(e->items.v[k]->kind, "anim")) continue;
            any = true;
            if (!(18 <= e->items.v[k]->ref[0] && e->items.v[k]->ref[0] <= 20)) all = false;
        }
        if (any && all) {
            VEC_PUSH(&taunts, e);
            continue;
        }
        folder = bf(b, !strcmp(m->kind, "Hyper") ? "Hypers" : "Specials");
        VEC_PUSH(&folder->entries, e);
        for (size_t k = 0; k < followups.n; k++)
            if (!followups.v[k].popped && !strcmp(followups.v[k].key, m->key)) {
                for (size_t j = 0; j < followups.v[k].entries.n; j++) VEC_PUSH(&folder->entries, followups.v[k].entries.v[j]);
                followups.v[k].popped = true;
            }
    }
    for (size_t s = 0; s < b->nthrows; s++) { /* a grab no catalog move owns (the dash throw): an entry of its own in Throws */
        const ThrowSpec *sp = &b->throws[s];
        const char *loose0 = NULL;
        SgEntry *owner = NULL;
        for (size_t k = 0; k < sp->setters.n && !loose0; k++)
            if (!move_catalog_strset_has(&b->grab_owned, sp->setters.v[k])) loose0 = sp->setters.v[k];
        if (loose0) owner = state_groups_builder_move_it_hands_to(b, sp);
        if (owner && (sp->states.n || sp->atck_nos.n)) {
            add_throw_items(b, owner, sp);
            sort_items(owner);
        } else if (loose0 && (sp->states.n || sp->atck_nos.n)) {
            StrBuf key;
            char *nm = state_groups_builder_setter_throw_name(b, loose0);
            SgEntry *e;
            sb_init(&key);
            sb_printf(&key, "throw:%lld:setter", (long long)sp->catch_no);
            e = state_groups_entry_new(key.s, nm, "move", "", "");
            free(nm);
            add_throw_items(b, e, sp);
            VEC_PUSH(&bf(b, "Throws")->entries, e);
            move_catalog_keyint_set(&b->throw_rank, key.s, 400 + sp->catch_no);
            sb_free(&key);
        }
    }
    for (size_t k = 0; k < followups.n; k++) { /* a follow-up whose parent is not a catalog move */
        if (!followups.v[k].popped)
            for (size_t j = 0; j < followups.v[k].entries.n; j++) VEC_PUSH(&bf(b, "Specials")->entries, followups.v[k].entries.v[j]);
        free(followups.v[k].key);
        VEC_FREE(&followups.v[k].entries);
    }
    VEC_FREE(&followups);
    state_groups_builder_follow_continuations(b);
    /* the groups with a home, and what no move claimed */
    for (size_t i = 0; i < b->acts.n; i++) {
        const ActionEntry *act = b->acts.v[i];
        int64_t g = act->group, alias_of = state_groups_same_table_as_lower(b->cd, g);
        const SgGroupHome *hg = state_groups_home_group(g), *lg = state_groups_leftover_group(g);
        if (hg && !(g == 26 && alias_of >= 0)) {
            char *raw = group_raw(g);
            SgEntry *e = home(&homes, hg->folder, hg->entry, "group", raw);
            free(raw);
            VEC_PUSH(&e->items, state_groups_builder_anim_item(b, g, act->anim_idx, "home", "", NULL, false, ""));
        } else if (lg && !state_groups_refset_has(&b->claimed_anims, g, act->anim_idx)) {
            char *raw = group_raw(g);
            SgEntry *e = home(&homes, lg->folder, lg->entry, "rest", raw);
            free(raw);
            VEC_PUSH(&e->items, state_groups_builder_anim_item(b, g, act->anim_idx, "home", "", NULL, false, ""));
        }
    }
    /* the taunt moves and the homes, in the folders' order */
    for (size_t i = 0; i < homes.n; i++) VEC_PUSH(&bf(b, homes.v[i].folder)->entries, homes.v[i].e);
    VEC_FREE(&homes);
    for (size_t i = 0; i < taunts.n; i++) VEC_PUSH(&bf(b, "Presentation")->entries, taunts.v[i]);
    VEC_FREE(&taunts);
    state_groups_builder_order_homes(b);
    if (state_groups_no_throw_code(b->cd->char_id)) {
        SgFolder *t = bf(b, "Throws");
        StrBuf key;
        sb_init(&key);
        sb_printf(&key, "Throws:%s", state_groups_leftover_group(15)->entry);
        for (size_t i = 0; i < t->entries.n; i++)
            if (!strcmp(t->entries.v[i]->key, key.s)) {
                free(t->entries.v[i]->name);
                t->entries.v[i]->name = util_xstrdup(STATE_GROUPS_UNUSED_THROWS_NAME);
            }
        sb_free(&key);
    }
    /* the groups only a move's shots play, with a number their code computes */
    state_groups_builder_shot_groups(b);
    /* unlinked: every animation and hit row nothing above lists */
    for (int f = 0; f < STATE_GROUPS_N_FOLDERS; f++)
        for (size_t e = 0; e < b->folders[f]->entries.n; e++) {
            const SgEntry *en = b->folders[f]->entries.v[e];
            for (size_t i = 0; i < en->items.n; i++)
                if (!strcmp(en->items.v[i]->kind, "anim")) state_groups_refset_add(&listed, en->items.v[i]->ref[0], en->items.v[i]->ref[1]);
        }
    for (size_t i = 0; i < b->acts.n; i++) {
        const ActionEntry *act = b->acts.v[i];
        int64_t g = act->group, alias_of;
        SgEntry *e = NULL;
        StrBuf note;
        if (state_groups_refset_has(&listed, g, act->anim_idx)) continue;
        alias_of = state_groups_same_table_as_lower(b->cd, g);
        for (size_t k = 0; k < by_group.n && !e; k++)
            if (by_group.v[k]->items.n && by_group.v[k]->items.v[0]->ref[0] == g) e = by_group.v[k];
        if (!e) {
            StrBuf key, name, raw;
            char *sym = state_groups_group_sym(g);
            sb_init(&key);
            sb_init(&name);
            sb_init(&raw);
            sb_printf(&key, "unlinked:%lld", (long long)g);
            sb_printf(&name, "%s (group %lld)", sym, (long long)g);
            sb_printf(&raw, "group %lld", (long long)g);
            if (alias_of >= 0) sb_printf(&raw, ", the same table as group %lld", (long long)alias_of);
            e = state_groups_entry_new(key.s, name.s, "rest", "", raw.s);
            free(sym);
            sb_free(&key);
            sb_free(&name);
            sb_free(&raw);
            VEC_PUSH(&by_group, e);
        }
        sb_init(&note);
        if (alias_of >= 0) sb_printf(&note, "the same table as group %lld", (long long)alias_of);
        VEC_PUSH(&e->items, state_groups_builder_anim_item(b, g, act->anim_idx, "unlinked", "", NULL, false, note.s));
        sb_free(&note);
    }
    VEC_FREE(&listed);
    /* sorted(by_group): the groups are distinct, so any sort gives the order */
    for (size_t i = 1; i < by_group.n; i++)
        for (size_t k = i; k > 0 && by_group.v[k - 1]->items.v[0]->ref[0] > by_group.v[k]->items.v[0]->ref[0]; k--) {
            SgEntry *t = by_group.v[k];
            by_group.v[k] = by_group.v[k - 1];
            by_group.v[k - 1] = t;
        }
    for (size_t i = 0; i < by_group.n; i++) VEC_PUSH(&bf(b, "Unlinked")->entries, by_group.v[i]);
    VEC_FREE(&by_group);
    rows = state_groups_entry_new("unlinked:hits", "Hit rows no move names", "rest", "", "hit rows");
    for (int64_t r = 0; r < b->n_rows; r++)
        if (!state_groups_intset_has(&b->claimed_rows, r)) VEC_PUSH(&rows->items, state_groups_builder_hit_item(b, r, "unlinked", "", ""));
    if (rows->items.n) VEC_PUSH(&bf(b, "Unlinked")->entries, rows);
    else state_groups_entry_free(rows);
    for (int f = 0; f < STATE_GROUPS_N_FOLDERS; f++) folders[f] = b->folders[f];
    state_groups_mark_shared(folders, STATE_GROUPS_N_FOLDERS);
    state_groups_builder_note_twins(b, folders, STATE_GROUPS_N_FOLDERS);
    for (int f = 0; f < STATE_GROUPS_N_FOLDERS; f++) {
        if (folders[f]->entries.n) VEC_PUSH(&out, folders[f]);
        else state_groups_folder_free(folders[f]);
        b->folders[f] = NULL;
    }
    return out;
}

/* -- the passes after the folders are filled -- */

static char *seq_base(const char *n)
{
    return pyre_sub(pyre_cached("_loop$", 0), "", n, 0);
}

typedef struct {
    char *base;
    SgRefVec refs; /* in order, not a set */
} G15;

void state_groups_builder_follow_continuations(SgBuilder *b)
{
    VEC(G15) g15 = {0};
    for (size_t i = 0; i < b->acts.n; i++) {
        const ActionEntry *act = b->acts.v[i];
        char *bs;
        G15 *slot = NULL;
        SgRef r = {15, act->anim_idx};
        if (act->group != 15 || state_groups_refset_has(&b->claimed_anims, 15, act->anim_idx)) continue;
        bs = seq_base(act->seq_name);
        for (size_t k = 0; k < g15.n && !slot; k++)
            if (!strcmp(g15.v[k].base, bs)) slot = &g15.v[k];
        if (!slot) {
            G15 n = {bs, {0}};
            VEC_PUSH(&g15, n);
            slot = &g15.v[g15.n - 1];
        } else {
            free(bs);
        }
        VEC_PUSH(&slot->refs, r);
    }
    if (!g15.n) return;
    for (int f = 0; f < STATE_GROUPS_N_FOLDERS; f++)
        for (size_t ei = 0; ei < b->folders[f]->entries.n; ei++) {
            SgEntry *e = b->folders[f]->entries.v[ei];
            SgRefVec todo = {0};
            for (size_t i = 0; i < e->items.n; i++)
                if (!strcmp(e->items.v[i]->kind, "anim") && e->items.v[i]->ref[0] == 15) {
                    SgRef r = {e->items.v[i]->ref[0], e->items.v[i]->ref[1]};
                    VEC_PUSH(&todo, r);
                }
            while (todo.n) {
                SgRef ref = todo.v[--todo.n];
                const ActionEntry *act = state_groups_builder_by_ref(b, ref.group, ref.anim);
                SmapVal val;
                const CharSequence *seq;
                char *own;
                if (!act || !smap_get(&b->cd->sequences, act->seq_name, &val)) continue;
                seq = val.p;
                own = seq_base(act->seq_name);
                for (size_t k = 0; k < seq->items.n; k++) {
                    const SeqItem *it = &seq->items.v[k];
                    char *tb;
                    if (it->kind != SEQ_ITEM_NEXT) continue;
                    tb = seq_base(it->target);
                    if (strcmp(tb, own)) {
                        for (size_t s = 0; s < g15.n; s++) {
                            if (strcmp(g15.v[s].base, tb)) continue;
                            for (size_t n = 0; n < g15.v[s].refs.n; n++) {
                                SgRef nxt = g15.v[s].refs.v[n];
                                bool has = false;
                                for (size_t i = 0; i < e->items.n && !has; i++)
                                    has = e->items.v[i]->ref[0] == nxt.group && e->items.v[i]->ref[1] == nxt.anim && !strcmp(e->items.v[i]->kind, "anim");
                                if (has) continue;
                                state_groups_builder_add(b, e, state_groups_builder_anim_item(b, nxt.group, nxt.anim, "continues", "", NULL, false, ""));
                                VEC_PUSH(&todo, nxt);
                            }
                        }
                    }
                    free(tb);
                }
                free(own);
            }
            VEC_FREE(&todo);
        }
    for (size_t k = 0; k < g15.n; k++) {
        free(g15.v[k].base);
        VEC_FREE(&g15.v[k].refs);
    }
    VEC_FREE(&g15);
}

SgEntry *state_groups_builder_move_it_hands_to(const SgBuilder *b, const ThrowSpec *sp)
{
    static const char *const names[2] = {"Specials", "Hypers"};
    SgEntry *found = NULL;
    size_t n = 0;
    for (int f = 0; f < 2; f++) {
        const SgFolder *fo = bf(b, names[f]);
        for (size_t i = 0; i < fo->entries.n; i++) {
            const char *k = fo->entries.v[i]->key, *at = strchr(k, '@');
            size_t len = at ? (size_t)(at - k) : strlen(k);
            for (size_t h = 0; h < sp->hands_to.n; h++)
                if (strlen(sp->hands_to.v[h]) == len && !strncmp(sp->hands_to.v[h], k, len)) {
                    if (!n) found = fo->entries.v[i];
                    n++;
                    break;
                }
        }
    }
    return n == 1 ? found : NULL;
}

void state_groups_builder_note_twins(const SgBuilder *b, SgFolder *const *folders, size_t n)
{
    StrBuf rest_key;
    SgEntry *rest = NULL;
    typedef struct {
        const SgEntry *e;
        const SgItem *i;
        const char *seq;
    } Use;
    VEC(Use) uses = {0};
    sb_init(&rest_key);
    sb_printf(&rest_key, "Throws:%s", state_groups_leftover_group(15)->entry);
    for (size_t f = 0; f < n; f++)
        for (size_t ei = 0; ei < folders[f]->entries.n; ei++) {
            SgEntry *e = folders[f]->entries.v[ei];
            if (!strcmp(e->key, rest_key.s)) {
                rest = e;
                continue;
            }
            for (size_t i = 0; i < e->items.n; i++) {
                const ActionEntry *act;
                Use u;
                if (strcmp(e->items.v[i]->kind, "anim")) continue;
                act = state_groups_builder_by_ref(b, e->items.v[i]->ref[0], e->items.v[i]->ref[1]);
                if (!act) continue;
                u.e = e;
                u.i = e->items.v[i];
                u.seq = act->seq_name;
                VEC_PUSH(&uses, u);
            }
        }
    sb_free(&rest_key);
    for (size_t k = 0; rest && k < rest->items.n; k++) {
        SgItem *it = rest->items.v[k];
        const ActionEntry *act = state_groups_builder_by_ref(b, it->ref[0], it->ref[1]);
        const Use *pick = NULL;
        if (!act) continue;
        /* the users sorted stably by "an Unlinked entry", and the first taken */
        for (int pass = 0; pass < 2 && !pick; pass++)
            for (size_t u = 0; u < uses.n && !pick; u++) {
                const Use *x = &uses.v[u];
                bool unl = !strncmp(x->e->key, "unlinked:", 9);
                if ((pass == 0) == unl) continue;
                if (strcmp(x->seq, act->seq_name) || (x->i->ref[0] == it->ref[0] && x->i->ref[1] == it->ref[1])) continue;
                pick = x;
            }
        if (pick) {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "same animation as %s in %s", pick->i->name, pick->e->name);
            free(it->note);
            it->note = sb_take(&sb);
        }
    }
    VEC_FREE(&uses);
}

static int home_rank(const char *folder, const char *name)
{
    int pos = 0;
    for (size_t i = 0; i < STATE_GROUPS_N_HOME_GROUPS; i++, pos++)
        if (!strcmp(state_groups_home_groups[i].folder, folder) && !strcmp(state_groups_home_groups[i].entry, name)) return pos;
    for (size_t i = 0; i < STATE_GROUPS_N_LEFTOVER_GROUPS; i++, pos++)
        if (!strcmp(state_groups_leftover_groups[i].folder, folder) && !strcmp(state_groups_leftover_groups[i].entry, name)) return pos;
    return -1;
}

typedef struct {
    const char *folder;
    const McKeyIntVec *throw_rank;
} RankCtx;

static int home_cmp(const void *pa, const void *pb, void *ctx)
{
    const RankCtx *c = ctx;
    int a = home_rank(c->folder, ((const SgEntry *)pa)->name), b = home_rank(c->folder, ((const SgEntry *)pb)->name);
    return a < b ? -1 : a > b ? 1 : 0;
}

static int throw_rank_cmp(const void *pa, const void *pb, void *ctx)
{
    const RankCtx *c = ctx;
    int64_t a, b;
    if (!move_catalog_keyint_get(c->throw_rank, ((const SgEntry *)pa)->key, &a)) a = 1000;
    if (!move_catalog_keyint_get(c->throw_rank, ((const SgEntry *)pb)->key, &b)) b = 1000;
    return a < b ? -1 : a > b ? 1 : 0;
}

void state_groups_builder_order_homes(SgBuilder *b)
{
    static const char *const order[] = {"Movement", "Blocking", "Getting hit", "Assists & tag", "Presentation", "Effects", "Throws"};
    for (size_t fi = 0; fi < sizeof order / sizeof order[0]; fi++) {
        const char *folder = order[fi];
        SgFolder *f = bf(b, folder);
        SgEntryPtrs moves = {0}, homes = {0}, out = {0};
        RankCtx ctx = {folder, &b->throw_rank};
        for (size_t i = 0; i < f->entries.n; i++) {
            if (home_rank(folder, f->entries.v[i]->name) < 0) VEC_PUSH(&moves, f->entries.v[i]);
            else VEC_PUSH(&homes, f->entries.v[i]);
        }
        state_groups_stable_sort((void **)homes.v, homes.n, home_cmp, &ctx);
        if (!strcmp(folder, "Presentation")) {
            for (size_t i = 0; i < homes.n; i++)
                if (!strcmp(homes.v[i]->name, "Intro")) VEC_PUSH(&out, homes.v[i]);
            for (size_t i = 0; i < homes.n; i++)
                if (!strcmp(homes.v[i]->name, "Win poses")) VEC_PUSH(&out, homes.v[i]);
            for (size_t i = 0; i < moves.n; i++) VEC_PUSH(&out, moves.v[i]);
            for (size_t i = 0; i < homes.n; i++)
                if (strcmp(homes.v[i]->name, "Intro") && strcmp(homes.v[i]->name, "Win poses")) VEC_PUSH(&out, homes.v[i]);
        } else if (!strcmp(folder, "Throws")) {
            state_groups_stable_sort((void **)moves.v, moves.n, throw_rank_cmp, &ctx); /* stable: the unranked keep their order */
            for (size_t i = 0; i < moves.n; i++) VEC_PUSH(&out, moves.v[i]);
            for (size_t i = 0; i < homes.n; i++) VEC_PUSH(&out, homes.v[i]);
        } else {
            for (size_t i = 0; i < homes.n; i++) VEC_PUSH(&out, homes.v[i]);
            for (size_t i = 0; i < moves.n; i++) VEC_PUSH(&out, moves.v[i]);
        }
        VEC_FREE(&moves);
        VEC_FREE(&homes);
        VEC_FREE(&f->entries);
        f->entries = out;
    }
}

typedef struct {
    const char *kind;
    int64_t ref[2];
    const SgEntry *e;
    SgItem *i;
} Where;

static int where_cmp(const void *pa, const void *pb, void *ctx)
{
    const Where *a = pa, *b = pb;
    int c = strcmp(a->kind, b->kind);
    (void)ctx;
    if (c) return c;
    if (a->ref[0] != b->ref[0]) return a->ref[0] < b->ref[0] ? -1 : 1;
    if (a->ref[1] != b->ref[1]) return a->ref[1] < b->ref[1] ? -1 : 1;
    return 0;
}

void state_groups_mark_shared(SgFolder *const *folders, size_t n)
{
    VEC(Where) w = {0};
    VEC(Where *) p = {0};
    for (size_t f = 0; f < n; f++)
        for (size_t ei = 0; ei < folders[f]->entries.n; ei++) {
            const SgEntry *e = folders[f]->entries.v[ei];
            for (size_t i = 0; i < e->items.n; i++) {
                Where x;
                if (!strcmp(e->items.v[i]->kind, "ver")) continue; /* a version belongs to its own move */
                x.kind = e->items.v[i]->kind;
                x.ref[0] = e->items.v[i]->ref[0];
                x.ref[1] = e->items.v[i]->ref[1];
                x.e = e;
                x.i = e->items.v[i];
                VEC_PUSH(&w, x);
            }
        }
    for (size_t i = 0; i < w.n; i++) VEC_PUSH(&p, &w.v[i]);
    state_groups_stable_sort((void **)p.v, p.n, where_cmp, NULL);
    for (size_t s = 0; s < p.n;) {
        size_t t = s + 1;
        while (t < p.n && !where_cmp(p.v[s], p.v[t], NULL)) t++;
        if (t - s > 1)
            for (size_t k = s; k < t; k++) {
                SgItem *it = p.v[k]->i;
                it->shared = true;
                strlist_free(&it->shared_with);
                for (size_t o = s; o < t; o++)
                    if (p.v[o]->e != p.v[k]->e) strlist_push(&it->shared_with, p.v[o]->e->name);
            }
        s = t;
    }
    VEC_FREE(&p);
    VEC_FREE(&w);
}

/* build_move_tree. The Python computes `specs`, `kinds` and `chains` here from frame_data (_nml_source, extract_extra_throws,
 * extract_command_normals) and throw_states (extract_throw_specs, extract_chain_states), and `moves` from
 * editor_data.build_editor_moves; the caller gives them until those modules are ported. */
SgTree *state_groups_build_move_tree(int char_id, const CharSourceData *cd, const McCatalog *cat, const SgEditorMove *moves, size_t nmoves,
                                     const SgLinks *links, const ThrowSpec *specs, size_t nspecs, const SgThrowKinds *throw_kinds,
                                     const SgChains *chains, const StrMap *char_funcs)
{
    SgBuilder b;
    SgTree *t = util_xcalloc(1, sizeof *t);
    t->char_id = char_id;
    state_groups_builder_init(&b, cd, cat, moves, nmoves, links, specs, nspecs, throw_kinds, chains);
    b.char_funcs = char_funcs;
    t->folders = state_groups_builder_build(&b);
    state_groups_builder_free(&b);
    return t;
}
