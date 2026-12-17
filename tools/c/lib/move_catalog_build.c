/* move_catalog: naming, forms and the public entry of tools/move_editor/move_catalog.py (lines 1484 to 1751): `_name_move`,
 * `_label_states`, `_label_hits`, `_form_reach`, `_entry_signature`, `build_catalog`, `_form_moves` and `_add_unassigned`.
 * See move_catalog.h.
 *
 * The sets of this part: `_form_reach` gives sets of names, read only by membership (`include`) and by their union
 * (`read_anywhere`), so the C keeps them sorted; `sigs` of `_form_moves` is only counted, which the C does by comparing the
 * signature texts; `claimed` of `_add_unassigned` is only tested for membership. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "move_catalog.h"

static void set_str(char **dst, const char *s)
{
    free(*dst);
    *dst = util_xstrdup(s);
}

/* s.lower() on ASCII letters; other bytes are kept. */
static char *ascii_lower(const char *s)
{
    char *o = util_xstrdup(s);
    for (char *p = o; *p; p++)
        if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
    return o;
}

static char *re_sub(const char *pattern, const char *s)
{
    return pyre_sub(pyre_cached(pattern, 0), "", s, 0);
}

/* ---- _name_move ---- */

void move_catalog_name_move(McMove *m, const McDefs *defs, const StrList *cmts)
{
    char *name = util_xstrdup("");
    for (size_t i = 0; i < m->sp_types.n; i++) {
        const McDefRow *r = move_catalog_src_def_row(&defs->sp_by_value, m->sp_types.v[i]);
        if (r && r->cmt[0]) {
            free(name);
            name = move_catalog_short_comment(r->cmt, 48);
            break;
        }
    }
    if (!name[0]) {
        for (size_t i = 0; i < m->sp_types.n; i++) {
            int64_t t = m->sp_types.v[i];
            const char *c;
            if (t >= (int64_t)cmts->n) continue;
            if (t < 0) {
                if (-t > (int64_t)cmts->n) util_die("_name_move: list index out of range (IndexError)");
                c = cmts->v[(int64_t)cmts->n + t];
            } else {
                c = cmts->v[t];
            }
            if (!c[0]) continue;
            {
                char *clean = move_catalog_clean_table_comment(c);
                free(name);
                name = move_catalog_short_comment(clean, 48);
                free(clean);
            }
            if (name[0]) break;
        }
    }
    if (!name[0]) {
        for (size_t i = 0; i < m->sp_types.n; i++) {
            const McDefRow *r = move_catalog_src_def_row(&defs->sp_by_value, m->sp_types.v[i]);
            if (r) {
                char *tail = re_sub("^pl[0-9a-f]{2}_sp_", r->sym);
                free(name);
                name = move_catalog_title(tail);
                free(tail);
                break;
            }
        }
    }
    if (!name[0]) {
        char *tail = re_sub("^sp_", m->key);
        free(name);
        name = move_catalog_title(tail);
        free(tail);
    }
    free(m->name);
    m->name = name;
}

/* ---- _label_states ---- */

void move_catalog_label_states(McMove *m)
{
    for (size_t s = 0; s < m->states.n; s++) {
        McState *st = m->states.v[s];
        StrList phases = {0};
        StrBuf sb;
        if (st->custom_label) continue;
        sb_init(&sb);
        if (st->group < 21 && !st->effect) {
            const ConstIdNameDesc *g = constants_anim_group_by_id(st->group);
            sb_printf(&sb, "%s: %s #%lld (common state)", m->name, g ? g->desc : "", (long long)st->anim);
            free(st->label);
            st->label = sb_take(&sb);
            continue;
        }
        for (size_t f = 0; f < st->funcs.n && f < 2; f++) {
            const char *fn = st->funcs.v[f];
            char *pref = util_xstrdup("");
            char *ph;
            PyReMatch *mt = pyre_match(pyre_cached("^((?:shl|pls)[0-9a-fA-F]{2}_[0-9a-fA-F]{2})_?", 0), fn, 0, PYRE_END);
            if (mt) {
                char *g1 = pyre_m_group(mt, 1);
                free(pref);
                pref = util_xmalloc(strlen(g1) + 2);
                strcpy(pref, g1);
                strcat(pref, "_");
                free(g1);
                pyre_match_free(mt);
            }
            ph = move_catalog_phase_label(fn, m->key, pref);
            if (ph[0]) {
                bool dup = false;
                for (size_t k = 0; k < phases.n; k++)
                    if (!strcmp(phases.v[k], ph)) dup = true;
                if (!dup) strlist_push(&phases, ph);
            }
            free(ph);
            free(pref);
        }
        sb_printf(&sb, "%s: ", m->name);
        if (phases.n) {
            char *j = strlist_join(&phases, " / ");
            sb_puts(&sb, j);
            free(j);
        } else {
            sb_puts(&sb, "state");
        }
        if (st->tags.n) {
            sb_puts(&sb, " (");
            for (size_t k = 0; k < st->tags.n; k++) {
                char *kn = util_replace(st->tags.v[k].name, "_", " ");
                if (k) sb_puts(&sb, ", ");
                sb_printf(&sb, "%s %lld", kn, (long long)st->tags.v[k].value);
                free(kn);
            }
            sb_puts(&sb, ")");
        }
        if (st->effect) sb_puts(&sb, " [projectile/effect]");
        free(st->label);
        st->label = sb_take(&sb);
        strlist_free(&phases);
    }
}

