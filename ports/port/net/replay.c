/*
 * replay.c  .mvc2r v1 binary replay recording, and the replay session (seeking and Replay Takeover) on playback.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "replay.h"
#include "playback.h"
#include "playback_marks.h"
#include "net_ui.h"
#include "naomi_host.h"
#include "naomi_input.h"
#include "patch_dll.h"
#include "rd.h"
#include "savestate.h"
#include "utf8.h"

extern void sdl_audio_step_silent(void);
extern void sdl_audio_notify_rollback(void);

#define MVC2R_HEADER_BYTES 216u

static void put_u16(uint8_t* p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void put_u32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void put_u64(uint8_t* p, uint64_t v) {
    int i;
    for (i = 0; i < 8; i++) p[i] = (uint8_t)((v >> (i * 8)) & 0xFFu);
}

static uint16_t get_u16(const uint8_t* p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t get_u32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t get_u64(const uint8_t* p) {
    uint64_t v = 0;
    int i;
    for (i = 0; i < 8; i++) v |= ((uint64_t)p[i] << (i * 8));
    return v;
}

void mvc2r_init(MVC2R_FILE* r) {
    memset(r, 0, sizeof *r);
    memcpy(r->hdr.magic, "MVC2R\x01", 6);
    r->hdr.winner_side = -1;
    r->hdr.checksum_interval = REPLAY_CHECKSUM_INTERVAL;
}

static int push_chapter(MVC2R_FILE* r, const MVC2R_CHAPTER* c) {
    if (r->chapter_count == r->chapter_cap) {
        uint32_t cap = r->chapter_cap ? r->chapter_cap * 2u : 16u;
        MVC2R_CHAPTER* n = (MVC2R_CHAPTER*)realloc(r->chapters, cap * sizeof *n);
        if (n == NULL) return 0;
        r->chapters = n;
        r->chapter_cap = cap;
    }
    r->chapters[r->chapter_count++] = *c;
    return 1;
}

void mvc2r_free(MVC2R_FILE* r) {
    if (r == NULL) return;
    free(r->frames);
    free(r->checksums);
    free(r->chapters);
    memset(r, 0, sizeof *r);
}

int mvc2r_push_frame(MVC2R_FILE* r, uint16_t p1, uint16_t p2, const uint64_t* opt_checksum) {
    uint32_t word = (uint32_t)p1 | ((uint32_t)p2 << 16);
    if (r->hdr.duration_frames >= r->frame_cap) {
        uint32_t ncap = r->frame_cap == 0 ? 1024u : r->frame_cap * 2u;
        uint32_t* nf = (uint32_t*)realloc(r->frames, ncap * sizeof(uint32_t));
        if (nf == NULL) return 0;
        r->frames = nf;
        r->frame_cap = ncap;
    }
    r->frames[r->hdr.duration_frames++] = word;
    if (r->hdr.checksum_interval > 0 && (r->hdr.duration_frames % r->hdr.checksum_interval) == 0) {
        if (r->hdr.checksum_count >= r->checksum_cap) {
            uint32_t ccap = r->checksum_cap == 0 ? 64u : r->checksum_cap * 2u;
            uint64_t* nc = (uint64_t*)realloc(r->checksums, ccap * sizeof(uint64_t));
            if (nc == NULL) return 0;
            r->checksums = nc;
            r->checksum_cap = ccap;
        }
        r->checksums[r->hdr.checksum_count++] = opt_checksum != NULL ? *opt_checksum : savestate_game_hash();
    }
    return 1;
}

/* XOR delta + RLE:
 * Tag < 0x80: run of (tag + 1) zero deltas (unchanged inputs)
 * Tag >= 0x80: (tag & 0x7F) + 1 literal 32-bit LE XOR-delta words follow
 */
int mvc2r_encode_payload(const uint32_t* frames, uint32_t count, uint8_t** out_buf, uint32_t* out_len) {
    uint32_t cap = count == 0 ? 16u : count * 5u + 16u;
    uint8_t* out = (uint8_t*)malloc(cap);
    uint32_t pos = 0, i = 0, prev = 0;
    if (out == NULL) return 0;
    while (i < count) {
        uint32_t d = frames[i] ^ prev;
        if (d == 0) {
            uint32_t run = 1u;
            while (i + run < count && run < 128u && (frames[i + run] ^ prev) == 0) {
                run++;
            }
            out[pos++] = (uint8_t)(run - 1u);
            i += run;
        } else {
            uint32_t run = 1u, k, tmp_prev = frames[i];
            while (i + run < count && run < 128u) {
                uint32_t nd = frames[i + run] ^ tmp_prev;
                if (nd == 0 && i + run + 1 < count && (frames[i + run + 1] ^ tmp_prev) == 0) {
                    break; /* worth switching to zero run once >= 2 zeroes */
                }
                tmp_prev = frames[i + run];
                run++;
            }
            out[pos++] = (uint8_t)(0x80u | (run - 1u));
            for (k = 0; k < run; k++) {
                uint32_t delta = frames[i + k] ^ prev;
                prev = frames[i + k];
                put_u32(out + pos, delta);
                pos += 4u;
            }
            i += run;
        }
    }
    *out_buf = out;
    *out_len = pos;
    return 1;
}

int mvc2r_decode_payload(const uint8_t* buf, uint32_t len, uint32_t expected_frames, uint32_t** out_frames) {
    uint32_t* frames = expected_frames > 0 ? (uint32_t*)malloc(expected_frames * sizeof(uint32_t)) : NULL;
    uint32_t pos = 0, out_i = 0, prev = 0;
    if (expected_frames > 0 && frames == NULL) return 0;
    while (pos < len) {
        uint8_t tag = buf[pos++];
        uint32_t run = (uint32_t)(tag & 0x7Fu) + 1u;
        if (out_i + run > expected_frames) {
            free(frames);
            return 0;
        }
        if ((tag & 0x80u) == 0) {
            uint32_t k;
            for (k = 0; k < run; k++) frames[out_i++] = prev;
        } else {
            uint32_t k;
            if (pos + run * 4u > len) {
                free(frames);
                return 0;
            }
            for (k = 0; k < run; k++) {
                uint32_t delta = get_u32(buf + pos);
                pos += 4u;
                prev ^= delta;
                frames[out_i++] = prev;
            }
        }
    }
    if (out_i != expected_frames) {
        free(frames);
        return 0;
    }
    *out_frames = frames;
    return 1;
}

static void write_hdr_bytes(const MVC2R_HEADER* h, uint32_t payload_bytes, uint8_t out[MVC2R_HEADER_BYTES]) {
    int side, s;
    memset(out, 0, MVC2R_HEADER_BYTES);
    memcpy(out + 0, h->magic, 6);
    memcpy(out + 6, h->patch_id, 32);
    put_u32(out + 38, h->match_seed);
    put_u64(out + 42, (uint64_t)h->timestamp_utc);
    put_u32(out + 50, h->duration_frames);
    out[54] = (uint8_t)h->winner_side;
    out[55] = h->is_ranked;
    out[56] = h->start_mode;
    out[57] = h->stage_no;
    memcpy(out + 58, h->p1_id, 16);
    memcpy(out + 74, h->p2_id, 16);
    memcpy(out + 90, h->p1_name, 32);
    memcpy(out + 122, h->p2_name, 32);
    put_u16(out + 154, h->p1_rating);
    put_u16(out + 156, h->p2_rating);
    for (side = 0; side < 2; side++) {
        for (s = 0; s < 3; s++) {
            size_t off = 158u + (size_t)(side * 3 + s) * 4u;
            out[off + 0] = h->teams[side][s].char_id;
            out[off + 1] = h->teams[side][s].assist_type;
            out[off + 2] = h->teams[side][s].color;
            out[off + 3] = h->teams[side][s].reserved;
        }
    }
    memcpy(out + 182, h->rules, 16);
    put_u32(out + 198, h->checksum_interval);
    put_u32(out + 202, h->checksum_count);
    put_u32(out + 206, payload_bytes);
    put_u32(out + 210, h->played_at_utc);
}

