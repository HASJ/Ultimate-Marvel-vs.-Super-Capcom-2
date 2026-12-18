/* Shuma-Gorath's two Mystic Ray calls. The on-disc PL2D_VOI.BIN stays intact.
 * Only the retail DTPK layout below has these spare voice and instrument slots. */
#include "ray_samples.inc"

static void ray_put32(uint8_t* p, uint32_t value) {
    memcpy(p, &value, sizeof value);
}

static uint8_t* ray_voice_pack(const uint8_t* pack, int32_t size) {
    enum { BANK_SIZE = 0x1a9d8, TABLE = 0x1054, SAMPLES = 19, ENTRY = 16, INSTRUMENTS = 0x554 };
    static const uint8_t signature[] = { 'D','T','P','K', 0x46,0,0,0, 0xd8,0xa9,1,0 };
    const uint8_t* clips[] = { mystic_ray, hyper_mystic_ray };
    const unsigned lengths[] = { sizeof mystic_ray, sizeof hyper_mystic_ray };
    unsigned offset = BANK_SIZE + 4 + (SAMPLES + 2) * ENTRY;
    uint8_t* out;
    if (size != BANK_SIZE || memcmp(pack, signature, sizeof signature) ||
        pack[0x1ae] != 0x2d || pack[0x1b2] != 0x2d || pack[TABLE] != SAMPLES - 1 ||
        memcmp(pack + 0x3c, "\x54\x10\0\0", 4)) {
        return NULL;
    }
    /* Move the directory, keeping all the original sample addresses. */
    out = malloc(offset + lengths[0] + lengths[1]);
    if (!out) return NULL;
    memcpy(out, pack, size);
    memcpy(out + BANK_SIZE, pack + TABLE, 4 + SAMPLES * ENTRY);
    ray_put32(out + 0x3c, BANK_SIZE);
    ray_put32(out + BANK_SIZE, SAMPLES + 1);
    for (unsigned i = 0; i < 2; ++i) {
        uint8_t* entry = out + BANK_SIZE + 4 + (SAMPLES + i) * ENTRY;
        unsigned bytes = lengths[i], end = 2 * bytes - 4;
        ray_put32(entry, 0x03000000u | offset); /* AICA long ADPCM */
        ray_put32(entry + 4, (end << 16) | (end - 28));
        ray_put32(entry + 8, 0);
        ray_put32(entry + 12, bytes);
        memcpy(out + offset, clips[i], bytes);
        offset += bytes;
        for (unsigned side = 0; side < 2; ++side) {
            uint8_t* seq = out + (side ? 0x360 : 0x1b8);
            uint8_t* instruments = out + INSTRUMENTS + side * 22 * 64;
            uint8_t* dst = instruments + (18 + i) * 64;
            /* Voices 24/25 take the unused sequences at 40/41. Keep 40/41
             * silent like 42. Copy Stare's envelope and side-specific routing. */
            memcpy(seq + (24 + i) * 4, seq + (40 + i) * 4, 4);
            memcpy(seq + (40 + i) * 4, seq + 42 * 4, 4);
            memcpy(dst + 1, instruments + 7 * 64 + 1, 63);
            dst[2] = (uint8_t)(SAMPLES + i);
        }
    }
    ray_put32(out + 8, offset);
    return out;
}