/* ---- _label_hits ---- */

void move_catalog_label_hits(McMove *m)
{
    for (size_t i = 0; i < m->hits.n; i++) {
        McHit *h = m->hits.v[i];
        StrList parts = {0};
        strlist_push(&parts, m->name);
        if (h->versions.n && h->versions.n < m->versions.n) {
            StrList labels = {0};
            char *j;
            for (size_t k = 0; k < m->versions.n; k++) {
                const char *vk = m->versions.v[k].key;
                const McVersion *v;
                if (!move_catalog_strset_has(&h->versions, vk)) continue;
                v = move_catalog_move_version(m, vk);
                strlist_push(&labels, v ? v->label : vk);
            }
            j = strlist_join(&labels, " / ");
            strlist_push(&parts, j);
            free(j);
            strlist_free(&labels);
        }
        if (h->variable_counter) strlist_push(&parts, "Variable Counter");
        if (h->effect) strlist_push(&parts, "projectile");
        if (h->sym[0] && !h->variable_counter) {
            char *tail = re_sub("^pl[0-9a-f]{2}_at_", h->sym);
            if (tail[0]) {
                char *hum = move_catalog_humanize(tail);
                char *hl = ascii_lower(hum), *nl = ascii_lower(m->name);
                if (!strstr(nl, hl)) strlist_push(&parts, hum);
                free(hl);
                free(nl);
                free(hum);
            }
            free(tail);
        }
        free(h->label);
        h->label = strlist_join(&parts, " \xe2\x80\x93 "); /* " – " */
        strlist_free(&parts);
    }
}

/* ---- _form_reach ---- */

void move_catalog_form_reach_free(McFormReachVec *r)
{
    for (size_t i = 0; i < r->n; i++) {
        free(r->v[i].fid);
        strlist_free(&r->v[i].names);
    }
    VEC_FREE(r);
}

bool move_catalog_form_reach(const McSrc *src, const McDefs *defs, const McForms *cfg, int char_id, McFormReachVec *out, const char **err)
{
    StrList roots = {0};
    const char *dummy = NULL;
    char name[32];
    if (!err) err = &dummy;
    memset(out, 0, sizeof *out);
    snprintf(name, sizeof name, "pl%02x_com_ck", (unsigned)char_id);
    if (smap_get(&src->funcs, name, NULL)) strlist_push(&roots, name);
    snprintf(name, sizeof name, "pl%02x_delay_ck", (unsigned)char_id);
    if (smap_get(&src->funcs, name, NULL)) strlist_push(&roots, name);
    for (size_t f = 0; f < cfg->forms.n; f++) {
        McFormReach r;
        r.fid = util_xstrdup(cfg->forms.v[f].id);
        memset(&r.names, 0, sizeof r.names);
        VEC_PUSH(out, r);
    }
    if (!roots.n) return true;
    for (size_t f = 0; f < cfg->forms.n; f++) {
        StrList seen = {0}, queue = {0};
        size_t head = 0;
        StrMap env;
        for (size_t i = 0; i < roots.n; i++) strlist_push(&queue, roots.v[i]);
        move_catalog_forms_env(cfg, cfg->forms.v[f].id, &env);
        while (head < queue.n) {
            const char *nm = queue.v[head++];
            SmapVal fv;
            CWalkerOpts wo;
            CWalker *w;
            CEventVec evs;
            CVer v00 = {0, 0};
            if (move_catalog_strset_has(&seen, nm) || !smap_get(&src->funcs, nm, &fv)) continue;
            move_catalog_strset_add(&seen, nm);
            memset(&wo, 0, sizeof wo);
            wo.defs = &defs->values;
            wo.versions = &v00;
            wo.nversions = 1;
            wo.form_env = &env;
            wo.tables = &src->int_tables;
            wo.refs = true;
            w = csrc_walker_new(&wo);
            if (!csrc_walker_walk(w, (const CFunc *)fv.p, NULL, 0, &evs, err)) {
                csrc_walker_free(w);
                strlist_free(&seen);
                strlist_free(&queue);
                smap_free(&env);
                strlist_free(&roots);
                move_catalog_form_reach_free(out);
                return false;
            }
            for (size_t i = 0; i < evs.n; i++) {
                const CEvent *ev = &evs.v[i];
                if (!strcmp(ev->kind, "comref")) move_catalog_strset_add(&out->v[f].names, ev->name);
                else if (!strcmp(ev->kind, "call") && smap_get(&src->funcs, ev->name, NULL)) strlist_push(&queue, ev->name);
            }
            csrc_events_free(&evs);
            csrc_walker_free(w);
        }
        strlist_free(&seen);
        strlist_free(&queue);
        smap_free(&env);
    }
    strlist_free(&roots);
    return true;
}