static int read_hdr_bytes(const uint8_t in[MVC2R_HEADER_BYTES], MVC2R_HEADER* h) {
    int side, s;
    if (memcmp(in, "MVC2R\x01", 6) != 0) return 0;
    memset(h, 0, sizeof *h);
    memcpy(h->magic, in + 0, 6);
    memcpy(h->patch_id, in + 6, 32);
    h->patch_id[31] = 0;
    h->match_seed = get_u32(in + 38);
    h->timestamp_utc = (int64_t)get_u64(in + 42);
    h->duration_frames = get_u32(in + 50);
    h->winner_side = (int8_t)in[54];
    h->is_ranked = in[55];
    h->start_mode = in[56];
    h->stage_no = in[57];
    memcpy(h->p1_id, in + 58, 16); h->p1_id[15] = 0;
    memcpy(h->p2_id, in + 74, 16); h->p2_id[15] = 0;
    memcpy(h->p1_name, in + 90, 32); h->p1_name[31] = 0;
    memcpy(h->p2_name, in + 122, 32); h->p2_name[31] = 0;
    h->p1_rating = get_u16(in + 154);
    h->p2_rating = get_u16(in + 156);
    for (side = 0; side < 2; side++) {
        for (s = 0; s < 3; s++) {
            size_t off = 158u + (size_t)(side * 3 + s) * 4u;
            h->teams[side][s].char_id = in[off + 0];
            h->teams[side][s].assist_type = in[off + 1];
            h->teams[side][s].color = in[off + 2];
            h->teams[side][s].reserved = in[off + 3];
        }
    }
    memcpy(h->rules, in + 182, 16);
    h->checksum_interval = get_u32(in + 198);
    h->checksum_count = get_u32(in + 202);
    h->payload_bytes = get_u32(in + 206);
    h->played_at_utc = get_u32(in + 210);
    return 1;
}

/* "MVC2RCH1", a count, then frame u32, kind, side, slot, char_id per chapter; in frame order, none past the end */
static const char CH_TAG[8] = { 'M', 'V', 'C', '2', 'R', 'C', 'H', '1' };

static int write_chapters(const MVC2R_FILE* r, FILE* f) {
    uint32_t i, n = 0;
    uint8_t b[8];

    for (i = 0; i < r->chapter_count; i++) {
        n += r->chapters[i].frame <= r->hdr.duration_frames;
    }
    if (n == 0) return 1;
    put_u32(b, n);
    if (fwrite(CH_TAG, 1, 8, f) != 8 || fwrite(b, 1, 4, f) != 4) return 0;
    for (i = 0; i < r->chapter_count; i++) {
        const MVC2R_CHAPTER* c = &r->chapters[i];
        if (c->frame > r->hdr.duration_frames) continue;
        put_u32(b, c->frame);
        b[4] = c->kind;
        b[5] = c->side;
        b[6] = c->slot;
        b[7] = c->char_id;
        if (fwrite(b, 1, 8, f) != 8) return 0;
    }
    return 1;
}

/* "MVC2RCS1", a length, then the game's carried state as it gave it */
static const char CS_TAG[8] = { 'M', 'V', 'C', '2', 'R', 'C', 'S', '1' };

static int write_carry(const MVC2R_FILE* r, FILE* f) {
    uint8_t b[4];
    if (r->carry_len == 0) return 1;
    put_u32(b, r->carry_len);
    return fwrite(CS_TAG, 1, 8, f) == 8 && fwrite(b, 1, 4, f) == 4 &&
           fwrite(r->carry, 1, r->carry_len, f) == r->carry_len;
}

static int read_chapter_body(MVC2R_FILE* r, FILE* f) {
    uint8_t b[8];
    uint32_t n, i;

    if (fread(b, 1, 4, f) != 4) return 0;
    n = get_u32(b);
    if (n == 0 || n > 100000u) return 0;
    for (i = 0; i < n; i++) {
        MVC2R_CHAPTER c;
        if (fread(b, 1, 8, f) != 8) break;
        c.frame = get_u32(b);
        c.kind = b[4];
        c.side = b[5];
        c.slot = b[6];
        c.char_id = b[7];
        if (c.frame > r->hdr.duration_frames || (c.kind != MVC2R_CH_MATCH && c.kind != MVC2R_CH_KO)) continue;
        push_chapter(r, &c);
    }
    return 1;
}

/* the tagged sections after the checksums, each optional; a damaged one ends them */
static void read_sections(MVC2R_FILE* r, FILE* f) {
    uint8_t tag[8], b[4];
    for (;;) {
        if (fread(tag, 1, 8, f) != 8) return;
        if (memcmp(tag, CH_TAG, 8) == 0) {
            if (!read_chapter_body(r, f)) return;
        } else if (memcmp(tag, CS_TAG, 8) == 0) {
            uint32_t n;
            if (fread(b, 1, 4, f) != 4) return;
            n = get_u32(b);
            if (n == 0 || n > MVC2R_CARRY_MAX || fread(r->carry, 1, n, f) != n) return;
            r->carry_len = n;
        } else {
            return;
        }
    }
}

int mvc2r_save(const MVC2R_FILE* r, const char* path) {
    uint8_t hdr_buf[MVC2R_HEADER_BYTES];
    uint8_t* payload = NULL;
    uint32_t payload_len = 0, i;
    FILE* f;
    if (r == NULL || path == NULL) return 0;
    if (!mvc2r_encode_payload(r->frames, r->hdr.duration_frames, &payload, &payload_len)) return 0;
    f = fopen(path, "wb");
    if (f == NULL) {
        free(payload);
        return 0;
    }
    write_hdr_bytes(&r->hdr, payload_len, hdr_buf);
    if (fwrite(hdr_buf, 1, sizeof hdr_buf, f) != sizeof hdr_buf) {
        fclose(f);
        free(payload);
        return 0;
    }
    if (payload_len > 0 && fwrite(payload, 1, payload_len, f) != payload_len) {
        fclose(f);
        free(payload);
        return 0;
    }
    free(payload);
    for (i = 0; i < r->hdr.checksum_count; i++) {
        uint8_t b[8];
        put_u64(b, r->checksums[i]);
        if (fwrite(b, 1, 8, f) != 8) {
            fclose(f);
            return 0;
        }
    }
    if (!write_carry(r, f) || !write_chapters(r, f)) {
        fclose(f);
        return 0;
    }
    fclose(f);
    return 1;
}

uint32_t mvc2r_fight_start(const MVC2R_FILE* r) {
    uint32_t i;
    for (i = 0; i < r->chapter_count; i++) {
        if (r->chapters[i].kind == MVC2R_CH_MATCH && r->chapters[i].frame <= r->hdr.duration_frames) {
            return r->chapters[i].frame;        /* chapters are saved in frame order */
        }
    }
    return 0;
}

int mvc2r_load(MVC2R_FILE* r, const char* path) {
    uint8_t hdr_buf[MVC2R_HEADER_BYTES];
    uint8_t* payload = NULL;
    FILE* f;
    uint32_t i;

    if (r == NULL || path == NULL) return 0;
    mvc2r_free(r);
    f = fopen(path, "rb");
    if (f == NULL) return 0;
    if (fread(hdr_buf, 1, sizeof hdr_buf, f) != sizeof hdr_buf || !read_hdr_bytes(hdr_buf, &r->hdr)) {
        fclose(f);
        return 0;
    }
    if (r->hdr.duration_frames > 360000u || r->hdr.payload_bytes > (16u << 20) || r->hdr.checksum_count > 64000u) {
        fclose(f);
        return 0;
    }
    if (r->hdr.payload_bytes > 0) {
        payload = (uint8_t*)malloc(r->hdr.payload_bytes);
        if (payload == NULL || fread(payload, 1, r->hdr.payload_bytes, f) != r->hdr.payload_bytes) {
            free(payload);
            fclose(f);
            return 0;
        }
    }
    if (!mvc2r_decode_payload(payload, r->hdr.payload_bytes, r->hdr.duration_frames, &r->frames)) {
        free(payload);
        fclose(f);
        return 0;
    }
    free(payload);
    r->frame_cap = r->hdr.duration_frames;
    if (r->hdr.checksum_count > 0) {
        r->checksums = (uint64_t*)malloc(r->hdr.checksum_count * sizeof(uint64_t));
        if (r->checksums == NULL) {
            fclose(f);
            mvc2r_free(r);
            return 0;
        }
        r->checksum_cap = r->hdr.checksum_count;
        for (i = 0; i < r->hdr.checksum_count; i++) {
            uint8_t b[8];
            if (fread(b, 1, 8, f) != 8) {
                fclose(f);
                mvc2r_free(r);
                return 0;
            }
            r->checksums[i] = get_u64(b);
        }
    }
    read_sections(r, f);
    fclose(f);
    return 1;
}

