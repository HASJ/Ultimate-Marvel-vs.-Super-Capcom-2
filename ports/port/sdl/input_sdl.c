/*
 * input_sdl.c  The players' controls: the keyboard and up to two game controllers, kept in mvc2.cfg
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdl_front.h"

#include "naomi_host.h"
#include "naomi_input.h"
#include "input_sdl.h"

const INPUT_ACTION input_actions[ACTIONS] = {
    { "up", JVS_UP },      { "down", JVS_DOWN }, { "left", JVS_LEFT }, { "right", JVS_RIGHT },
    { "b1", JVS_B1 },      { "b2", JVS_B2 },     { "b3", JVS_B3 },     { "b4", JVS_B4 },
    { "b5", JVS_B5 },      { "b6", JVS_B6 },     { "start", JVS_START }, { "coin", 0 },
    { "dash", HOST_DASH }, { "superjump", HOST_SJUMP },
};

BINDING bindings[2][ACTIONS][MAX_BINDINGS];
BINDING extra_bindings[2][INPUT_EXTRAS][MAX_BINDINGS];
int extra_action[2][INPUT_EXTRAS];

static SDL_Gamepad* pads[2];

#define KEY(k) { BIND_KEY, SDL_SCANCODE_##k, 0 }
#define BUTTON(b) { BIND_BUTTON, SDL_GAMEPAD_BUTTON_##b, 0 }
#define AXIS(a, dir) { BIND_AXIS, SDL_GAMEPAD_AXIS_##a, dir }

static const BINDING pad_defaults[ACTIONS][4] = {
    { BUTTON(DPAD_UP), AXIS(LEFTY, -1) },
    { BUTTON(DPAD_DOWN), AXIS(LEFTY, 1) },
    { BUTTON(DPAD_LEFT), AXIS(LEFTX, -1) },
    { BUTTON(DPAD_RIGHT), AXIS(LEFTX, 1) },
    { BUTTON(WEST) },
    { BUTTON(NORTH) },
    { { BIND_NONE } },
    { BUTTON(SOUTH) },
    { BUTTON(EAST) },
    { { BIND_NONE } },
    { BUTTON(START) },
    { { BIND_NONE } },
    { { BIND_NONE } },
    { { BIND_NONE } },
};

static const BINDING key_defaults[2][ACTIONS] = {
    { KEY(UP), KEY(DOWN), KEY(LEFT), KEY(RIGHT), KEY(A), KEY(S), KEY(D), KEY(Z), KEY(X), KEY(C), KEY(1), KEY(5), KEY(F), KEY(V) },
    { KEY(I), KEY(K), KEY(J), KEY(L), KEY(R), KEY(T), KEY(Y), KEY(B), KEY(G), KEY(H), KEY(2), { BIND_NONE }, { BIND_NONE }, { BIND_NONE } },
};

static const BINDING extra_pad_defaults[INPUT_EXTRAS] = {
    BUTTON(LEFT_SHOULDER), BUTTON(RIGHT_SHOULDER),
    AXIS(LEFT_TRIGGER, 1), AXIS(RIGHT_TRIGGER, 1),
    BUTTON(LEFT_STICK), BUTTON(RIGHT_STICK),
    BUTTON(BACK),
};

static const BINDING extra_key_defaults[2][INPUT_EXTRAS] = {
    { KEY(Q), KEY(W), KEY(E), KEY(3), KEY(4), KEY(6), KEY(7) },
    { { BIND_NONE }, { BIND_NONE }, { BIND_NONE }, { BIND_NONE }, { BIND_NONE }, { BIND_NONE }, { BIND_NONE } },
};

static const int extra_action_defaults[INPUT_EXTRAS] = {
    XA_A1, XA_A1, XA_A2, XA_A2, XA_NONE, XA_NONE, XA_COIN,
};

void input_defaults(int pl, int action) {
    int i, n = 0;
    memset(bindings[pl][action], 0, sizeof bindings[pl][action]);
    if (key_defaults[pl][action].type != BIND_NONE) {
        bindings[pl][action][n++] = key_defaults[pl][action];
    }
    for (i = 0; i < 4 && pad_defaults[action][i].type != BIND_NONE && n < MAX_BINDINGS; i++) {
        bindings[pl][action][n++] = pad_defaults[action][i];
    }
}

void input_extra_defaults(int pl, int slot) {
    int n = 0;
    memset(extra_bindings[pl][slot], 0, sizeof extra_bindings[pl][slot]);
    if (extra_key_defaults[pl][slot].type != BIND_NONE) {
        extra_bindings[pl][slot][n++] = extra_key_defaults[pl][slot];
    }
    if (extra_pad_defaults[slot].type != BIND_NONE && n < MAX_BINDINGS) {
        extra_bindings[pl][slot][n++] = extra_pad_defaults[slot];
    }
    extra_action[pl][slot] = extra_action_defaults[slot];
}

void input_init(void) {
    int pl, a, s;
    for (pl = 0; pl < 2; pl++) {
        for (a = 0; a < ACTIONS; a++) {
            input_defaults(pl, a);
        }
        for (s = 0; s < INPUT_EXTRAS; s++) {
            input_extra_defaults(pl, s);
        }
    }
    /* layouts SDL lacks */
    SDL_AddGamepadMappingsFromFile(host_save_path("gamecontrollerdb.txt"));
    input_load();
}

