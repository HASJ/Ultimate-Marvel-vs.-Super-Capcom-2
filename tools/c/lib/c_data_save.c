/* c_data_save.c: the _fmt_* helpers and the writers of data/hit_XX.c, frame_boxXX.c, hit_dtXX.c and char_XX.c from
 * c_data.py. Each writer builds the text of "\n".join(lines) and writes it with cd_write_text (the line ends its file has now; LF for a new file). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "c_data_priv.h"
#include "constants.h"

/* ---- the _fmt_* helpers ---- */

/* " | ".join(parts), malloc'ed; the list is freed */
static char *join_parts(StrList *parts)
{
    char *s = strlist_join(parts, " | ");
    strlist_free(parts);
    return s;
}

static void push_hex(StrList *l, const char *prefix, int64_t v, int width)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, prefix);
    cd_sb_hex(&sb, v, width);
    strlist_push(l, sb.s);
    sb_free(&sb);
}

static void push_int(StrList *l, int64_t v)
{
    char buf[32];
    snprintf(buf, sizeof buf, "%lld", (long long)v);
    strlist_push(l, buf);
}

char *c_data_fmt_damage_type(int64_t v)
{
    int64_t dm = v & 0x1F;
    StrList parts = {0};
    if (dm == 0) strlist_push(&parts, "ZU");
    else if (dm == 1) strlist_push(&parts, "BU_O");
    else if (dm == 4) strlist_push(&parts, "AS");
    else push_int(&parts, dm);
    if (v & 0x40) strlist_push(&parts, "NO_VEC");
    if (v & 0x80) strlist_push(&parts, "NO_ZU");
    if (v & 0x20) strlist_push(&parts, "FLY_SCREEN");
    return join_parts(&parts);
}

char *c_data_fmt_atck_kind(int64_t v)
{
    int64_t guard = v & 0x0F, extra;
    StrList parts = {0};
    if (guard == 0 || guard == 2 || guard == 4 || guard == 8) {
        if (guard != 0 || v == 0) strlist_push(&parts, guard == 0 ? "A_NOM" : guard == 2 ? "A_HI" : guard == 4 ? "A_LO" : "A_GUARD_NG");
    } else push_hex(&parts, "0x", guard, 2);
    if (v & 0x10) strlist_push(&parts, "A_SPECIAL");
    if (v & 0x20) strlist_push(&parts, "A_HYPER");
    extra = v & 0xC0;
    if (extra) push_hex(&parts, "0x", extra, 2);
    if (parts.n == 0) {
        strlist_free(&parts);
        return util_xstrdup("0");
    }
    return join_parts(&parts);
}

char *c_data_fmt_damage_kind(int64_t v)
{
    int64_t hi = v & 0xF0, lo = v & 0x0F, elem;
    StrList parts = {0};
    const char *k = NULL;
    switch (hi) {
    case 0x10: k = "K_S"; break;
    case 0x20: k = "K_M"; break;
    case 0x30: k = "K_L"; break;
    case 0x90: k = "K_LS"; break;
    case 0xA0: k = "K_LM"; break;
    case 0xB0: k = "K_LL"; break;
    default: break;
    }
    if (k) strlist_push(&parts, k);
    else if (hi) push_hex(&parts, "0x", hi, 2);
    if (lo & 0x08) strlist_push(&parts, "K_BACK_MAX");
    elem = lo & 0x07;
    if (elem) push_int(&parts, elem);
    if (parts.n == 0) {
        strlist_free(&parts);
        return util_xstrdup("0");
    }
    return join_parts(&parts);
}

static char *dec_str(int64_t v)
{
    char buf[32];
    snprintf(buf, sizeof buf, "%lld", (long long)v);
    return util_xstrdup(buf);
}

char *c_data_fmt_hit_mark(int64_t v)
{
    return v == 0 ? util_xstrdup("MARK_N1") : v == 1 ? util_xstrdup("MARK_N2") : v == 2 ? util_xstrdup("MARK_N3") : dec_str(v);
}