int mvc2r_load_info(MVC2R_FILE* r, const char* path) {
    uint8_t hdr_buf[MVC2R_HEADER_BYTES];
    FILE* f;

    if (r == NULL || path == NULL) return 0;
    mvc2r_free(r);
    f = fopen(path, "rb");
    if (f == NULL) return 0;
    if (fread(hdr_buf, 1, sizeof hdr_buf, f) != sizeof hdr_buf || !read_hdr_bytes(hdr_buf, &r->hdr) ||
        r->hdr.duration_frames > 360000u || r->hdr.payload_bytes > (16u << 20) || r->hdr.checksum_count > 64000u ||
        fseek(f, (long)(r->hdr.payload_bytes + r->hdr.checksum_count * 8u), SEEK_CUR) != 0) {
        fclose(f);
        return 0;
    }
    read_sections(r, f);
    fclose(f);
    return 1;
}

int mvc2r_compare_inputs(const MVC2R_FILE* a, const MVC2R_FILE* b) {
    if (a == NULL || b == NULL) return 0;
    if (a->hdr.duration_frames != b->hdr.duration_frames) return 0;
    if (a->hdr.checksum_count != b->hdr.checksum_count) return 0;
    if (a->hdr.duration_frames > 0 && memcmp(a->frames, b->frames, a->hdr.duration_frames * sizeof(uint32_t)) != 0) {
        return 0;
    }
    if (a->hdr.checksum_count > 0 && memcmp(a->checksums, b->checksums, a->hdr.checksum_count * sizeof(uint64_t)) != 0) {
        return 0;
    }
    return 1;
}

/* ---- Canonical Dreamcast Boot Helper ---- */

static void poll_match_into_hdr(MVC2R_HEADER* hdr) {
    const HOST_PROGRAM* prog = board_program();
    MVC2_MATCH_INFO mi;
    int side, s;
    if (prog == NULL || prog->match == NULL) return;
    memset(&mi, 0, sizeof mi);      /* an older patch fills less of it */
    prog->match->get_info(&mi);
    if (mi.in_fight || mi.match_over) {
        for (s = 0; s < 3; s++) {
            hdr->teams[0][s].char_id = mi.p1_char[s];
            hdr->teams[0][s].assist_type = mi.p1_assist[s];
            hdr->teams[0][s].color = mi.p1_color[s];
            hdr->teams[1][s].char_id = mi.p2_char[s];
            hdr->teams[1][s].assist_type = mi.p2_assist[s];
            hdr->teams[1][s].color = mi.p2_color[s];
        }
        for (side = 0; side < 2; side++) (void)side;
        hdr->stage_no = mi.stage_no;
        if (mi.match_over) hdr->winner_side = mi.winner_side;
    }
}

static int boot_dc_canonical_ready(const char* patch_id, int64_t timestamp_utc) {
    const HOST_PROGRAM* prog;
    int boot = 0, k, saved_discard = rd_discard;
    if (patch_id != NULL && patch_id[0] != 0) {
        if (!patch_dll_activate(patch_id)) {
            return 0;
        }
    }
    host_restart();
    rd_begin_frame();
    dc_vmu_set_netplay_lock(1);
    host_set_netplay_canonical(1);
    host_clock_set_override(1, timestamp_utc > 0 ? timestamp_utc : 946684800LL);
    if (!start_game()) {
        return 0;
    }
    prog = board_program();
    if (prog == NULL || prog->match == NULL) {
        return 0;
    }
    rd_discard = 1;
    while (!prog->match->is_ready() && boot < 600) {
        HOST_INPUT in;
        memset(&in, 0, sizeof in);
        host_set_input(&in);
        naomi_run_frame();
        sdl_audio_step_silent();
        boot++;
    }
    for (k = 0; k < 10; k++) {
        HOST_INPUT in;
        memset(&in, 0, sizeof in);
        host_set_input(&in);
        naomi_run_frame();
        sdl_audio_step_silent();
    }
    rd_discard = saved_discard;
    return prog->match->is_ready();
}

/* the game started again as a player starts it: the memory card read, the real clock, the unlocks as set. The boot
   runs unseen up to the home title, where START leads to the mode menu. On the card screen at start-up START only
   answers "no card" and "card full", which go on without saving; a card with room and no file asks whether to make
   one, and that is left to the player: the boot stops there, shown. Nonzero once at the menu */
int replay_boot_normal_menu(void) {
    const HOST_PROGRAM* prog;
    int f, saved_discard = rd_discard, last_task = -1, last_step = -1, asked = 0;
    dc_vmu_set_netplay_lock(0);
    host_set_netplay_canonical(0);
    host_clock_set_override(0, 0);
    host_restart();
    rd_begin_frame();
    if (!start_game()) {
        return 0;
    }
    prog = board_program();
    if (prog == NULL || prog->match == NULL) {
        return 0;
    }
    rd_discard = 1;
    for (f = 0; f < 4000; f++) {
        MVC2_MATCH_INFO mi;
        HOST_INPUT in;
        memset(&mi, 0, sizeof mi);
        prog->match->get_info(&mi);
        if (mi.ready && mi.r_no_0 == 1 && mi.r_no_1 == 8 && mi.r_no_2 == 3 && ++asked > 120) {
            break;      /* the card asks to make a file: the player answers */
        }
        if (mi.r_no_0 != last_task || mi.r_no_1 != last_step) {
            host_log("replay: normal boot at frame %d: task %u step %u", f, mi.r_no_0, mi.r_no_1);
            last_task = mi.r_no_0;
            last_step = mi.r_no_1;
        }
        if (mi.ready && mi.r_no_0 == 3) {
            break;
        }
        memset(&in, 0, sizeof in);
        if (mi.ready && mi.r_no_0 == 1 && f % 20 == 0 &&
            (mi.r_no_1 == 7 || (mi.r_no_1 == 8 && (mi.r_no_2 == 4 || mi.r_no_2 == 5)))) {
            in.player[0] = JVS_START;
        }
        host_set_input(&in);
        naomi_run_frame();
        sdl_audio_step_silent();
    }
    rd_discard = saved_discard;
    host_log("replay: normal boot %s after %d frames", asked > 120 ? "stopped at the card's question" :
             f < 4000 ? "reached the mode menu" : "stopped short of the menu", f);
    return f < 4000 && asked <= 120;
}

static int canonical_start(uint32_t seed, uint8_t start_mode) {
    const HOST_PROGRAM* prog = board_program();
    if (prog == NULL || prog->match == NULL || !prog->match->is_ready()) {
        return 0;
    }
    if (start_mode == MVC2R_START_CHAR_SELECT) {
        prog->match->start_versus(seed);
    } else {
        prog->match->start_training();
    }
    savestate_reset_pools();
    return 1;
}

static int boot_dc_match_canonical(const char* patch_id, uint32_t seed, int64_t timestamp_utc, uint8_t start_mode) {
    return boot_dc_canonical_ready(patch_id, timestamp_utc) && canonical_start(seed, start_mode);
}

static int patch_has_carry(void) {
    const HOST_PROGRAM* prog = board_program();
    MVC2_MATCH_INFO mi;
    if (prog == NULL || prog->match == NULL) return 0;
    memset(&mi, 0, sizeof mi);
    prog->match->get_info(&mi);
    return mi.has_carry;
}

uint32_t replay_carry_get(uint8_t* out, uint32_t cap) {
    int n;
    if (out == NULL || !patch_has_carry()) return 0;
    n = board_program()->match->get_carry(out, (int)(cap < MVC2R_CARRY_MAX ? cap : MVC2R_CARRY_MAX));
    return n > 0 ? (uint32_t)n : 0u;
}

int replay_carry_check(const uint8_t* in, uint32_t len) {
    const MVC2_MATCH_API* m;
    if (in == NULL || len == 0 || !patch_has_carry()) return 1;     /* nothing to apply */
    m = board_program()->match;
    return m->check_carry == NULL || m->check_carry(in, (int)len);
}

int replay_carry_apply(const uint8_t* in, uint32_t len) {
    if (!replay_carry_check(in, len)) return 0;
    if (in == NULL || len == 0 || !patch_has_carry()) return 1;
    if (board_program()->match->check_carry == NULL) {
        /* a patch of ABI below 7 (patch_dll_activate gives its table no check_carry): its set_carry returns nothing */
        board_program()->match->set_carry(in, (int)len);
        return 1;
    }
    return board_program()->match->set_carry(in, (int)len) ? 1 : 0;
}


/* ---- Active Recording ---- */

static MVC2R_FILE rec_file;
static char rec_path[1024];
static int rec_active;

#define KO_TAKE_BACK_FRAMES 30u     /* longer than any rollback: a KO flag that falls later is the next match's reset */