/* ---- _entry_signature ---- */

static void put_bool(StrBuf *sb, bool b)
{
    sb_puts(sb, b ? "True" : "False");
}

static void put_str(StrBuf *sb, const char *s)
{
    move_catalog_repr_str(sb, s, strlen(s));
}

/* tuple(l) of strings */
static void put_strtuple(StrBuf *sb, const StrList *l)
{
    sb_putc(sb, '(');
    for (size_t i = 0; i < l->n; i++) {
        if (i) sb_puts(sb, ", ");
        put_str(sb, l->v[i]);
    }
    sb_puts(sb, l->n == 1 ? ",)" : ")");
}

/* The tuple of `n` items that `item` prints. */
typedef void (*ItemFn)(StrBuf *sb, const void *base, size_t i);
static void put_tuple(StrBuf *sb, const void *base, size_t n, ItemFn item)
{
    sb_putc(sb, '(');
    for (size_t i = 0; i < n; i++) {
        if (i) sb_puts(sb, ", ");
        item(sb, base, i);
    }
    sb_puts(sb, n == 1 ? ",)" : ")");
}

static void item_version(StrBuf *sb, const void *base, size_t i)
{
    const McVersion *v = &((const McVersion *)base)[i];
    sb_putc(sb, '(');
    put_str(sb, v->key);
    sb_puts(sb, ", (");
    for (size_t k = 0; k < v->combos.n; k++) {
        if (k) sb_puts(sb, ", ");
        sb_printf(sb, "(%d, %d)", v->combos.v[k].level, v->combos.v[k].pk);
    }
    sb_puts(sb, v->combos.n == 1 ? ",))" : "))");
}

static void item_tag(StrBuf *sb, const void *base, size_t i)
{
    const CTag *t = &((const CTag *)base)[i];
    sb_putc(sb, '(');
    put_str(sb, t->name);
    sb_printf(sb, ", %lld)", (long long)t->value);
}

static int cmp_keyints(const void *a, const void *b)
{
    return strcmp((*(const McKeyInts *const *)a)->key, (*(const McKeyInts *const *)b)->key);
}

static int cmp_keyint(const void *a, const void *b)
{
    const McKeyInt *x = *(const McKeyInt *const *)a, *y = *(const McKeyInt *const *)b;
    int c = strcmp(x->key, y->key);
    if (c) return c;
    return x->val < y->val ? -1 : x->val > y->val;
}

static void item_state(StrBuf *sb, const void *base, size_t i)
{
    const McState *s = ((McState *const *)base)[i];
    const McKeyInts **hs = NULL;
    sb_printf(sb, "((%lld, %lld), ", (long long)s->group, (long long)s->anim);
    put_strtuple(sb, &s->funcs);
    sb_puts(sb, ", ");
    put_strtuple(sb, &s->versions); /* tuple(sorted(s.versions)): the C set is sorted */
    sb_puts(sb, ", ");
    put_bool(sb, s->effect);
    sb_puts(sb, ", ");
    put_tuple(sb, s->tags.v, s->tags.n, item_tag);
    sb_puts(sb, ", ");
    /* tuple(sorted((k, tuple(h)) for k, h in s.hits.items())): the keys are unique, so the keys alone order them */
    if (s->hits.n) {
        hs = util_xmalloc(s->hits.n * sizeof *hs);
        for (size_t k = 0; k < s->hits.n; k++) hs[k] = &s->hits.v[k];
        qsort(hs, s->hits.n, sizeof *hs, cmp_keyints);
    }
    sb_putc(sb, '(');
    for (size_t k = 0; k < s->hits.n; k++) {
        if (k) sb_puts(sb, ", ");
        sb_putc(sb, '(');
        put_str(sb, hs[k]->key);
        sb_puts(sb, ", (");
        for (size_t q = 0; q < hs[k]->ids.n; q++) {
            if (q) sb_puts(sb, ", ");
            sb_printf(sb, "%lld", (long long)hs[k]->ids.v[q]);
        }
        sb_puts(sb, hs[k]->ids.n == 1 ? ",))" : "))");
    }
    sb_puts(sb, s->hits.n == 1 ? ",)" : ")");
    free(hs);
    sb_puts(sb, ", ");
    put_str(sb, s->stance);
    sb_puts(sb, ", ");
    put_bool(sb, s->vc_only);
    sb_putc(sb, ')');
}