/* key:NAME, pad:BUTTON, or pad:AXIS+ or - */
const char* binding_name(const BINDING* b, char* buf, size_t size) {
    switch (b->type) {
    case BIND_KEY:
        snprintf(buf, size, "key:%s", SDL_GetScancodeName(b->code));
        break;
    case BIND_BUTTON:
        snprintf(buf, size, "pad:%s", SDL_GetGamepadStringForButton(b->code));
        break;
    case BIND_AXIS:
        snprintf(buf, size, "pad:%s%c", SDL_GetGamepadStringForAxis(b->code), b->dir < 0 ? '-' : '+');
        break;
    default:
        snprintf(buf, size, "none");
    }
    return buf;
}

static int binding_parse(const char* s, size_t n, BINDING* b) {
    char name[64];
    if (n < 5 || n - 4 >= sizeof name) {
        return 0;
    }
    memcpy(name, s + 4, n - 4);
    name[n - 4] = 0;
    if (strncmp(s, "key:", 4) == 0) {
        b->type = BIND_KEY;
        b->code = SDL_GetScancodeFromName(name);
        b->dir = 0;
        return b->code != SDL_SCANCODE_UNKNOWN;
    }
    if (strncmp(s, "pad:", 4) != 0) {
        return 0;
    }
    if (name[n - 5] == '+' || name[n - 5] == '-') {
        b->type = BIND_AXIS;
        b->dir = name[n - 5] == '-' ? -1 : 1;
        name[n - 5] = 0;
        b->code = SDL_GetGamepadAxisFromString(name);
        return b->code != SDL_GAMEPAD_AXIS_INVALID;
    }
    b->type = BIND_BUTTON;
    b->code = SDL_GetGamepadButtonFromString(name);
    b->dir = 0;
    return b->code != SDL_GAMEPAD_BUTTON_INVALID;
}

static int binding_equal(const BINDING* a, const BINDING* b) {
    return a->type == b->type && a->code == b->code && a->dir == b->dir;
}

static void parse_binding_list(const char* v, BINDING row[MAX_BINDINGS]) {
    int n = 0;
    memset(row, 0, sizeof(BINDING) * MAX_BINDINGS);
    /* split at ", " before key: or pad:, since a key's name can hold either */
    while (*v != 0 && n < MAX_BINDINGS) {
        const char* end = v;
        while ((end = strstr(end + 1, ", ")) != NULL && strncmp(end + 2, "key:", 4) != 0 &&
               strncmp(end + 2, "pad:", 4) != 0) {
        }
        if (end == NULL) {
            end = v + strlen(v);
        }
        if (binding_parse(v, (size_t)(end - v), &row[n])) {
            n++;
        } else {
            memset(&row[n], 0, sizeof row[n]);
        }
        v = *end != 0 ? end + 2 : end;
    }
}

static void format_binding_list(const BINDING row[MAX_BINDINGS], char* buf, size_t size) {
    int i;
    size_t len = 0;
    buf[0] = 0;
    for (i = 0; i < MAX_BINDINGS && row[i].type != BIND_NONE; i++) {
        char one[40];
        binding_name(&row[i], one, sizeof one);
        if (len < size) {
            int n = snprintf(buf + len, size - len, "%s%s", i > 0 ? ", " : "", one);
            if (n > 0) {
                len += (size_t)n;
            }
        }
    }
    if (i == 0) {
        snprintf(buf, size, "none");
    }
}

static void setting_name(int pl, int action, char* buf, size_t size) {
    snprintf(buf, size, "p%d %s", pl + 1, input_actions[action].name);
}

static void extra_setting_name(int pl, int slot, const char* suffix, char* buf, size_t size) {
    snprintf(buf, size, "p%d %s%s", pl + 1, extra_slot_names[slot], suffix);
}