static struct {
    int in_fight;
    int have_match;
    uint32_t match_first;           /* the index of this match's chapter */
    uint8_t ko[2][3];
} live;

#define LIVE_SNAP_RING 256

static struct {
    uint32_t frame;
    int valid;
    int in_fight;
    int have_match;
    uint32_t match_first;
    uint8_t ko[2][3];
} live_snap[LIVE_SNAP_RING];

int replay_rec_begin(const char* out_path, const char* patch_id, uint32_t match_seed, int64_t timestamp_utc,
                     uint8_t start_mode, uint8_t is_ranked, const char* p1_id, const char* p2_id,
                     const char* p1_name, const char* p2_name, uint16_t p1_rating, uint16_t p2_rating) {
    mvc2r_free(&rec_file);
    mvc2r_init(&rec_file);
    snprintf(rec_path, sizeof rec_path, "%s", out_path != NULL ? out_path : "match.mvc2r");
    snprintf(rec_file.hdr.patch_id, sizeof rec_file.hdr.patch_id, "%s",
             (patch_id != NULL && patch_id[0] != 0) ? patch_id : patch_dll_active_id());
    rec_file.hdr.match_seed = match_seed;
    rec_file.hdr.timestamp_utc = timestamp_utc > 0 ? timestamp_utc : 946684800LL;
    rec_file.hdr.is_ranked = is_ranked;
    rec_file.hdr.start_mode = start_mode;
    if (p1_id) snprintf(rec_file.hdr.p1_id, sizeof rec_file.hdr.p1_id, "%s", p1_id);
    if (p2_id) snprintf(rec_file.hdr.p2_id, sizeof rec_file.hdr.p2_id, "%s", p2_id);
    if (p1_name) utf8_copy(rec_file.hdr.p1_name, sizeof rec_file.hdr.p1_name, p1_name);
    if (p2_name) utf8_copy(rec_file.hdr.p2_name, sizeof rec_file.hdr.p2_name, p2_name);
    rec_file.hdr.p1_rating = p1_rating;
    rec_file.hdr.p2_rating = p2_rating;
    rec_file.hdr.played_at_utc = (uint32_t)time(NULL);
    memset(&live, 0, sizeof live);
    memset(live_snap, 0, sizeof live_snap);
    rec_active = 1;
    return 1;
}

void replay_rec_set_carry(const uint8_t* in, uint32_t len) {
    if (in == NULL || len > MVC2R_CARRY_MAX) len = 0;
    if (len > 0) memcpy(rec_file.carry, in, len);
    rec_file.carry_len = len;
}

int replay_rec_is_active(void) {
    return rec_active;
}

static int find_ko(int side, int slot) {
    uint32_t i;
    for (i = live.match_first + 1u; i < rec_file.chapter_count; i++) {
        const MVC2R_CHAPTER* c = &rec_file.chapters[i];
        if (c->kind == MVC2R_CH_KO && c->side == side && c->slot == slot) return (int)i;
    }
    return -1;
}

static void note_live_info(uint32_t frame, const MVC2_MATCH_INFO* info) {
    MVC2_MATCH_INFO mi = *info;
    int side, s;

    if (mi.in_fight && !live.in_fight) {
        MVC2R_CHAPTER c;
        memset(&c, 0, sizeof c);
        c.frame = frame;
        c.kind = MVC2R_CH_MATCH;
        live.match_first = rec_file.chapter_count;
        live.have_match = push_chapter(&rec_file, &c);
        memset(live.ko, 0, sizeof live.ko);
    }
    live.in_fight = mi.in_fight;
    if (!live.have_match) return;
    for (side = 0; side < 2; side++) {
        for (s = 0; s < 3; s++) {
            uint8_t ko = (side == 0 ? mi.p1_ko[s] : mi.p2_ko[s]) != 0;
            int at;
            if (ko == live.ko[side][s]) continue;
            live.ko[side][s] = ko;
            at = find_ko(side, s);
            if (ko && mi.in_fight) {
                if (at >= 0) {
                    rec_file.chapters[at].frame = frame;    /* a rollback moved it */
                } else {
                    MVC2R_CHAPTER c;
                    c.frame = frame;
                    c.kind = MVC2R_CH_KO;
                    c.side = (uint8_t)side;
                    c.slot = (uint8_t)s;
                    c.char_id = side == 0 ? mi.p1_char[s] : mi.p2_char[s];
                    push_chapter(&rec_file, &c);
                }
            } else if (!ko && at >= 0 && frame <= rec_file.chapters[at].frame + KO_TAKE_BACK_FRAMES) {
                /* a rollback undid it */
                memmove(&rec_file.chapters[at], &rec_file.chapters[at + 1],
                        (rec_file.chapter_count - (uint32_t)at - 1u) * sizeof rec_file.chapters[0]);
                rec_file.chapter_count--;
            }
        }
    }
}

/* netplay: the chapters follow the simulated frames, so both peers' files agree whatever their rollbacks were. Each frame
   the game saves (the forward ones and the re-simulated ones) is noted with its own number, and the detector's state
   after it is kept; a rollback to frame f drops the chapters after f and gives the detector back as it was at f */
void replay_rec_note_info(uint32_t frame, const MVC2_MATCH_INFO* info) {
    uint32_t k = frame & (LIVE_SNAP_RING - 1u);
    if (!rec_active) return;
    note_live_info(frame, info);
    live_snap[k].frame = frame;
    live_snap[k].valid = 1;
    live_snap[k].in_fight = live.in_fight;
    live_snap[k].have_match = live.have_match;
    live_snap[k].match_first = live.match_first;
    memcpy(live_snap[k].ko, live.ko, sizeof live.ko);
}

void replay_rec_rewind(uint32_t frame) {
    uint32_t i, keep = 0;
    uint32_t k = frame & (LIVE_SNAP_RING - 1u);
    if (!rec_active) return;
    for (i = 0; i < rec_file.chapter_count; i++) {
        if (rec_file.chapters[i].frame <= frame) rec_file.chapters[keep++] = rec_file.chapters[i];
    }
    rec_file.chapter_count = keep;
    if (live_snap[k].valid && live_snap[k].frame == frame) {
        live.in_fight = live_snap[k].in_fight;
        live.have_match = live_snap[k].have_match;
        live.match_first = live_snap[k].match_first;
        memcpy(live.ko, live_snap[k].ko, sizeof live.ko);
    }
}

void replay_rec_note_live(uint32_t frame) {
    const HOST_PROGRAM* prog = board_program();
    MVC2_MATCH_INFO mi;

    if (!rec_active || prog == NULL || prog->match == NULL) return;
    memset(&mi, 0, sizeof mi);      /* an older patch fills less of it */
    prog->match->get_info(&mi);
    note_live_info(frame, &mi);
}

void replay_rec_push_frame(uint16_t p1, uint16_t p2, uint64_t state_hash) {
    uint32_t next_idx;
    if (!rec_active) return;
    next_idx = rec_file.hdr.duration_frames + 1u;
    if (rec_file.hdr.checksum_interval > 0 && (next_idx % rec_file.hdr.checksum_interval) == 0) {
        uint64_t h = state_hash != 0 ? state_hash : savestate_game_hash();
        mvc2r_push_frame(&rec_file, p1, p2, &h);
    } else {
        mvc2r_push_frame(&rec_file, p1, p2, NULL);
    }
    poll_match_into_hdr(&rec_file.hdr);
}

void replay_rec_poll_match_info(void) {
    if (rec_active) poll_match_into_hdr(&rec_file.hdr);
}

/* a rollback can move a KO after a later one: frame order for the file */
static void sort_chapters(MVC2R_FILE* r) {
    uint32_t i, j;
    for (i = 1; i < r->chapter_count; i++) {
        MVC2R_CHAPTER c = r->chapters[i];
        for (j = i; j > 0 && r->chapters[j - 1].frame > c.frame; j--) {
            r->chapters[j] = r->chapters[j - 1];
        }
        r->chapters[j] = c;
    }
}

void replay_rec_set_players(const char* p1_id, const char* p2_id, const char* p1_name, const char* p2_name) {
    if (p1_id) memset(rec_file.hdr.p1_id, 0, sizeof rec_file.hdr.p1_id);
    if (p2_id) memset(rec_file.hdr.p2_id, 0, sizeof rec_file.hdr.p2_id);
    if (p1_name) memset(rec_file.hdr.p1_name, 0, sizeof rec_file.hdr.p1_name);
    if (p2_name) memset(rec_file.hdr.p2_name, 0, sizeof rec_file.hdr.p2_name);
    if (p1_id) snprintf(rec_file.hdr.p1_id, sizeof rec_file.hdr.p1_id, "%s", p1_id);
    if (p2_id) snprintf(rec_file.hdr.p2_id, sizeof rec_file.hdr.p2_id, "%s", p2_id);
    if (p1_name) utf8_copy(rec_file.hdr.p1_name, sizeof rec_file.hdr.p1_name, p1_name);
    if (p2_name) utf8_copy(rec_file.hdr.p2_name, sizeof rec_file.hdr.p2_name, p2_name);
}