static void item_hit(StrBuf *sb, const void *base, size_t i)
{
    const McHit *h = ((McHit *const *)base)[i];
    sb_printf(sb, "(%lld, ", (long long)h->atck_no);
    put_strtuple(sb, &h->versions);
    sb_puts(sb, ", ");
    put_bool(sb, h->effect);
    sb_puts(sb, ", ");
    put_bool(sb, h->variable_counter);
    sb_puts(sb, ", ");
    put_str(sb, h->stance);
    sb_puts(sb, ", ");
    put_bool(sb, h->vc_only);
    sb_putc(sb, ')');
}

static void item_timer(StrBuf *sb, const void *base, size_t i)
{
    const McTimer *t = ((McTimer *const *)base)[i];
    const McKeyInt **kv = NULL;
    sb_putc(sb, '(');
    put_str(sb, t->func);
    sb_printf(sb, ", %lld, ", (long long)t->line);
    put_str(sb, t->field_name);
    sb_puts(sb, ", (");
    if (t->values.n) {
        kv = util_xmalloc(t->values.n * sizeof *kv);
        for (size_t k = 0; k < t->values.n; k++) kv[k] = &t->values.v[k];
        qsort(kv, t->values.n, sizeof *kv, cmp_keyint);
    }
    for (size_t k = 0; k < t->values.n; k++) {
        if (k) sb_puts(sb, ", ");
        sb_putc(sb, '(');
        put_str(sb, kv[k]->key);
        sb_printf(sb, ", %lld)", (long long)kv[k]->val);
    }
    sb_puts(sb, t->values.n == 1 ? ",))" : "))");
    free(kv);
}

char *move_catalog_entry_signature(const McMove *m)
{
    StrBuf sb;
    sb_init(&sb);
    sb_putc(&sb, '(');
    put_str(&sb, m->name);
    sb_puts(&sb, ", ");
    put_str(&sb, m->kind);
    sb_puts(&sb, ", ");
    put_str(&sb, m->command);
    sb_puts(&sb, ", ");
    put_strtuple(&sb, &m->alt_commands);
    sb_puts(&sb, ", ");
    put_tuple(&sb, m->versions.v, m->versions.n, item_version);
    sb_puts(&sb, ", ");
    put_tuple(&sb, m->states.v, m->states.n, item_state);
    sb_puts(&sb, ", ");
    put_tuple(&sb, m->hits.v, m->hits.n, item_hit);
    sb_puts(&sb, ", ");
    put_tuple(&sb, m->timers.v, m->timers.n, item_timer);
    sb_puts(&sb, ", ");
    put_strtuple(&sb, &m->notes);
    sb_puts(&sb, ", ");
    put_bool(&sb, m->super_freeze);
    sb_puts(&sb, ", ");
    put_bool(&sb, m->hit_from_mark);
    sb_putc(&sb, ')');
    return sb_take(&sb);
}

/* ---- _form_moves ---- */

static McCommand default_command(void)
{
    McCommand c;
    c.notation = util_xstrdup("");
    c.pks = 3u;
    c.is_hyper = false;
    c.is_air = false;
    return c;
}