static void strip_from_row(BINDING row[MAX_BINDINGS], const BINDING* b, int drop_device, int pad) {
    int i, j;
    for (i = j = 0; i < MAX_BINDINGS && row[i].type != BIND_NONE; i++) {
        const BINDING* o = &row[i];
        if (!binding_equal(o, b) && !(drop_device && (o->type != BIND_KEY) == pad)) {
            row[j++] = *o;
        }
    }
    for (; j < MAX_BINDINGS; j++) {
        memset(&row[j], 0, sizeof row[j]);
    }
}

static void apply_binding(int pl, BINDING target[MAX_BINDINGS], const BINDING* b) {
    int a, s, i;
    int pad = b->type != BIND_KEY;
    for (a = 0; a < ACTIONS; a++) {
        strip_from_row(bindings[pl][a], b, bindings[pl][a] == target, pad);
    }
    for (s = 0; s < INPUT_EXTRAS; s++) {
        strip_from_row(extra_bindings[pl][s], b, extra_bindings[pl][s] == target, pad);
    }
    for (i = 0; i < MAX_BINDINGS - 1 && target[i].type != BIND_NONE; i++) {
    }
    target[i] = *b;
}

void input_extras_dedupe(int pl, const int has_line[INPUT_EXTRAS]) {
    int s, a, i;
    for (s = 0; s < INPUT_EXTRAS; s++) {
        if (has_line != NULL && has_line[s]) {
            continue;
        }
        for (a = 0; a < ACTIONS; a++) {
            for (i = 0; i < MAX_BINDINGS && bindings[pl][a][i].type != BIND_NONE; i++) {
                strip_from_row(extra_bindings[pl][s], &bindings[pl][a][i], 0, 0);
            }
        }
    }
}

void input_load(void) {
    int pl, a, s;
    for (pl = 0; pl < 2; pl++) {
        int has_line[INPUT_EXTRAS] = { 0 };
        for (a = 0; a < ACTIONS; a++) {
            char key[32];
            const char* v;
            setting_name(pl, a, key, sizeof key);
            v = config_get(key);
            if (v != NULL) {
                parse_binding_list(v, bindings[pl][a]);
            }
        }
        for (s = 0; s < INPUT_EXTRAS; s++) {
            char key[32];
            const char* v;
            extra_setting_name(pl, s, "", key, sizeof key);
            v = config_get(key);
            if (v != NULL) {
                has_line[s] = 1;
                parse_binding_list(v, extra_bindings[pl][s]);
            }
            extra_setting_name(pl, s, " action", key, sizeof key);
            v = config_get(key);
            if (v != NULL) {
                int act = extra_action_find(v);
                if (act >= 0) {
                    extra_action[pl][s] = act;
                }
            }
        }
        input_extras_dedupe(pl, has_line);
    }
}

/* those changed, and those mvc2.cfg has already */
void input_save(int pl) {
    int a, s, same;
    for (a = 0; a < ACTIONS; a++) {
        char key[32], value[MAX_BINDINGS * 48];
        BINDING now[MAX_BINDINGS];
        setting_name(pl, a, key, sizeof key);
        memcpy(now, bindings[pl][a], sizeof now);
        input_defaults(pl, a);
        same = memcmp(now, bindings[pl][a], sizeof now) == 0;
        memcpy(bindings[pl][a], now, sizeof now);
        if (same && config_get(key) == NULL) {
            continue;
        }
        format_binding_list(bindings[pl][a], value, sizeof value);
        config_set(key, value);
    }
    for (s = 0; s < INPUT_EXTRAS; s++) {
        char key[32], value[MAX_BINDINGS * 48];
        BINDING now_b[MAX_BINDINGS];
        int now_a, same_b, same_a;
        memcpy(now_b, extra_bindings[pl][s], sizeof now_b);
        now_a = extra_action[pl][s];
        input_extra_defaults(pl, s);
        same_b = memcmp(now_b, extra_bindings[pl][s], sizeof now_b) == 0;
        same_a = now_a == extra_action[pl][s];
        memcpy(extra_bindings[pl][s], now_b, sizeof now_b);
        extra_action[pl][s] = now_a;

        extra_setting_name(pl, s, "", key, sizeof key);
        if (!same_b || config_get(key) != NULL) {
            format_binding_list(extra_bindings[pl][s], value, sizeof value);
            config_set(key, value);
        }
        extra_setting_name(pl, s, " action", key, sizeof key);
        if (!same_a || config_get(key) != NULL) {
            int act = extra_action[pl][s];
            if (act < 0 || act >= XA_COUNT) {
                act = XA_NONE;
            }
            config_set(key, extra_actions[act].name);
        }
    }
}

/* a key replaces the action's keys, a button or axis its controller's */
void input_set(int pl, int action, const BINDING* b) {
    apply_binding(pl, bindings[pl][action], b);
}