void replay_rec_discard(void) {
    rec_active = 0;
    mvc2r_free(&rec_file);
}

uint32_t replay_rec_frames(void) {
    return rec_active ? rec_file.hdr.duration_frames : 0u;
}

void replay_rec_truncate(uint32_t frames) {
    uint32_t checks;
    if (!rec_active || frames >= rec_file.hdr.duration_frames) return;
    rec_file.hdr.duration_frames = frames;
    checks = rec_file.hdr.checksum_interval > 0 ? frames / rec_file.hdr.checksum_interval : 0u;
    if (checks < rec_file.hdr.checksum_count) rec_file.hdr.checksum_count = checks;
}

void replay_rec_set_end_flags(uint8_t flags) {
    if (rec_active) rec_file.hdr.rules[MVC2R_RULES_END_FLAGS] = flags;
}

int replay_rec_finish_and_save(void) {
    int ok;
    if (!rec_active) return 0;
    poll_match_into_hdr(&rec_file.hdr);
    if (rec_file.hdr.rules[MVC2R_RULES_END_FLAGS] & MVC2R_END_EARLY) rec_file.hdr.winner_side = -1;
    sort_chapters(&rec_file);
    ok = mvc2r_save(&rec_file, rec_path);
    host_log("replay: saved %s (frames=%u chapters=%u)", rec_path, rec_file.hdr.duration_frames, rec_file.chapter_count);
    rec_active = 0;
    mvc2r_free(&rec_file);
    return ok;
}

/* ---- Playback, Scrubbing & Replay Takeover Session (on the shared engine, playback.c) ---- */

static void step_one_frame_with_inputs(uint16_t p1, uint16_t p2, int silent_audio) {
    HOST_INPUT in;
    memset(&in, 0, sizeof in);
    in.player[0] = net_unpack_input(p1);
    in.player[1] = net_unpack_input(p2);
    host_set_input(&in);
    naomi_run_frame();
    if (silent_audio) sdl_audio_step_silent();
}

static void replay_on_desync(uint32_t frame) {
    SAVESTATE_HASHES d;
    savestate_hash_detail(&d);
    host_log("REPLAY_HASH[verify f=%u]: ram=%016llX data=%016llX bss=%016llX coro=%016llX board=%016llX nl=%016llX tex=%016llX rd=%016llX dc=%016llX snd=%016llX aica_ram=%016llX",
             frame, (unsigned long long)d.ram, (unsigned long long)d.data,
             (unsigned long long)d.bss, (unsigned long long)d.coro, (unsigned long long)d.board,
             (unsigned long long)d.nl, (unsigned long long)d.tex, (unsigned long long)d.rd,
             (unsigned long long)d.dc, (unsigned long long)d.snd, (unsigned long long)d.aica_ram);
}

static struct {
    MVC2R_HEADER hdr;       /* the names and the patch, for the HUD */
    int32_t bookmark_frame;
} sess = { { { 0 } }, -1 };

static void replay_on_close(void) {
    memset(&sess, 0, sizeof sess);
    sess.bookmark_frame = -1;
    pbm_clear();
}

/* the file's chapters for the shared list: each match, and its KOs under it */
static void set_marks(const MVC2R_FILE* r) {
    PB_MARK* m;
    uint32_t i, matches = 0;

    if (r->chapter_count == 0) return;
    m = (PB_MARK*)calloc(r->chapter_count, sizeof *m);
    if (m == NULL) return;
    for (i = 0; i < r->chapter_count; i++) {
        const MVC2R_CHAPTER* c = &r->chapters[i];
        m[i].frame = c->frame;
        if (c->kind == MVC2R_CH_MATCH) {
            m[i].chapter = 1;
            m[i].color = 0xFFE0E6F0u;
            snprintf(m[i].label, sizeof m[i].label, "MATCH %u", ++matches);
        } else {
            m[i].sub = 1;
            m[i].color = 0xFFFF8070u;
            snprintf(m[i].label, sizeof m[i].label, "P%u %s KO", c->side + 1u, net_ui_fighter_code(c->char_id));
        }
    }
    pbm_set(m, r->chapter_count);
    free(m);
}

/* the check interval comes from the file, so the source is filled in when one opens */
static PB_SOURCE replay_src = { "REPLAY", REPLAY_KEYFRAME_INTERVAL, REPLAY_CHECKSUM_INTERVAL, savestate_game_hash,
                                replay_on_desync, replay_on_close };

/* a .mvc2r as the engine's log: the packed words unpacked as the game reads them, a check per interval */
static int mvc2r_to_log(const MVC2R_FILE* r, PB_LOG* log) {
    uint32_t i, n = r->hdr.duration_frames;

    memset(log, 0, sizeof *log);
    log->p1 = (uint32_t*)calloc(n + 1u, sizeof(uint32_t));
    log->p2 = (uint32_t*)calloc(n + 1u, sizeof(uint32_t));
    log->checks = (PB_CHECK*)calloc(r->hdr.checksum_count + 1u, sizeof(PB_CHECK));
    if (log->p1 == NULL || log->p2 == NULL || log->checks == NULL) {
        pb_log_free(log);
        return 0;
    }
    for (i = 0; i < n; i++) {
        log->p1[i] = net_unpack_input((uint16_t)(r->frames[i] & 0xFFFFu));
        log->p2[i] = net_unpack_input((uint16_t)(r->frames[i] >> 16));
    }
    log->frame_count = n;
    for (i = 0; i < r->hdr.checksum_count; i++) {
        log->checks[i].frame = (i + 1u) * r->hdr.checksum_interval;
        log->checks[i].hash = r->checksums[i];
    }
    log->check_count = r->hdr.checksum_count;
    log->lead_in = mvc2r_fight_start(r);       /* playback opens at the fight */
    return 1;
}

void replay_session_close(void) {
    if (replay_session_is_active()) {
        pb_close();
    }
}

int replay_session_open(const char* path) {
    MVC2R_FILE file;
    PB_LOG log;

    pb_close();         /* whatever is open goes before the boot */
    mvc2r_init(&file);
    if (!mvc2r_load(&file, path)) {
        host_log("replay: failed to open %s", path ? path : "(null)");
        return 0;
    }
    if (!boot_dc_match_canonical(file.hdr.patch_id, file.hdr.match_seed, file.hdr.timestamp_utc, file.hdr.start_mode)) {
        host_log("replay: failed to boot canonical patch %s", file.hdr.patch_id);
        mvc2r_free(&file);
        return 0;
    }
    if (!replay_carry_apply(file.carry, file.carry_len)) {      /* before the first keyframe */
        host_log("replay: %s has a carried state the game cannot have; refused", path ? path : "(null)");
        mvc2r_free(&file);
        return 0;
    }
    if (!mvc2r_to_log(&file, &log)) {
        mvc2r_free(&file);
        return 0;
    }
    replay_src.check_interval = file.hdr.checksum_interval;
    if (!pb_open(&log, &replay_src)) {
        pb_log_free(&log);
        mvc2r_free(&file);
        return 0;
    }
    sess.hdr = file.hdr;
    sess.bookmark_frame = -1;
    set_marks(&file);
    host_log("replay: opened %s (frames=%u, the fight from %u; patch=%s keyframes every %u frames)", path,
             file.hdr.duration_frames, pb_start(), file.hdr.patch_id, pb_interval());
    mvc2r_free(&file);
    return 1;
}

int replay_session_is_active(void) {
    return pb_source() == &replay_src;
}

int replay_session_seek(uint32_t target_frame, double* out_ms) {
    if (!replay_session_is_active() || !pb_seek(target_frame)) return 0;
    if (out_ms != NULL) *out_ms = pb_last_seek_ms();
    return 1;
}

int replay_session_seek_shown(uint32_t target_frame) {
    return replay_session_is_active() && pb_seek_shown(target_frame);
}

int replay_session_step_frame(uint16_t live_p1, uint16_t live_p2) {
    if (!replay_session_is_active()) return 0;
    pb_step(net_unpack_input(live_p1), net_unpack_input(live_p2));
    return 1;
}

