/* Shuma-Gorath's four added calls: Mystic Ray 24, its hyper 25, Mystic Sniper 26, its hyper 27. The on-disc
 * PL2D_VOI.BIN stays intact. Only the retail DTPK layout below has these spare voices. */
#include "ray_samples.inc"
#include "sniper_samples.inc"

static void ray_put32(uint8_t* p, uint32_t value) {
    memcpy(p, &value, sizeof value);
}

static uint8_t* ray_voice_pack(const uint8_t* pack, int32_t size) {
    enum { BANK_SIZE = 0x1a9d8, VOICES = 0x1a8, TABLE = 0x1054, SAMPLES = 19, ENTRY = 16, KIT = 0x504, KIT_HEAD = 0x50,
           NOTES = 44, SIDE = 22, STARE = 7, CLIPS = 4, SEQ = 6,
           NEW_TABLE = BANK_SIZE, NEW_KIT = NEW_TABLE + 4 + (SAMPLES + CLIPS) * ENTRY,
           NEW_SEQ = NEW_KIT + KIT_HEAD + (NOTES + 2 * CLIPS) * 64, NEW_CLIPS = NEW_SEQ + 2 * CLIPS * 8 };
    static const uint8_t signature[] = { 'D','T','P','K', 0x46,0,0,0, 0xd8,0xa9,1,0 };
    static const uint8_t play[SEQ] = { 0xc0, 0xdf, 0, 0x7f, 0x80, 0xff };      /* note on, wait, end: as every call's */
    const uint8_t* clips[CLIPS] = { mystic_ray, hyper_mystic_ray, mystic_sniper, hyper_mystic_sniper };
    const unsigned lengths[CLIPS] = { sizeof mystic_ray, sizeof hyper_mystic_ray, sizeof mystic_sniper, sizeof hyper_mystic_sniper };
    unsigned offset = NEW_CLIPS, total = NEW_CLIPS;
    uint8_t* out;
    uint8_t* notes;
    if (size != BANK_SIZE || memcmp(pack, signature, sizeof signature) ||
        pack[0x1ae] != 0x2d || pack[0x1b2] != 0x2d || pack[TABLE] != SAMPLES - 1 ||
        memcmp(pack + 0x3c, "\x54\x10\0\0", 4) || memcmp(pack + 0x30, "\x04\x05\0\0", 4) ||
        pack[KIT] != 2 || pack[KIT + 0x10] != NOTES - 1) {
        return NULL;
    }
    for (unsigned i = 0; i < CLIPS; ++i) total += lengths[i];
    out = calloc(1, total);
    if (!out) return NULL;
    memcpy(out, pack, size);
    /* Move the sample directory and the kit of notes, which grow; the samples keep their addresses. */
    memcpy(out + NEW_TABLE, pack + TABLE, 4 + SAMPLES * ENTRY);
    memcpy(out + NEW_KIT, pack + KIT, KIT_HEAD + NOTES * 64);
    ray_put32(out + 0x3c, NEW_TABLE);
    ray_put32(out + 0x30, NEW_KIT);
    ray_put32(out + NEW_TABLE, SAMPLES + CLIPS - 1);
    out[NEW_KIT + 0x10] = NOTES + 2 * CLIPS - 1;
    notes = out + NEW_KIT + KIT_HEAD;
    for (unsigned i = 0; i < CLIPS; ++i) {
        uint8_t* entry = out + NEW_TABLE + 4 + (SAMPLES + i) * ENTRY;
        unsigned bytes = lengths[i], end = 2 * bytes - 4;
        ray_put32(entry, 0x03000000u | offset); /* AICA long ADPCM */
        ray_put32(entry + 4, (end << 16) | (end - 28));
        ray_put32(entry + 12, bytes);
        memcpy(out + offset, clips[i], bytes);
        offset += bytes;
        for (unsigned side = 0; side < 2; ++side) {
            unsigned n = NOTES + side * CLIPS + i, at = NEW_SEQ + (side * CLIPS + i) * 8;
            uint8_t* note = notes + n * 64;
            /* Voices 24 to 27 are empty in the retail bank. Copy Stare's envelope and side-specific routing. */
            memcpy(note, notes + (side * SIDE + STARE) * 64, 64);
            note[0] = (uint8_t)n;
            note[2] = (uint8_t)(SAMPLES + i);
            memcpy(out + at, play, SEQ);
            out[at + 2] = (uint8_t)n;
            ray_put32(out + (side ? 0x360 : 0x1b8) + (24 + i) * 4, at - VOICES);
        }
    }
    ray_put32(out + 8, total);
    return out;
}
