#include "test.h"
#include "../../../include/key.h"
#include "../../../include/button_pair.h"

void suite_button_pair(void);
void suite_button_pair(void)
{
    const unsigned pairs[] = { KEY_PUNCH, KEY_KICK, KEY_LIGHT, KEY_HEAVY };
    for (int i = 0; i < 4; ++i) {
        unsigned pair = pairs[i], low = pair & -pair;
        for (int order = 0; order < 2; ++order) {
            unsigned first = order ? low : pair ^ low;
            for (int gap = 0; gap <= 5; ++gap) {
                for (int limit = 0; limit <= 3; ++limit) {
                    CHECK(button_pair_pressed(pair, limit, pair | KEY_LEFT,
                        gap >= 1 ? first : 0, gap >= 2 ? first : 0,
                        gap >= 3 ? first : 0, gap >= 4 ? first : 0) == (gap <= limit));
                }
            }
            CHECK(!button_pair_pressed(pair, 3, pair, pair, 0, 0, 0));
            CHECK(!button_pair_pressed(pair, 3, pair ^ first, first, 0, 0, 0));
            CHECK(button_pair_pressed(pair, 3, pair, first, 0, first, first));
        }
    }
}