void replay_session_toggle_pause(void) {
    if (replay_session_is_active()) pb_toggle_pause();
}

void replay_session_step_once(void) {
    if (replay_session_is_active()) pb_step_once();
}

void replay_session_set_bookmark(int32_t frame) {
    if (!replay_session_is_active()) return;
    if (frame < 0) {
        sess.bookmark_frame = (int32_t)pb_cur();
    } else if ((uint32_t)frame <= pb_frame_count()) {
        sess.bookmark_frame = frame;
    }
}

int replay_session_enter_takeover(int slot) {
    if (!replay_session_is_active() || (slot != 0 && slot != 1)) return 0;
    if (sess.bookmark_frame >= 0 && (uint32_t)sess.bookmark_frame != pb_cur()) {
        if (!pb_seek((uint32_t)sess.bookmark_frame)) return 0;
    }
    return pb_enter_takeover(slot);
}

int replay_session_reset_takeover(void) {
    return replay_session_is_active() && pb_reset_takeover();
}

void replay_session_exit_takeover(void) {
    if (replay_session_is_active()) pb_exit_takeover();
}

void replay_session_get_status(REPLAY_STATUS* out) {
    if (out == NULL) return;
    memset(out, 0, sizeof *out);
    out->active = replay_session_is_active();
    if (!out->active) {
        out->takeover_slot = -1;
        out->bookmark_frame = -1;
        out->takeover_mark_frame = -1;
        return;
    }
    out->cur_frame = pb_cur();
    out->duration_frames = pb_frame_count();
    out->start_frame = pb_start();
    out->paused = pb_paused();
    out->takeover_slot = pb_takeover();
    out->bookmark_frame = sess.bookmark_frame;
    out->takeover_mark_frame = pb_takeover_mark();
    out->checksum_mismatches = pb_mismatches();
    out->last_seek_ms = pb_last_seek_ms();
    snprintf(out->patch_id, sizeof out->patch_id, "%s", sess.hdr.patch_id);
    snprintf(out->p1_name, sizeof out->p1_name, "%s", sess.hdr.p1_name);
    snprintf(out->p2_name, sizeof out->p2_name, "%s", sess.hdr.p2_name);
}

/* ---- Sets ---- */

static int same_pair(const REPLAY_SET_ITEM* a, const REPLAY_SET_ITEM* b) {
    const char* a1 = a->p1_id != NULL ? a->p1_id : "";
    const char* a2 = a->p2_id != NULL ? a->p2_id : "";
    const char* b1 = b->p1_id != NULL ? b->p1_id : "";
    const char* b2 = b->p2_id != NULL ? b->p2_id : "";
    return (strcmp(a1, b1) == 0 && strcmp(a2, b2) == 0) || (strcmp(a1, b2) == 0 && strcmp(a2, b1) == 0);
}

int replay_set_continues(const REPLAY_SET_ITEM* a, const REPLAY_SET_ITEM* b) {
    uint32_t end;
    if (a->played_at_utc == 0 || b->played_at_utc < a->played_at_utc || !same_pair(a, b)) {
        return 0;       /* undated, or b came first */
    }
    end = a->played_at_utc + a->duration_frames / 60u;
    return b->played_at_utc < end + REPLAY_SET_GAP_SECONDS;
}

void replay_group_sets(const REPLAY_SET_ITEM* items, int count, int* out_set) {
    int i, j, sets = 0;

    for (i = 0; i < count; i++) {
        out_set[i] = 0;
    }
    for (i = 0; i < count; i++) {
        int last = -1;
        if (items[i].played_at_utc == 0) {
            continue;
        }
        /* the latest earlier match of the same two players: its set goes on if this one began soon enough after it */
        for (j = i - 1; j >= 0; j--) {
            if (items[j].played_at_utc != 0 && same_pair(&items[i], &items[j])) {
                last = j;
                break;
            }
        }
        if (last >= 0 && replay_set_continues(&items[last], &items[i])) {
            out_set[i] = out_set[last];
            continue;
        }
        out_set[i] = ++sets;
    }
}

/* the author's example: 10 matches within 30 minutes, 4 hours later 5 within 15 minutes; another pair in between */
int replay_run_sets_check_cli(void) {
    REPLAY_SET_ITEM it[17];
    int set[17], i, n = 0;
    uint32_t t = 1763600000u;       /* a day in 2025 */

    for (i = 0; i < 10; i++) {      /* 2-minute matches, a minute apart */
        it[n].played_at_utc = t;
        it[n].duration_frames = 7200u;
        it[n].p1_id = (i % 2) ? "P-DUMBASS" : "P-BRICKHOUSE";     /* sides swap: still the same pair */
        it[n].p2_id = (i % 2) ? "P-BRICKHOUSE" : "P-DUMBASS";
        n++;
        t += 180u;
    }
    it[n].played_at_utc = t;        /* someone else, in between */
    it[n].duration_frames = 3600u;
    it[n].p1_id = "P-OTHER1";
    it[n].p2_id = "P-OTHER2";
    n++;
    t += 4u * 3600u;
    for (i = 0; i < 5; i++) {
        it[n].played_at_utc = t;
        it[n].duration_frames = 5400u;
        it[n].p1_id = "P-BRICKHOUSE";
        it[n].p2_id = "P-DUMBASS";
        n++;
        t += 150u;
    }
    it[n].played_at_utc = 0;        /* an old replay with no date */
    it[n].duration_frames = 3600u;
    it[n].p1_id = "P-BRICKHOUSE";
    it[n].p2_id = "P-DUMBASS";
    n++;
    replay_group_sets(it, n, set);
    for (i = 0; i < 10; i++) {
        if (set[i] != 1) {
            host_log("REPLAY_SETS FAIL: match %d is in set %d, not 1", i + 1, set[i]);
            return 1;
        }
    }
    if (set[10] != 2) {
        host_log("REPLAY_SETS FAIL: the other pair's match is in set %d, not 2", set[10]);
        return 1;
    }
    for (i = 11; i < 16; i++) {
        if (set[i] != 3) {
            host_log("REPLAY_SETS FAIL: match %d after the 4-hour gap is in set %d, not 3", i, set[i]);
            return 1;
        }
    }
    if (set[16] != 0) {
        host_log("REPLAY_SETS FAIL: an undated replay was grouped");
        return 1;
    }
    /* the gap is measured from the end of the match: 29 minutes after a 10-minute match's start is still the set */
    it[0].played_at_utc = 1000000u;
    it[0].duration_frames = 36000u;
    it[1].played_at_utc = 1000000u + 600u + 29u * 60u;
    it[1].p1_id = it[0].p1_id;
    it[1].p2_id = it[0].p2_id;
    replay_group_sets(it, 2, set);
    if (set[1] != set[0]) {
        host_log("REPLAY_SETS FAIL: the gap was not measured from the end of the previous match");
        return 1;
    }
    host_log("REPLAY_SETS PASS");
    return 0;
}

/* ---- Chapters check ---- */

#define CH_CHECK_PATH "chapter_check.tmp.mvc2r"

static int ch_fail(const char* why) {
    host_log("REPLAY_CHAPTERS FAIL: %s", why);
    remove(CH_CHECK_PATH);
    return 1;
}

static int has_chapter(const MVC2R_FILE* r, uint32_t i, uint32_t frame, uint8_t kind, uint8_t side, uint8_t slot) {
    return i < r->chapter_count && r->chapters[i].frame == frame && r->chapters[i].kind == kind &&
           (kind != MVC2R_CH_KO || (r->chapters[i].side == side && r->chapters[i].slot == slot));
}

/* netplay's chapters follow the simulated frames: feed frames from..to of a timeline in which the fight begins at
   fight_at and side 2's first character is KO'd from ko_at on (0: never) */
static void ch_feed(uint32_t from, uint32_t to, uint32_t fight_at, uint32_t ko_at) {
    MVC2_MATCH_INFO mi;
    uint32_t f;
    for (f = from; f <= to; f++) {
        memset(&mi, 0, sizeof mi);
        mi.in_fight = (uint8_t)(f >= fight_at);
        mi.p2_ko[0] = (uint8_t)(ko_at != 0u && f >= ko_at);
        mi.p2_char[0] = 0x11;
        replay_rec_note_info(f, &mi);
    }
}

