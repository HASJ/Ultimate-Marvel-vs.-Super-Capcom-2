/* port_host: what the port's sound code asks of the game's host, answered for the tools: no frames of a game, no
 * netplay, no config file, no log, no command line, no streams. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "../../../ports/port/env/host_env.h"
#include "naomi_host.h"
#include "naomi_state.h"
#include "snd.h"

uint32_t host_ram_size = NAOMI_RAM_SIZE;
int board_resim;
unsigned board_runs;

unsigned host_frame(void)
{
    return 0;
}

int host_is_netplay_canonical(void)
{
    return 0;
}

void host_log(const char *fmt, ...)
{
    (void)fmt;
}

/* the sound RAM: the one block the sound code keeps, for as long as the program runs */
void *host_keep_block(size_t size)
{
    static void *block;
    static size_t have;
    if (size > have) {
        free(block);
        block = malloc(size);
        have = block ? size : 0;
    }
    return block;
}

const char *config_get(const char *key)
{
    (void)key;
    return NULL;
}

void config_set(const char *key, const char *value)
{
    (void)key;
    (void)value;
}

const char *cli_get_opt(const char *name)
{
    (void)name;
    return NULL;
}

int cli_has_flag(const char *name)
{
    (void)name;
    return 0;
}

/* s3l.c, the music's streams: not built here */
void s3l_stage(void)
{
}

void s3l_state(STATE_ADD add)
{
    (void)add;
}

/* port/env/host_env.h: no table of the port's switches here, the environment is read as it is */
const char *host_env_str(const char *name)
{
    return getenv(name);
}

int host_env_int(const char *name, int def)
{
    const char *v = getenv(name);
    return v ? atoi(v) : def;
}

int host_scripted_run(void)
{
    return getenv("MVC2_FRAMES") != NULL;
}

int host_env_flag(const char *name, int def, int was)
{
    const char *v = getenv(name);
    (void)was;
    return v ? host_env_word_on(v) : def;
}