char *c_data_fmt_score(int64_t v)
{
    return v == 4 ? util_xstrdup("SC100") : v == 8 ? util_xstrdup("SC200") : v == 12 ? util_xstrdup("SC300") : dec_str(v);
}

char *c_data_fmt_hit_se(int64_t v)
{
    switch (v) {
    case 5: return util_xstrdup("SD_NOR_S");
    case 6: return util_xstrdup("SD_NOR_M");
    case 7: return util_xstrdup("SD_NOR_L");
    case 9: return util_xstrdup("SD_KIK_S");
    case 10: return util_xstrdup("SD_KIK_M");
    case 11: return util_xstrdup("SD_KIK_L");
    default: return dec_str(v);
    }
}

char *c_data_fmt_hit_flag(int64_t v)
{
    static const struct {
        int bit;
        const char *sym;
    } bits[] = {{0x02, "NO_CHIP"},  {0x04, "NO_WEIGHT"},   {0x08, "NO_SCALE"},      {0x10, "NO_COMBO"},
                {0x20, "NO_KO"},    {0x40, "BLACK_COMBO"}, {0x80, "AERIAL_FINISH"}};
    StrList parts = {0};
    int64_t rem;
    if (v == 0) return util_xstrdup("0");
    for (size_t i = 0; i < sizeof bits / sizeof bits[0]; i++)
        if (v & bits[i].bit) strlist_push(&parts, bits[i].sym);
    rem = v & 0x01;
    if (rem) push_hex(&parts, "0x", rem, 2);
    if (parts.n == 0) {
        strlist_free(&parts);
        return util_xstrdup("0");
    }
    return join_parts(&parts);
}

char *c_data_fmt_cpu_ans(int64_t v)
{
    return v == 0 ? util_xstrdup("YK_GD030") : v == 1 ? util_xstrdup("YK_GD060") : dec_str(v);
}

char *c_data_fmt_cg_byte_hex(int64_t v)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, "0x");
    cd_sb_hex(&sb, v & 0xFF, 2);
    return sb_take(&sb);
}

char *c_data_fmt_end_flag(int64_t v)
{
    StrList parts = {0};
    if (v == 0) return util_xstrdup("0");
    if (v == 0x80) return util_xstrdup("END_OF_DATA");
    if (v & 0x80) strlist_push(&parts, "END_OF_DATA");
    if (v & 0x7F) push_hex(&parts, "0x", v & 0x7F, 2);
    return join_parts(&parts);
}

char *c_data_fmt_atck_phase(int64_t v)
{
    StrList parts = {0};
    int64_t rem;
    if (v == 0) return util_xstrdup("0");
    if (v & 0x80) strlist_push(&parts, "ATK");
    if (v & 0x40) strlist_push(&parts, "ATE");
    if (v & 0x20) strlist_push(&parts, "CG_ATCK_NG");
    rem = v & 0x1F;
    if (rem) {
        if (rem < 10) push_int(&parts, rem);
        else push_hex(&parts, "0x", rem, 2);
    }
    return join_parts(&parts);
}

char *c_data_fmt_se(int64_t v)
{
    StrBuf sb;
    if (v == 0) return util_xstrdup("0");
    sb_init(&sb);
    if (v & 0x80) {
        int64_t lo = v & 0x7F;
        if (lo) {
            sb_puts(&sb, "0x");
            cd_sb_hex(&sb, lo, 2);
            sb_puts(&sb, " | CSE");
        } else sb_puts(&sb, "CSE");
    } else {
        sb_puts(&sb, "0x");
        cd_sb_hex(&sb, v, 2);
    }
    return sb_take(&sb);
}

/* ---- the writers ---- */

/* the first line of every writer: the name line, "(character XX): what" */
static void put_name_line(StrBuf *o, const CharSourceData *d, const char *what)
{
    char buf[32];
    sb_printf(o, "/* %s (character ", c_data_char_name(d->char_id, buf, sizeof buf));
    cd_sb_hex(o, d->char_id, 2);
    sb_printf(o, "): %s\n", what);
}