static int ch_same(const MVC2R_FILE* a, const MVC2R_FILE* b) {
    uint32_t i;
    if (a->chapter_count != b->chapter_count) return 0;
    for (i = 0; i < a->chapter_count; i++) {
        const MVC2R_CHAPTER* x = &a->chapters[i];
        const MVC2R_CHAPTER* y = &b->chapters[i];
        if (x->frame != y->frame || x->kind != y->kind || x->side != y->side || x->slot != y->slot ||
            x->char_id != y->char_id) {
            return 0;
        }
    }
    return 1;
}

/* a timeline with a rollback in it (rewind to rb, then the re-simulated frames of timeline B) gives the chapters that
   timeline B alone gives. 1 when it does, and the chapters are the expected count */
static int ch_rollback_case(uint32_t fight_a, uint32_t ko_a, uint32_t upto_a, uint32_t rb, uint32_t fight_b,
                            uint32_t ko_b, uint32_t upto_b, uint32_t want_count, uint32_t want_ko_frame) {
    MVC2R_FILE rolled, direct;
    int ok;
    replay_rec_begin(CH_CHECK_PATH, "chapter-check", 1u, 946684800LL, MVC2R_START_CHAR_SELECT, 0, "P-A", "P-B", "A",
                     "B", 1500, 1500);
    ch_feed(0, upto_a, fight_a, ko_a);
    replay_rec_rewind(rb);
    ch_feed(rb + 1u, upto_b, fight_b, ko_b);
    rolled = rec_file;
    rec_file.chapters = NULL;
    rec_file.chapter_count = rec_file.chapter_cap = 0;
    rec_file.frames = NULL;
    rec_file.checksums = NULL;
    rec_active = 0;
    mvc2r_free(&rec_file);
    replay_rec_begin(CH_CHECK_PATH, "chapter-check", 1u, 946684800LL, MVC2R_START_CHAR_SELECT, 0, "P-A", "P-B", "A",
                     "B", 1500, 1500);
    ch_feed(0, upto_b, fight_b, ko_b);
    direct = rec_file;
    ok = ch_same(&rolled, &direct) && rolled.chapter_count == want_count &&
         (want_ko_frame == 0u || (rolled.chapter_count > 1u && rolled.chapters[1].frame == want_ko_frame));
    if (!ok) {
        host_log("REPLAY_CHAPTERS rollback case: %u chapters after the rollback, %u in the timeline alone (want %u, KO at %u)",
                 rolled.chapter_count, direct.chapter_count, want_count, want_ko_frame);
    }
    free(rolled.chapters);
    rec_active = 0;
    mvc2r_free(&rec_file);      /* the timeline alone's */
    return ok;
}

/* the recorder fed by hand (a rollback that undoes a KO, one that moves it, the next match's reset), the section
   through a file, a file without one, and a real recorded match with its chapter at the fight's start */
int replay_run_chapter_check_cli(void) {
    MVC2_MATCH_INFO mi;
    MVC2R_FILE r;
    uint32_t f, matches = 0, kos = 0, i;
    int ok;

    replay_rec_begin(CH_CHECK_PATH, "chapter-check", 1u, 946684800LL, MVC2R_START_CHAR_SELECT, 0, "P-A", "P-B", "A",
                     "B", 1500, 1500);
    memset(&mi, 0, sizeof mi);
    for (f = 1; f <= 1300u; f++) {
        mi.in_fight = (f >= 10u && f < 900u) || f >= 1200u;
        if (f == 100u) mi.p2_ko[0] = 1;         /* a KO ... */
        if (f == 105u) mi.p2_ko[0] = 0;         /* ... that a rollback undoes */
        if (f == 108u) mi.p2_ko[0] = 1;         /* and the real one */
        if (f == 500u) mi.p1_ko[1] = 1;
        if (f == 1000u) memset(mi.p1_ko, 0, 3), memset(mi.p2_ko, 0, 3);    /* the next match's reset: kept */
        mi.p2_char[0] = 0x11;
        note_live_info(f, &mi);
        rec_file.hdr.duration_frames = f;
    }
    rec_file.frames = (uint32_t*)calloc(1301u, sizeof(uint32_t));
    rec_file.frame_cap = 1301u;
    sort_chapters(&rec_file);
    ok = rec_file.frames != NULL && mvc2r_save(&rec_file, CH_CHECK_PATH);
    rec_active = 0;
    mvc2r_free(&rec_file);
    mvc2r_init(&r);
    if (!ok || !mvc2r_load(&r, CH_CHECK_PATH)) return ch_fail("the file did not save and load");
    if (r.chapter_count != 4 || !has_chapter(&r, 0, 10u, MVC2R_CH_MATCH, 0, 0) ||
        !has_chapter(&r, 1, 108u, MVC2R_CH_KO, 1, 0) || r.chapters[1].char_id != 0x11 ||
        !has_chapter(&r, 2, 500u, MVC2R_CH_KO, 0, 1) || !has_chapter(&r, 3, 1200u, MVC2R_CH_MATCH, 0, 0)) {
        for (i = 0; i < r.chapter_count; i++) {
            host_log("REPLAY_CHAPTERS got %u: frame=%u kind=%u side=%u slot=%u", i, r.chapters[i].frame,
                     r.chapters[i].kind, r.chapters[i].side, r.chapters[i].slot);
        }
        mvc2r_free(&r);
        return ch_fail("the chapters are not the expected four");
    }
    /* a file without the section (as every older one) has none */
    free(r.chapters);
    r.chapters = NULL;
    r.chapter_count = r.chapter_cap = 0;
    ok = mvc2r_save(&r, CH_CHECK_PATH);
    mvc2r_free(&r);
    mvc2r_init(&r);
    if (!ok || !mvc2r_load(&r, CH_CHECK_PATH) || r.chapter_count != 0) {
        mvc2r_free(&r);
        return ch_fail("a file without chapters did not load with none");
    }
    mvc2r_free(&r);
    host_log("REPLAY_CHAPTERS PASS recorder");

    /* netplay: a KO that a rollback moves (100 -> 102), one it undoes (107 -> none), a fight that begins later (10 ->
       12, the rollback to before it), and a KO that falls in the re-simulated frames at the match's end */
    if (!ch_rollback_case(10u, 100u, 110u, 95u, 10u, 102u, 110u, 2u, 102u) ||
        !ch_rollback_case(10u, 107u, 110u, 100u, 10u, 0u, 110u, 1u, 0u) ||
        !ch_rollback_case(10u, 100u, 110u, 5u, 12u, 100u, 110u, 2u, 100u) ||
        !ch_rollback_case(10u, 0u, 1000u, 995u, 10u, 998u, 1000u, 2u, 998u)) {
        return ch_fail("a rollback leaves chapters that the timeline alone does not give");
    }
    host_log("REPLAY_CHAPTERS PASS rollback (chapters follow the simulated frames)");

    /* a real match: the canonical versus and the scripted inputs reach the fight once */
    if (replay_run_record_cli(CH_CHECK_PATH, 1500, 0x12345678u) != 0) return ch_fail("the recording failed");
    mvc2r_init(&r);
    if (!mvc2r_load(&r, CH_CHECK_PATH)) return ch_fail("the recording did not load");
    for (i = 0; i < r.chapter_count; i++) {
        matches += r.chapters[i].kind == MVC2R_CH_MATCH;
        kos += r.chapters[i].kind == MVC2R_CH_KO;
    }
    if (matches != 1 || (r.hdr.teams[0][0].char_id == 0 && r.hdr.teams[1][0].char_id == 0)) {
        host_log("REPLAY_CHAPTERS real match: %u match chapters, %u KOs, teams %u/%u", matches, kos,
                 r.hdr.teams[0][0].char_id, r.hdr.teams[1][0].char_id);
        mvc2r_free(&r);
        return ch_fail("the recorded match does not have one match chapter and its teams");
    }
    host_log("REPLAY_CHAPTERS PASS real match (fight at frame %u, %u KOs, teams %u/%u)", r.chapters[0].frame, kos,
             r.hdr.teams[0][0].char_id, r.hdr.teams[1][0].char_id);
    mvc2r_free(&r);
    remove(CH_CHECK_PATH);
    host_log("REPLAY_CHAPTERS PASS all");
    return 0;
}

/* ---- CLI / Automated Verification ---- */