void move_catalog_form_moves(const McForms *cfg, const int64_t *sp_types, size_t ntypes, const McFormCmds *forms, McMakeFn make, void *ctx,
                             McMovePtrs *out)
{
    bool anywhere = false;
    VEC(size_t) present = {0};
    McMovePtrs derived = {0};
    StrList sigs = {0};
    for (size_t f = 0; f < cfg->forms.n && !anywhere; f++)
        for (size_t i = 0; i < ntypes; i++)
            if (move_catalog_commands_get(&forms[f].cmds, sp_types[i])) anywhere = true;
    for (size_t f = 0; f < cfg->forms.n; f++) {
        bool in = !anywhere;
        for (size_t i = 0; i < ntypes && !in; i++)
            if (move_catalog_commands_get(&forms[f].cmds, sp_types[i])) in = true;
        if (in) VEC_PUSH(&present, f);
    }
    for (size_t p = 0; p < present.n; p++) {
        const McFormCmds *fc = &forms[present.v[p]];
        const McCommand *cmd = NULL;
        McCommand def = default_command();
        StrList alts = {0};
        StrMap env;
        McMove *m;
        for (size_t i = 0; i < ntypes && !cmd; i++) cmd = move_catalog_commands_get(&fc->cmds, sp_types[i]);
        for (size_t i = 0; i < ntypes; i++) {
            StrList *a = move_catalog_alts_get((McAlts *)&fc->alts, sp_types[i]);
            if (a)
                for (size_t k = 0; k < a->n; k++) strlist_push(&alts, a->v[k]);
        }
        move_catalog_forms_env(cfg, cfg->forms.v[present.v[p]].id, &env);
        m = make(ctx, cmd ? cmd : &def, &alts, &env);
        smap_free(&env);
        strlist_free(&alts);
        move_catalog_command_free(&def);
        VEC_PUSH(&derived, m);
        {
            char *sig = move_catalog_entry_signature(m);
            bool have = false;
            for (size_t k = 0; k < sigs.n; k++)
                if (!strcmp(sigs.v[k], sig)) have = true;
            if (!have) strlist_push(&sigs, sig);
            free(sig);
        }
    }
    if (present.n == cfg->forms.n && sigs.n == 1) {
        VEC_PUSH(out, derived.v[0]);
        for (size_t p = 1; p < derived.n; p++) move_catalog_move_free(derived.v[p]);
    } else {
        for (size_t p = 0; p < present.n; p++) {
            const McFormInfo *fi = &cfg->forms.v[present.v[p]];
            McMove *m = derived.v[p];
            free(m->form);
            m->form = util_xstrdup(fi->id);
            set_str(&m->form_label, fi->name);
            if (present.n > 1 && strcmp(fi->id, cfg->default_form) != 0) {
                StrBuf sb;
                sb_init(&sb);
                sb_printf(&sb, "%s@%s", m->key, fi->id);
                free(m->key);
                m->key = sb_take(&sb);
            }
            VEC_PUSH(out, m);
        }
    }
    strlist_free(&sigs);
    VEC_FREE(&derived);
    VEC_FREE(&present);
}

/* ---- _add_unassigned ---- */

void move_catalog_actions_free(McActions *a)
{
    for (size_t i = 0; i < a->n; i++) {
        free(a->v[i].seq_name);
        free(a->v[i].comment);
    }
    VEC_FREE(a);
}

static McVersion all_versions(void)
{
    McVersion v;
    static const CVer combos[4] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    memset(&v, 0, sizeof v);
    v.key = util_xstrdup("*");
    v.label = util_xstrdup("All versions");
    for (int i = 0; i < 4; i++) VEC_PUSH(&v.combos, combos[i]);
    return v;
}

static bool claimed_has(const McCatalog *cat, int64_t g, int64_t a)
{
    for (size_t i = 0; i < cat->moves.n; i++)
        for (size_t k = 0; k < cat->moves.v[i]->states.n; k++)
            if (cat->moves.v[i]->states.v[k]->group == g && cat->moves.v[i]->states.v[k]->anim == a) return true;
    return false;
}

void move_catalog_add_unassigned(McCatalog *cat, const McAction *actions, size_t nactions)
{
    VEC(const McAction *) left = {0};
    McMove *mv;
    McVersion v;
    for (size_t i = 0; i < nactions; i++) {
        const McAction *a = &actions[i];
        if (a->group >= 21 && a->group <= 25 && !claimed_has(cat, a->group, a->anim)) VEC_PUSH(&left, a);
    }
    if (!left.n) {
        VEC_FREE(&left);
        return;
    }
    mv = move_catalog_move_new("__unassigned__", "Unassigned special / super / effect states");
    set_str(&mv->kind, "Other");
    v = all_versions();
    VEC_PUSH(&mv->versions, v);
    for (size_t i = 0; i < left.n; i++) {
        const McAction *a = left.v[i];
        const ConstIdNameDesc *gi = constants_anim_group_by_id(a->group);
        char *label = util_xstrdup("");
        char *first = util_xstrdup("");
        McState *st;
        if (a->comment && a->comment[0]) {
            StrList lines = util_py_splitlines(a->comment, false);
            if (!lines.n) util_die("_add_unassigned: list index out of range (IndexError)");
            free(first);
            first = util_py_strip(lines.v[0]);
            strlist_free(&lines);
        }
        if (first[0]) {
            const char *colon = strchr(first, ':');
            char *after = colon ? util_py_strip(colon + 1) : util_xstrdup("");
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "%s %lld: %s", gi ? gi->name : "", (long long)a->anim, after);
            free(label);
            label = util_py_strip(sb.s);
            sb_free(&sb);
            free(after);
        }
        st = move_catalog_state_new(a->group, a->anim);
        if (label[0]) {
            set_str(&st->label, label);
        } else {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "%s #%lld (no known owner)", gi ? gi->name : "Grp", (long long)a->anim);
            free(st->label);
            st->label = sb_take(&sb);
        }
        VEC_PUSH(&mv->states, st);
        free(label);
        free(first);
    }
    VEC_PUSH(&cat->moves, mv);
    VEC_FREE(&left);
}