/* the header comment of hit_XX.c, frame_boxXX.c and hit_dtXX.c: the file's own text when c_data_load_character kept
   one (the explanation of its columns), else the fixed name line and "Edited by Move Property Editor" */
static void put_header(StrBuf *o, const CharSourceData *d, const char *kept, const char *what)
{
    if (kept && *kept) {
        sb_printf(o, "/*%s*/\n", kept);
        return;
    }
    put_name_line(o, d, what);
    sb_puts(o, "   Edited by Move Property Editor (mvc2-naomi-dc/tools/move_editor). */\n");
}

static char *write_file(const char *root, const char *prefix, const CharSourceData *d, const StrBuf *o)
{
    StrBuf name;
    char *path;
    sb_init(&name);
    sb_printf(&name, "data/%s", prefix);
    cd_sb_hex(&name, d->char_id, 2);
    sb_puts(&name, ".c");
    path = cd_join(root, name.s);
    sb_free(&name);
    cd_write_text(path, o->s);
    return path;
}

char *c_data_save_hit_c(const char *root, const CharSourceData *d)
{
    StrBuf o;
    char *path;
    static const char *const st_names[4] = {"PUSH_BOX+STANCE_STAND", "PUSH_BOX+STANCE_CROUCH", "PUSH_BOX+STANCE_AIR", "PUSH_BOX+STANCE_DOWN"};
    sb_init(&o);
    put_header(&o, d, d->hit_header, "the boxes (HIT_BOX, 8 bytes).");
    sb_puts(&o, "#include \"player.h\"\n");
    sb_puts(&o, "\n");
    sb_puts(&o, "const HIT_BOX hit_");
    cd_sb_hex(&o, d->char_id, 2);
    sb_puts(&o, "[] = {\n");
    sb_puts(&o, "\t/*    x     w     y     h */\n");
    for (size_t i = 0; i < d->hit_boxes.n; i++) {
        const HitBox *b = &d->hit_boxes.v[i];
        sb_puts(&o, "\t{ ");
        cd_sb_int_w(&o, b->x, 4);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, b->w, 4);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, b->y, 4);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, b->h, 4);
        sb_printf(&o, " },\t/* %zu", i);
        if (CONST_PUSH_BOX_BASE <= (int64_t)i && (int64_t)i < CONST_PUSH_BOX_BASE + 4) sb_printf(&o, " (%s)", st_names[i - CONST_PUSH_BOX_BASE]);
        sb_puts(&o, " */\n");
    }
    sb_puts(&o, "};\n");
    path = write_file(root, "hit_", d, &o);
    sb_free(&o);
    return path;
}

/* fmt_b of save_frame_box_c, in the pool */
static char *fmt_b(int64_t val, bool is_atck2, bool is_body3)
{
    int64_t u = val & 0xFFFF;
    StrBuf sb;
    sb_init(&sb);
    if (is_atck2 && (u & 0x8000)) {
        sb_printf(&sb, "0x8000 | %lld", (long long)(u & CONST_BOX_MASK));
    } else if (is_body3 && (u & 0xE000)) {
        sb_puts(&sb, "0x");
        cd_sb_hex(&sb, u & 0xE000, 4);
        sb_printf(&sb, " | %lld", (long long)(u & CONST_BOX_MASK));
    } else if (u >= 0x8000) {
        sb_puts(&sb, "0x");
        cd_sb_hex(&sb, u, 4);
    } else cd_sb_int(&sb, u);
    return cd_tmp(sb_take(&sb));
}