static void scripted_match_inputs(int frame, uint16_t* out_p1, uint16_t* out_p2) {
    uint32_t p1 = 0, p2 = 0;
    if (frame < 300) {
        if (frame == 30) p1 = JVS_RIGHT;
        if (frame == 45 || frame == 75 || frame == 105) p1 = JVS_B1;
        if (frame == 55 || frame == 85 || frame == 115) p1 = JVS_B1;
        if (frame == 35) p2 = JVS_DOWN;
        if (frame == 50 || frame == 80 || frame == 110) p2 = JVS_B1;
        if (frame == 60 || frame == 90 || frame == 120) p2 = JVS_B1;
        if (frame == 145 || frame == 165) { p1 = JVS_B1; p2 = JVS_B1; }
    } else {
        int m = (frame - 300) % 90;
        if (m < 12) p1 |= JVS_RIGHT; else if (m < 24) p1 |= JVS_LEFT;
        if (m == 14) p1 |= HOST_DASH;
        if (m == 26) p1 |= HOST_SJUMP;
        if (m == 32) p1 |= JVS_DOWN | JVS_B1;
        if (m == 46) p1 |= JVS_B3;
        if (m >= 10 && m < 22) p2 |= JVS_LEFT; else if (m >= 22 && m < 34) p2 |= JVS_RIGHT;
        if (m == 18) p2 |= JVS_DOWN | JVS_B4;
        if (m == 36) p2 |= JVS_B6;
    }
    *out_p1 = net_pack_input(p1);
    *out_p2 = net_pack_input(p2);
}

int replay_boot_canonical_match(const char* patch_id, uint32_t seed, int64_t timestamp_utc, uint8_t start_mode) {
    return boot_dc_match_canonical(patch_id, seed, timestamp_utc, start_mode);
}

int replay_boot_canonical_ready(const char* patch_id, int64_t timestamp_utc) {
    return boot_dc_canonical_ready(patch_id, timestamp_utc);
}

int replay_canonical_start(uint32_t seed, uint8_t start_mode) {
    return canonical_start(seed, start_mode);
}

void replay_scripted_match_inputs(int frame, uint16_t* out_p1, uint16_t* out_p2) {
    scripted_match_inputs(frame, out_p1, out_p2);
}

int replay_run_record_cli(const char* out_path, int frames, uint32_t seed) {
    const char* patch = cli_get_opt("patch");
    int f;
    if (frames <= 0) frames = 900;
    if (patch == NULL || patch[0] == 0) patch = patch_dll_active_id();
    if (!boot_dc_match_canonical(patch, seed, 946684800LL, MVC2R_START_CHAR_SELECT)) {
        host_log("REPLAY_RECORD FAIL: boot_dc_match_canonical failed for patch=%s", patch);
        return 1;
    }
    replay_rec_begin(out_path, patch, seed, 946684800LL, MVC2R_START_CHAR_SELECT, 0,
                     "P-TEST0001", "P-TEST0002", "Player1", "Player2", 1500, 1500);
    rd_discard = 1;
    for (f = 0; f < frames; f++) {
        uint16_t p1, p2;
        scripted_match_inputs(f, &p1, &p2);
        step_one_frame_with_inputs(p1, p2, 1);
        replay_rec_push_frame(p1, p2, 0);
        replay_rec_note_live((uint32_t)f + 1u);
    }
    if (!replay_rec_finish_and_save()) {
        host_log("REPLAY_RECORD FAIL: failed to write %s", out_path);
        return 1;
    }
    host_log("REPLAY_RECORD PASS path=%s frames=%d patch=%s", out_path, frames, patch);
    return 0;
}

int replay_run_verify_cli(const char* path) {
    REPLAY_STATUS st;
    uint32_t f;
    if (!replay_session_open(path)) {
        host_log("REPLAY_VERIFY FAIL: open failed for %s", path ? path : "(null)");
        return 1;
    }
    rd_discard = 1;
    replay_session_get_status(&st);
    for (f = 0; f < st.duration_frames; f++) {
        if (!replay_session_step_frame(0, 0)) {
            host_log("REPLAY_VERIFY FAIL: step failed at %u", f);
            replay_session_close();
            return 1;
        }
    }
    replay_session_get_status(&st);
    replay_session_close();
    if (st.checksum_mismatches != 0) {
        host_log("REPLAY_VERIFY FAIL mismatches=%u path=%s", st.checksum_mismatches, path);
        return 1;
    }
    host_log("REPLAY_VERIFY PASS frames=%u checks=%u mismatches=0 patch=%s",
             st.duration_frames, st.duration_frames / REPLAY_CHECKSUM_INTERVAL, st.patch_id);
    return 0;
}

int replay_run_takeover_test_cli(const char* path) {
    REPLAY_STATUS st;
    double seek_ms_fwd = 0.0, seek_ms_back = 0.0, seek_ms_sub = 0.0;
    uint64_t h_orig_480, h_take_p1_run1, h_take_p1_run2, h_recorded_480;
    uint32_t i, f;
    SAVESTATE* run1[21];
    SAVESTATE* cmp = NULL;
    int diffed = 0;

    memset(run1, 0, sizeof run1);
    if (!replay_session_open(path)) {
        host_log("TAKEOVER_TEST FAIL: failed to open %s", path ? path : "(null)");
        return 1;
    }
    rd_discard = 1;
    replay_session_get_status(&st);
    if (st.duration_frames < 500u) {
        host_log("TAKEOVER_TEST FAIL: replay too short (%u < 500)", st.duration_frames);
        replay_session_close();
        return 1;
    }
    for (f = 0; f < st.duration_frames; f++) {
        replay_session_step_frame(0, 0);
        if (f == 479u) h_recorded_480 = savestate_hash();
    }
    (void)h_recorded_480;

    /* Seek to keyframe-aligned 240 and worst-case unaligned 459 (19f fast-forward) */
    if (!replay_session_seek(480u, &seek_ms_fwd)) {
        replay_session_close();
        return 1;
    }
    h_orig_480 = savestate_hash();
    if (!replay_session_seek(240u, &seek_ms_back)) {
        replay_session_close();
        return 1;
    }
    if (!replay_session_seek(459u, &seek_ms_sub)) {
        replay_session_close();
        return 1;
    }
    if (seek_ms_sub >= 12.0) {
        host_log("TAKEOVER_TEST FAIL: sub-keyframe seek too slow (%.3f ms >= 12.0 ms)", seek_ms_sub);
        replay_session_close();
        return 1;
    }

    /* Enter Takeover P1 at frame 459, feed diverging P1 input for 21 frames to reach frame 480 */
    if (!replay_session_enter_takeover(0)) {
        host_log("TAKEOVER_TEST FAIL: enter_takeover failed");
        replay_session_close();
        return 1;
    }
    for (i = 0; i < 21u; i++) {
        replay_session_step_frame(net_pack_input(JVS_RIGHT | JVS_B3 | HOST_DASH), 0);
        run1[i] = savestate_alloc();      /* each frame kept, so a rerun that differs shows where */
        if (run1[i] != NULL) savestate_save(run1[i]);
    }
    h_take_p1_run1 = savestate_hash();
    if (h_take_p1_run1 == h_orig_480) {
        host_log("TAKEOVER_TEST FAIL: live P1 input did not diverge from original state");
        replay_session_close();
        return 1;
    }

    /* Reset Takeover (F7) and verify identical live rerun produces identical hash */
    if (!replay_session_reset_takeover()) {
        host_log("TAKEOVER_TEST FAIL: reset_takeover failed");
        replay_session_close();
        return 1;
    }
    cmp = savestate_alloc();
    for (i = 0; i < 21u; i++) {
        replay_session_step_frame(net_pack_input(JVS_RIGHT | JVS_B3 | HOST_DASH), 0);
        if (!diffed && cmp != NULL && run1[i] != NULL && savestate_save(cmp) &&
            savestate_fast_checksum(cmp) != savestate_fast_checksum(run1[i])) {
            char tag[32];
            snprintf(tag, sizeof tag, "takeover+%u", i + 1u);
            host_log("TAKEOVER_TEST rerun first differs %u frames after the checkpoint", i + 1u);
            savestate_diff_log(run1[i], cmp, tag, 60);
            diffed = 1;
        }
    }
    h_take_p1_run2 = savestate_hash();
    replay_session_close();
    savestate_free(cmp);
    for (i = 0; i < 21u; i++) savestate_free(run1[i]);

    if (h_take_p1_run1 != h_take_p1_run2) {
        host_log("TAKEOVER_TEST FAIL: reset_takeover determinism mismatch (%016llX != %016llX)",
                 (unsigned long long)h_take_p1_run1, (unsigned long long)h_take_p1_run2);
        return 1;
    }
    host_log("TAKEOVER_TEST PASS seek_aligned_ms=%.3f seek_sub_ms=%.3f diverged=1 reset_exact=1",
             seek_ms_back, seek_ms_sub);
    return 0;
}