/* ---- build_catalog ---- */

typedef struct {
    const McSrc *src;
    const McDefs *defs;
    const McSpTable *table;
    const char *fname;
    const int64_t *sp_types;
    size_t ntypes;
    const char *const *roots;
    size_t nroots;
    bool strength_versions;
} MakeCtx;

/* The move's override `"strength_versions": true` (overrides["moves"][fname]): the catalog gives the move its versions by the
 * button's strength (atck_level), which it otherwise does only when the fighter's own routines read atck_level or atck_pk (see
 * move_catalog_derive_move). It is for a move whose strength only a shot it starts reads: Blackheart's Inferno, whose fiends
 * gather 160 px ahead for a light punch and at the target's x for a heavy one (src/shl35_03.c:147-155), with atck_level set from
 * the button by com_sw_set (src/pl_com.c:1388-1389). The walk does not follow that shot (it starts through shl35_03_start, not a
 * `_set` call). */
static bool strength_versions_of(const PyJson *data, const char *fname)
{
    const PyJson *moves = data && pyjson_type(data) == PYJSON_OBJECT ? pyjson_obj_get(data, "moves") : NULL;
    const PyJson *mo = moves && pyjson_type(moves) == PYJSON_OBJECT ? pyjson_obj_get(moves, fname) : NULL;
    const PyJson *v = mo && pyjson_type(mo) == PYJSON_OBJECT ? pyjson_obj_get(mo, "strength_versions") : NULL;
    return v && pyjson_type(v) == PYJSON_BOOL && pyjson_get_bool(v);
}

static bool sp_is_hyper(const McDefs *defs, const int64_t *sp_types, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        const McDefRow *r = move_catalog_src_def_row(&defs->sp_by_value, sp_types[i]);
        char *low = ascii_lower(r ? r->cmt : "");
        bool h = strstr(low, "(hyper)") != NULL;
        free(low);
        if (h) return true;
    }
    return false;
}

/* make(cmd, alt_list, form_env) */
static McMove *make_move(void *vctx, const McCommand *cmd, const StrList *alts, const StrMap *form_env)
{
    const MakeCtx *c = vctx;
    McMove *move = NULL;
    const char *err = NULL;
    if (!move_catalog_derive_move(c->fname, c->roots, c->nroots, c->src, c->defs, c->sp_types, c->ntypes, cmd, form_env,
                                  c->strength_versions, &move, &err))
        util_die("build_catalog: _derive_move(%s) raised %s; the Python turns it into a note with the exception's message, which the C "
                 "does not model",
                 c->fname, err ? err : "an exception");
    if (!move->name[0]) move_catalog_name_move(move, c->defs, &c->table->cmts);
    if (strcmp(move->kind, "Hyper") != 0) set_str(&move->kind, sp_is_hyper(c->defs, c->sp_types, c->ntypes) ? "Hyper" : "Special");
    move_catalog_name_move(move, c->defs, &c->table->cmts);
    strlist_free(&move->alt_commands);
    for (size_t i = 0; i < alts->n; i++) strlist_push(&move->alt_commands, alts->v[i]);
    move_catalog_label_states(move);
    move_catalog_label_hits(move);
    return move;
}

typedef struct {
    const StrList *reach;      /* reach[fid] */
    const StrList *anywhere;   /* read_anywhere */
} IncludeCtx;

static bool include_fn(void *vctx, const char *name)
{
    const IncludeCtx *c = vctx;
    return move_catalog_strset_has(c->reach, name) || !move_catalog_strset_has(c->anywhere, name);
}

typedef struct {
    const char *stripped;
    const McDefs *defs;
} ComparedCtx;

static bool compared_fn(void *vctx, int64_t t)
{
    const ComparedCtx *c = vctx;
    return move_catalog_sp_type_compared(c->stripped, c->defs, t);
}

/* A move routine of the special table that s_plXX.c names but does not define (Morrigan's Mirror Image,
 * pl03_sp_mirror_move, is in pls03_mirror.c) is looked for in the character's other files, src/plsXX_*.c. The file that
 * defines it lends src its functions that src lacks, so the move's walk reaches its states; the functions keep the
 * line numbers of their own file. */