char *c_data_save_frame_box_c(const char *root, const CharSourceData *d)
{
    StrBuf o;
    char *path;
    sb_init(&o);
    put_header(&o, d, d->frame_box_header, "the frame boxes (FRAME_BOX, 16 bytes).");
    sb_puts(&o, "#include \"player.h\"\n");
    sb_puts(&o, "\n");
    sb_puts(&o, "const FRAME_BOX frame_box_");
    cd_sb_hex(&o, d->char_id, 2);
    sb_puts(&o, "[] = {\n");
    sb_puts(&o, "\t/* atck         atck2  body0  body1  body2         body3  catch  catch2 */\n");
    for (size_t i = 0; i < d->frame_boxes.n; i++) {
        const FrameBox *fb = &d->frame_boxes.v[i];
        size_t mk = cd_mark();
        sb_puts(&o, "\t{ ");
        cd_sb_rjust(&o, fmt_b(fb->atck_box, false, false), 4);
        sb_puts(&o, ", ");
        cd_sb_rjust(&o, fmt_b(fb->atck_box2, true, false), 12);
        sb_puts(&o, ", ");
        cd_sb_rjust(&o, fmt_b(fb->body_box0, false, false), 5);
        sb_puts(&o, ", ");
        cd_sb_rjust(&o, fmt_b(fb->body_box1, false, false), 5);
        sb_puts(&o, ", ");
        cd_sb_rjust(&o, fmt_b(fb->body_box2, false, false), 5);
        sb_puts(&o, ", ");
        cd_sb_rjust(&o, fmt_b(fb->body_box3, false, true), 12);
        sb_puts(&o, ", ");
        cd_sb_rjust(&o, fmt_b(fb->catch_box, false, false), 5);
        sb_puts(&o, ", ");
        cd_sb_rjust(&o, fmt_b(fb->catch_box2, false, false), 6);
        sb_printf(&o, " },\t/* %zu */\n", i);
        cd_release(mk);
    }
    sb_puts(&o, "};\n");
    path = write_file(root, "frame_box", d, &o);
    sb_free(&o);
    return path;
}

/* append f"{s:>Ns}" for a malloc'ed s, then free it */
static void put_rjust_free(StrBuf *o, char *s, size_t width)
{
    cd_sb_rjust(o, s, width);
    free(s);
}