void input_extra_set(int pl, int slot, const BINDING* b) {
    apply_binding(pl, extra_bindings[pl][slot], b);
}

void input_event(const SDL_Event* e) {
    int i;
    if (e->type == SDL_EVENT_GAMEPAD_ADDED) {
        SDL_JoystickID id = pad_added_id(e);
        for (i = 0; i < 2; i++) {
            if (pads[i] != NULL && SDL_GetGamepadID(pads[i]) == id) {
                return;
            }
        }
        for (i = 0; i < 2 && pads[i] != NULL; i++) {
        }
        if (i < 2) {
            pads[i] = pad_open_added(e);
            if (pads[i] != NULL) {
                host_log("player %d: %s", i + 1, SDL_GetGamepadName(pads[i]));
            }
        }
    } else if (e->type == SDL_EVENT_GAMEPAD_REMOVED) {
        for (i = 0; i < 2; i++) {
            if (pads[i] != NULL && SDL_GetGamepadID(pads[i]) == e->gdevice.which) {
                host_log("player %d: controller gone", i + 1);
                SDL_CloseGamepad(pads[i]);
                pads[i] = NULL;
            }
        }
    }
}

SDL_Gamepad* input_pad(int pl) {
    return pads[pl];
}

int input_pad_player(SDL_JoystickID id) {
    int i;
    for (i = 0; i < 2; i++) {
        if (pads[i] != NULL && SDL_GetGamepadID(pads[i]) == id) {
            return i;
        }
    }
    return -1;
}

int input_select_held(int pl) {
    int i;
    for (i = 0; i < MAX_BINDINGS && extra_bindings[pl][INPUT_EXTRAS - 1][i].type != BIND_NONE; i++) {
        if (input_held(pl, &extra_bindings[pl][INPUT_EXTRAS - 1][i])) {
            return 1;
        }
    }
    return 0;
}

int input_menu_combo(int pl) {
    return pads[pl] != NULL &&
           ((SDL_GetGamepadButton(pads[pl], SDL_GAMEPAD_BUTTON_BACK) &&
             SDL_GetGamepadButton(pads[pl], SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) ||
            (SDL_GetGamepadButton(pads[pl], SDL_GAMEPAD_BUTTON_LEFT_STICK) &&
             SDL_GetGamepadButton(pads[pl], SDL_GAMEPAD_BUTTON_RIGHT_STICK)));
}

static int keys_off;

void input_keys_off(int off) {
    int n, i;
    const bool* st;
    if (off || !keys_off) {
        keys_off = off;
        return;
    }
    st = SDL_GetKeyboardState(&n);
    for (i = 0; i < n && !st[i]; i++) {
    }
    keys_off = i < n;       /* on again once no key is held, so a key that closed a name box does not reach the game */
}

int input_held(int pl, const BINDING* b) {
    switch (b->type) {
    case BIND_KEY:
        return !keys_off && key_held(b->code);
    case BIND_BUTTON:
        return pads[pl] != NULL && SDL_GetGamepadButton(pads[pl], b->code);
    case BIND_AXIS:
        return pads[pl] != NULL && SDL_GetGamepadAxis(pads[pl], b->code) * b->dir > 16384;
    }
    return 0;
}

void input_read(HOST_INPUT* in) {
    static int coin_held;
    int pl, a, s, i, coin = 0;
    for (pl = 0; pl < 2; pl++) {
        int held[INPUT_EXTRAS] = { 0 };
        int c = 0;
        for (a = 0; a < ACTIONS; a++) {
            for (i = 0; i < MAX_BINDINGS && bindings[pl][a][i].type != BIND_NONE; i++) {
                if (input_held(pl, &bindings[pl][a][i])) {
                    if (input_actions[a].bit != 0) {
                        in->player[pl] |= input_actions[a].bit;
                    } else {
                        coin = 1;
                    }
                }
            }
        }
        for (s = 0; s < INPUT_EXTRAS; s++) {
            for (i = 0; i < MAX_BINDINGS && extra_bindings[pl][s][i].type != BIND_NONE; i++) {
                if (input_held(pl, &extra_bindings[pl][s][i])) {
                    held[s] = 1;
                    break;
                }
            }
        }
        in->player[pl] = input_socd(in->player[pl]);
        in->player[pl] = extra_apply(in->player[pl], held, extra_action[pl], &c);
        if (c) {
            coin = 1;
        }
    }
    input_opposites(in);
    for (pl = 0; pl < 2; pl++) {
        if (input_menu_combo(pl)) {
            coin_held = 1;          /* not from the controls screen's buttons */
        }
    }
    in->coin = coin && !coin_held;
    coin_held = coin;
}