static void borrow_move_routines(McSrc *src, const char *root, int char_id, const McSpTable *table)
{
    StrList missing = {0}, files;
    char pat[32], *dir;
    for (size_t r = 0; r < table->rows.n; r++)
        for (size_t i = 0; i < table->rows.v[r].n; i++) {
            const char *nm = table->rows.v[r].v[i];
            if (!smap_get(&src->funcs, nm, NULL) && !move_catalog_strset_has(&missing, nm)) move_catalog_strset_add(&missing, nm);
        }
    if (!missing.n) return;
    dir = util_path_join(root, "src");
    snprintf(pat, sizeof pat, "pls%02x_*.c", (unsigned)char_id);
    files = util_list_dir(dir, pat);
    for (size_t f = 0; f < files.n && missing.n; f++) {
        char *path = util_path_join(dir, files.v[f]);
        McSrc *other = move_catalog_src_load(path);
        bool lends = false;
        free(path);
        if (!other) continue;
        for (size_t i = 0; i < missing.n && !lends; i++) lends = smap_get(&other->funcs, missing.v[i], NULL);
        if (lends) {
            StrList names = {0};
            size_t it = 0;
            const char *key;
            SmapVal val;
            while (smap_next(&other->funcs, &it, &key, &val))
                if (!smap_get(&src->funcs, key, NULL)) strlist_push(&names, key);
            for (size_t i = 0; i < names.n; i++) {
                smap_get(&other->funcs, names.v[i], &val);
                smap_set(&src->funcs, names.v[i], val);
                smap_del(&other->funcs, names.v[i]);
            }
            for (size_t i = 0; i < missing.n;)
                if (smap_get(&src->funcs, missing.v[i], NULL)) {
                    free(missing.v[i]);
                    missing.v[i] = missing.v[--missing.n];
                } else i++;
            strlist_free(&names);
        }
        move_catalog_src_free(other);
    }
    strlist_free(&files);
    strlist_free(&missing);
    free(dir);
}