char *c_data_save_hit_dt_c(const char *root, const CharSourceData *d)
{
    StrBuf o;
    char *path;
    int64_t last_nonempty = 0, write_count;
    sb_init(&o);
    put_header(&o, d, d->hit_dt_header, "the attacks (HIT_DATA, 0x1c bytes).");
    sb_puts(&o, "#include \"player.h\"\n");
    sb_puts(&o, "#include \"hit_equ.h\"\n");
    sb_puts(&o, "\n");
    sb_puts(&o, "const HIT_DATA hit_dt_");
    cd_sb_hex(&o, d->char_id, 2);
    sb_puts(&o, "[] = {\n");
    sb_puts(&o,
            "\t/* dmg                   type          kind      elem  piyo  stop  sand  sleep   vec  pow  range     mark  score        se  shc  jug  box  "
            "box2                     flag  13  guard  15  catch  abyss  cnt    answer        1a */\n");
    for (size_t i = 0; i < d->hit_data.n; i++)
        if (!c_data_hit_data_is_empty(&d->hit_data.v[i])) last_nonempty = (int64_t)i;
    write_count = d->orig_hit_dt_count > last_nonempty + 1 ? d->orig_hit_dt_count : last_nonempty + 1;
    for (int64_t i = 0; i < write_count; i++) {
        const HitData *hd;
        size_t mk = cd_mark();
        char *cmt;
        char idhex[32];
        StrBuf cs;
        if (i >= (int64_t)d->hit_data.n) util_die("IndexError: hit_data[%lld]", (long long)i);
        hd = &d->hit_data.v[i];
        cd_comment_check("hit data", d->char_id, hd->comment);
        snprintf(idhex, sizeof idhex, "%02llx", (long long)i);
        sb_init(&cs);
        {
            /* cmt = hd.comment if hd.comment else f"{i:02x}"; then "{i:02x}: " is put in front when it does not start with {i:02x} */
            const char *base = hd->comment && *hd->comment ? hd->comment : idhex;
            bool starts = true;
            for (size_t k = 0; idhex[k]; k++)
                if (base[k] == '\0' || (base[k] | 0x20) != idhex[k]) {
                    /* str.lower() of the comment against the digits and letters of the index */
                    char c = base[k];
                    if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
                    if (c != idhex[k]) {
                        starts = false;
                        break;
                    }
                }
            if (!starts) sb_printf(&cs, "%s: ", idhex);
            sb_puts(&cs, base);
        }
        cmt = cd_tmp(sb_take(&cs));
        if (c_data_hit_data_is_empty(hd)) {
            sb_printf(&o, "\t{ 0 },\t/* %s */\n", cmt);
            cd_release(mk);
            continue;
        }
        sb_puts(&o, "\t{ ");
        cd_sb_int_w(&o, hd->damage, 3);
        sb_puts(&o, ", ");
        put_rjust_free(&o, c_data_fmt_damage_type(hd->damage_type), 21);
        sb_puts(&o, ", ");
        put_rjust_free(&o, c_data_fmt_atck_kind(hd->atck_kind), 12);
        sb_puts(&o, ", ");
        put_rjust_free(&o, c_data_fmt_damage_kind(hd->damage_kind), 10);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->piyo, 4);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->hit_stop, 4);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->sandbag_time, 4);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->sleep_time, 5);
        sb_puts(&o, ", 0x");
        cd_sb_hex(&o, hd->vector & 0xFF, 2);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->power, 3);
        sb_puts(&o, ", 0x");
        cd_sb_hex(&o, hd->atck_range, 2);
        sb_puts(&o, ", ");
        put_rjust_free(&o, c_data_fmt_hit_mark(hd->hit_mark), 7);
        sb_puts(&o, ", ");
        put_rjust_free(&o, c_data_fmt_score(hd->score), 5);
        sb_puts(&o, ", ");
        put_rjust_free(&o, c_data_fmt_hit_se(hd->hit_se), 8);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->shc, 3);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->jug, 3);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->range_box, 3);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->range_box2, 4);
        sb_puts(&o, ", ");
        put_rjust_free(&o, c_data_fmt_hit_flag(hd->hit_flag), 25);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->unk_13, 2);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->guard_time, 5);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->unk_15, 2);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->catch_ng_time, 5);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->abyss_jug, 5);
        sb_puts(&o, ", ");
        cd_sb_int_w(&o, hd->hit_cnt, 3);
        sb_puts(&o, ", ");
        put_rjust_free(&o, c_data_fmt_cpu_ans(hd->cpu_answer_no), 8);
        sb_puts(&o, ", { ");
        cd_sb_int(&o, hd->unk_1a_0);
        sb_puts(&o, ", ");
        cd_sb_int(&o, hd->unk_1a_1);
        sb_printf(&o, " } },\t/* %s */\n", cmt);
        cd_release(mk);
    }
    sb_puts(&o, "};\n");
    path = write_file(root, "hit_dt", d, &o);
    sb_free(&o);
    return path;
}

/* the lines of the extern declarations: chunks of n names, "prefix" first and a tab after */
static void put_extern_chunks(StrBuf *o, const StrList *chunks, size_t n)
{
    for (size_t i = 0; i < chunks->n; i += n) {
        bool last = i + n >= chunks->n;
        size_t end = i + n < chunks->n ? i + n : chunks->n;
        sb_puts(o, i == 0 ? "extern const Sint32 " : "\t");
        for (size_t k = i; k < end; k++) {
            if (k > i) sb_puts(o, ", ");
            sb_puts(o, chunks->v[k]);
        }
        sb_puts(o, last ? ";\n" : ",\n");
    }
}

/* f"{x:>Nd}"-like pieces of a CG_FRAME row */
static void put_end_flag(StrBuf *o, int64_t v, size_t width)
{
    char *s = c_data_fmt_end_flag(v);
    cd_sb_rjust(o, s, width);
    free(s);
}

