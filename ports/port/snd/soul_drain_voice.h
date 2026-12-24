/* Morrigan's "Soul Drain" call, her voice 27. The on-disc PL03_VOI.BIN stays intact.
 * Only the retail DTPK layout below has these spare voice and instrument slots. */
#include "soul_drain_samples.inc"

static void soul_put32(uint8_t* p, uint32_t value) {
    memcpy(p, &value, sizeof value);
}

static uint8_t* soul_drain_voice_pack(const uint8_t* pack, int32_t size) {
    enum { BANK_SIZE = 0x25744, TABLE = 0x10d4, SAMPLES = 20, ENTRY = 16, INSTRUMENTS = 0x554, SIDE = 23,
           SOUL_FIST = 10, SPARE = 19, VOICE = 27 };
    static const uint8_t signature[] = { 'D','T','P','K', 0x33,0,0,0, 0x44,0x57,2,0 };
    static const uint8_t spare_seq[2][6] = { { 0xc0,0xdf,0x13,0x7f,0x80,0xff }, { 0xc0,0xdf,0x2a,0x7f,0x80,0xff } };
    static const uint16_t spare_at[2] = { 0x343, 0x4eb };
    const unsigned bytes = sizeof soul_drain, offset = BANK_SIZE + 4 + (SAMPLES + 1) * ENTRY;
    uint8_t* out;
    uint8_t* entry;
    if (size != BANK_SIZE || memcmp(pack, signature, sizeof signature) ||
        pack[0x1ae] != 3 || pack[0x1b2] != 3 || pack[TABLE] != SAMPLES - 1 ||
        memcmp(pack + 0x3c, "\xd4\x10\0\0", 4) ||
        memcmp(pack + spare_at[0], spare_seq[0], 6) || memcmp(pack + spare_at[1], spare_seq[1], 6)) {
        return NULL;
    }
    /* Move the directory, keeping all the original sample addresses. */
    out = malloc(offset + bytes);
    if (!out) return NULL;
    memcpy(out, pack, size);
    memcpy(out + BANK_SIZE, pack + TABLE, 4 + SAMPLES * ENTRY);
    soul_put32(out + 0x3c, BANK_SIZE);
    soul_put32(out + BANK_SIZE, SAMPLES);
    entry = out + BANK_SIZE + 4 + SAMPLES * ENTRY;
    soul_put32(entry, 0x00800000u | offset); /* 8-bit samples, played once */
    soul_put32(entry + 4, (bytes - 2) << 16);
    soul_put32(entry + 8, 0);
    soul_put32(entry + 12, bytes);
    memcpy(out + offset, soul_drain, bytes);
    for (unsigned side = 0; side < 2; ++side) {
        uint8_t* seq = out + (side ? 0x360 : 0x1b8);
        uint8_t* instruments = out + INSTRUMENTS + side * SIDE * 64;
        uint8_t* dst = instruments + SPARE * 64;
        /* Voice 27 takes the unused sequence at 40, with the note's level from Soul Fist's (voice 20).
         * Keep 40 silent like 42. Copy Soul Fist's envelope and side-specific routing. */
        memcpy(seq + VOICE * 4, seq + 40 * 4, 4);
        memcpy(seq + 40 * 4, seq + 42 * 4, 4);
        out[spare_at[side] + 3] = 0x64;
        memcpy(dst + 1, instruments + SOUL_FIST * 64 + 1, 63);
        dst[2] = SAMPLES;
    }
    soul_put32(out + 8, offset + bytes);
    return out;
}