McCatalog *move_catalog_build_catalog(const char *root, int char_id, const McActions *actions, bool use_overrides, const PyJson *overrides,
                                      const char *override_dir, char **err)
{
    McDefs *defs = move_catalog_src_parse_defs(root, char_id);
    McCatalog *cat = move_catalog_catalog_new(char_id);
    McForms *cfg = NULL;
    PyJson *loaded = NULL;
    const PyJson *ovr = NULL;
    McSrc *src;
    char rel[64], *path;
    *err = NULL;
    for (size_t i = 0; i < defs->at_by_value.n; i++) {
        McIntStr a, b;
        a.key = b.key = defs->at_by_value.v[i].value;
        a.val = util_xstrdup(defs->at_by_value.v[i].sym);
        b.val = util_xstrdup(defs->at_by_value.v[i].cmt);
        VEC_PUSH(&cat->hit_names, a);
        VEC_PUSH(&cat->hit_notes, b);
    }
    if (use_overrides) {
        if (overrides) {
            cfg = move_catalog_parse_forms(overrides);
            ovr = overrides;
        } else {
            loaded = move_catalog_load_overrides(override_dir, char_id);
            cfg = move_catalog_parse_forms(loaded);
            ovr = loaded;
        }
    }
    cat->forms = cfg;
    snprintf(rel, sizeof rel, "src/s_pl%02x.c", (unsigned)char_id);
    path = util_path_join(root, rel);
    src = move_catalog_src_load(path);
    if (src) {
        char *raw = util_read_text(path);
        McSpTable table;
        McAlts alt_cmds = {0};
        McCommandMap commands;
        McFormReachVec reach = {0};
        StrList anywhere = {0};
        McFormCmds *fcs = NULL;
        ComparedCtx cc;
        if (!raw) util_die("build_catalog: cannot read %s", path);
        table = move_catalog_parse_sp_table(raw, src->stripped);
        free(raw);
        borrow_move_routines(src, root, char_id, &table);
        commands = move_catalog_parse_commands(src->stripped, defs, &src->funcs, &alt_cmds, NULL, NULL);
        cc.stripped = src->stripped;
        cc.defs = defs;
        if (cfg) {
            const char *werr = NULL;
            if (!move_catalog_form_reach(src, defs, cfg, char_id, &reach, &werr)) {
                StrBuf sb;
                sb_init(&sb);
                sb_puts(&sb, werr ? werr : "Exception");
                *err = sb_take(&sb);
                move_catalog_commands_free(&commands);
                move_catalog_alts_free(&alt_cmds);
                move_catalog_sp_table_free(&table);
                move_catalog_src_free(src);
                free(path);
                pyjson_free(loaded);
                move_catalog_src_defs_free(defs);
                move_catalog_catalog_free(cat);
                return NULL;
            }
            for (size_t f = 0; f < reach.n; f++)
                for (size_t k = 0; k < reach.v[f].names.n; k++) move_catalog_strset_add(&anywhere, reach.v[f].names.v[k]);
            fcs = util_xcalloc(cfg->forms.n ? cfg->forms.n : 1, sizeof *fcs);
            for (size_t f = 0; f < cfg->forms.n; f++) {
                IncludeCtx ic;
                ic.reach = &reach.v[f].names;
                ic.anywhere = &anywhere;
                fcs[f].fid = cfg->forms.v[f].id;
                fcs[f].cmds = move_catalog_parse_commands(src->stripped, defs, &src->funcs, &fcs[f].alts, include_fn, &ic);
            }
        }
        if (table.rows.n) {
            const StrList *row0 = &table.rows.v[0];
            StrList order = {0};
            for (size_t i = 0; i < row0->n; i++) {
                bool have = false;
                for (size_t k = 0; k < order.n && !have; k++)
                    if (!strcmp(order.v[k], row0->v[i])) have = true;
                if (!have) strlist_push(&order, row0->v[i]);
            }
            for (size_t o = 0; o < order.n; o++) {
                const char *fname = order.v[o];
                McIntVec sp_types = {0};
                StrList roots = {0};
                MakeCtx mc;
                for (size_t i = 0; i < row0->n; i++)
                    if (!strcmp(row0->v[i], fname)) VEC_PUSH(&sp_types, (int64_t)i);
                strlist_push(&roots, fname);
                for (size_t r = 1; r < table.rows.n; r++) {
                    const StrList *extra = &table.rows.v[r];
                    for (size_t i = 0; i < sp_types.n; i++) {
                        int64_t t = sp_types.v[i];
                        bool have = false;
                        if (t >= (int64_t)extra->n || !strcmp(extra->v[t], fname)) continue;
                        for (size_t k = 0; k < roots.n && !have; k++)
                            if (!strcmp(roots.v[k], extra->v[t])) have = true;
                        if (!have) strlist_push(&roots, extra->v[t]);
                    }
                }
                mc.src = src;
                mc.defs = defs;
                mc.table = &table;
                mc.fname = fname;
                mc.sp_types = sp_types.v;
                mc.ntypes = sp_types.n;
                mc.roots = (const char *const *)roots.v;
                mc.nroots = roots.n;
                mc.strength_versions = strength_versions_of(ovr, fname);
                if (!cfg) {
                    const McCommand *first = NULL;
                    McCommand def = default_command(), cmd;
                    StrList alt_list = {0};
                    VEC(McTwinOther) others = {0};
                    for (size_t i = 0; i < sp_types.n && !first; i++) first = move_catalog_commands_get(&commands, sp_types.v[i]);
                    for (size_t i = 0; i < sp_types.n; i++) {
                        StrList *a = move_catalog_alts_get(&alt_cmds, sp_types.v[i]);
                        if (a)
                            for (size_t k = 0; k < a->n; k++) strlist_push(&alt_list, a->v[k]);
                    }
                    for (size_t i = 0; i < sp_types.n; i++) {
                        const McCommand *c = move_catalog_commands_get(&commands, sp_types.v[i]);
                        if (c) {
                            McTwinOther t;
                            t.sp_type = sp_types.v[i];
                            t.cmd = c;
                            VEC_PUSH(&others, t);
                        }
                    }
                    cmd = move_catalog_twin_commands(first ? first : &def, others.v, others.n, &alt_list, compared_fn, &cc);
                    VEC_PUSH(&cat->moves, make_move(&mc, &cmd, &alt_list, NULL));
                    move_catalog_command_free(&cmd);
                    move_catalog_command_free(&def);
                    strlist_free(&alt_list);
                    VEC_FREE(&others);
                } else {
                    move_catalog_form_moves(cfg, sp_types.v, sp_types.n, fcs, make_move, &mc, &cat->moves);
                }
                VEC_FREE(&sp_types);
                strlist_free(&roots);
            }
            strlist_free(&order);
        }
        if (fcs) {
            for (size_t f = 0; f < cfg->forms.n; f++) {
                move_catalog_commands_free(&fcs[f].cmds);
                move_catalog_alts_free(&fcs[f].alts);
            }
            free(fcs);
        }
        strlist_free(&anywhere);
        move_catalog_form_reach_free(&reach);
        move_catalog_commands_free(&commands);
        move_catalog_alts_free(&alt_cmds);
        move_catalog_sp_table_free(&table);
        move_catalog_src_free(src);
    }
    free(path);
    pyjson_free(loaded);
    if (use_overrides && !move_catalog_apply_overrides(cat, override_dir, char_id, overrides, err)) {
        move_catalog_src_defs_free(defs);
        move_catalog_catalog_free(cat);
        return NULL;
    }
    if (actions) move_catalog_add_unassigned(cat, actions->v, actions->n);
    move_catalog_src_defs_free(defs);
    return cat;
}