char *c_data_save_char_c(const char *root, const CharSourceData *d)
{
    StrBuf o;
    char *path;
    StrList seq_chunks = {0}, tbl_chunks = {0};
    sb_init(&o);
    if (d->header_comment && *d->header_comment) sb_printf(&o, "/*%s*/\n", d->header_comment);
    else {
        char buf[32];
        sb_printf(&o, "/* %s (character ", c_data_char_name(d->char_id, buf, sizeof buf));
        cd_sb_hex(&o, d->char_id, 2);
        sb_puts(&o, "): the animations. */\n");
    }
    sb_puts(&o, "#include \"player.h\"\n");
    sb_puts(&o, "#include \"char_tbl.h\"\n");
    sb_puts(&o, "\n");

    for (size_t i = 0; i < d->decl_order.n; i++) {
        const DeclEntry *e = &d->decl_order.v[i];
        StrBuf c;
        sb_init(&c);
        if (e->is_tbl) {
            sb_printf(&c, "*const %s[]", e->name);
            strlist_push(&tbl_chunks, c.s);
        } else {
            sb_printf(&c, "%s[]", e->name);
            strlist_push(&seq_chunks, c.s);
        }
        sb_free(&c);
    }
    put_extern_chunks(&o, &seq_chunks, 6);
    put_extern_chunks(&o, &tbl_chunks, 5);
    strlist_free(&seq_chunks);
    strlist_free(&tbl_chunks);
    sb_puts(&o, "\n");

    sb_puts(&o, "/* the sprites' sizes and turns, by a frame's zoom number */\n");
    sb_puts(&o, "const SPR_PRM spr_prm_");
    cd_sb_hex(&o, d->char_id, 2);
    sb_printf(&o, "[%zu] = {\n", d->spr_prm.n);
    for (size_t i = 0; i < d->spr_prm.n; i++) {
        sb_puts(&o, "\t{ ");
        for (int k = 0; k < 8; k++) {
            int64_t v = d->spr_prm.v[i].row[k];
            StrBuf t;
            sb_init(&t);
            cd_sb_int(&t, (k == 3 || k == 4) ? c_data_to_s16(v) : v);
            if (k) sb_puts(&o, ", ");
            cd_sb_rjust(&o, t.s, 4);
            sb_free(&t);
        }
        sb_puts(&o, " },\n");
    }
    sb_puts(&o, "};\n");
    sb_puts(&o, "\n");

    sb_puts(&o, "/* the groups */\n");
    sb_puts(&o, "const Sint32 *const *const char_tbl_");
    cd_sb_hex(&o, d->char_id, 2);
    sb_puts(&o, "[] = {\n");
    for (size_t i = 0; i < d->char_tbl.n; i += 6) {
        size_t end = i + 6 < d->char_tbl.n ? i + 6 : d->char_tbl.n;
        sb_puts(&o, "\t");
        for (size_t k = i; k < end; k++) {
            if (k > i) sb_puts(&o, ", ");
            sb_puts(&o, d->char_tbl.v[k]);
        }
        sb_puts(&o, ",\n");
    }
    sb_puts(&o, "};\n");
    sb_puts(&o, "\n");

    for (size_t i = 0; i < d->decl_order.n; i++) {
        const DeclEntry *e = &d->decl_order.v[i];
        SmapVal sv;
        if (e->is_tbl) {
            const StrList *ptrs;
            if (!smap_get(&d->group_tables, e->name, &sv)) util_die("KeyError: '%s'", e->name);
            ptrs = sv.p;
            sb_printf(&o, "const Sint32 *const %s[] = {\n", e->name);
            for (size_t k = 0; k < ptrs->n; k += 6) {
                size_t end = k + 6 < ptrs->n ? k + 6 : ptrs->n;
                sb_puts(&o, "\t");
                for (size_t j = k; j < end; j++) {
                    if (j > k) sb_puts(&o, ", ");
                    sb_puts(&o, ptrs->v[j]);
                }
                sb_puts(&o, ",\n");
            }
            sb_puts(&o, "};\n");
            sb_puts(&o, "\n");
        } else {
            const CharSequence *seq;
            if (!smap_get(&d->sequences, e->name, &sv)) util_die("KeyError: '%s'", e->name);
            seq = sv.p;
            if (seq->comment && *seq->comment) sb_printf(&o, "/* %s */\n", seq->comment);
            sb_printf(&o, "const Sint32 %s[] = {\n", e->name);
            for (size_t k = 0; k < seq->items.n; k++) {
                const SeqItem *it = &seq->items.v[k];
                if (it->kind == SEQ_ITEM_FRAME) {
                    const CGFrame *f = &it->frame;
                    size_t mk = cd_mark();
                    if (f->is_ef) {
                        sb_puts(&o, "\tEF_FRAME( ");
                        cd_sb_int_w(&o, c_data_to_s8(f->prm), 4);
                        sb_puts(&o, ", ");
                        cd_sb_int_w(&o, c_data_to_s8(f->ftype), 4);
                        sb_puts(&o, ", ");
                        cd_sb_int_w(&o, c_data_to_s8(f->ctr), 4);
                        sb_puts(&o, ", ");
                        put_end_flag(&o, f->end, 11);
                        sb_puts(&o, ", ");
                        cd_sb_int_w(&o, f->spr, 5);
                        sb_puts(&o, " ),\n");
                    } else {
                        char *rival;
                        sb_puts(&o, "\tCG_FRAME( ");
                        cd_sb_int_w(&o, c_data_to_s8(f->prm), 4);
                        sb_puts(&o, ", ");
                        cd_sb_int_w(&o, c_data_to_s8(f->ftype), 4);
                        sb_puts(&o, ", ");
                        cd_sb_int_w(&o, c_data_to_s8(f->ctr), 4);
                        sb_puts(&o, ", ");
                        put_end_flag(&o, f->end, 11);
                        sb_puts(&o, ", ");
                        cd_sb_int_w(&o, f->spr, 5);
                        sb_puts(&o, ", ");
                        put_rjust_free(&o, c_data_fmt_cg_byte_hex(f->prio), 4);
                        sb_puts(&o, ", ");
                        put_rjust_free(&o, c_data_fmt_cg_byte_hex(f->shadow), 6);
                        sb_puts(&o, ", ");
                        put_rjust_free(&o, c_data_fmt_atck_phase(f->atck), 16);
                        sb_puts(&o, ", ");
                        put_rjust_free(&o, c_data_fmt_cg_byte_hex(f->flag1), 5);
                        sb_puts(&o, ", ");
                        put_rjust_free(&o, c_data_fmt_se(f->se), 10);
                        sb_puts(&o, ", ");
                        cd_sb_int_w(&o, f->zoom, 4);
                        sb_puts(&o, ", ");
                        cd_sb_int_w(&o, f->unk, 3);
                        sb_puts(&o, ", ");
                        cd_sb_int_w(&o, f->flag2, 5);
                        sb_puts(&o, ", ");
                        if (f->rival >= 10) {
                            StrBuf r;
                            sb_init(&r);
                            sb_puts(&r, "0x");
                            cd_sb_hex(&r, f->rival, 4);
                            rival = cd_tmp(sb_take(&r));
                        } else rival = cd_fmt("%lld", (long long)f->rival);
                        cd_sb_rjust(&o, rival, 6);
                        sb_puts(&o, ", ");
                        cd_sb_int_w(&o, f->box, 3);
                        sb_puts(&o, " ),\n");
                    }
                    cd_release(mk);
                } else if (it->kind == SEQ_ITEM_NEXT) {
                    sb_printf(&o, "\tCG_NEXT( %s ),\n", it->target);
                } else {
                    sb_puts(&o, "\t0x");
                    cd_sb_hex(&o, it->value, 8);
                    sb_puts(&o, ",\n");
                }
            }
            sb_puts(&o, "};\n");
            sb_puts(&o, "\n");
        }
    }
    /* the Python joins its lines and the last one is empty: the text ends with one newline after the final "};" */
    if (o.len > 0 && o.s[o.len - 1] == '\n') o.s[--o.len] = '\0';
    path = write_file(root, "char_", d, &o);
    sb_free(&o);
    return path;
}
