#include <winsock2.h>

#include "game_reload.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

static char *line_of(const char *f, ...) UTIL_PRINTF(1, 2);
static char *line_of(const char *f, ...)
{
    StrBuf sb;
    sb_init(&sb);
    va_list ap;
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    return sb_take(&sb);
}

/* The port resolves MVC2_CONFIG against its own folder, and a ".cfg" path means that file's folder
 * (ports/port/sdl/start.c, resolve_config_paths). */
char *game_reload_port_file(const char *dist)
{
    const char *cfg = getenv("MVC2_CONFIG");
    if (!cfg || !cfg[0]) return line_of("%s\\mvc2_ipc.port", dist);
    bool absolute = cfg[0] == '\\' || cfg[0] == '/' || cfg[1] == ':';
    char *path = absolute ? util_xstrdup(cfg) : line_of("%s\\%s", dist, cfg);
    size_t n = strlen(path);
    if (n >= 4 && !_stricmp(path + n - 4, ".cfg")) {
        char *a = strrchr(path, '\\'), *b = strrchr(path, '/');
        char *sep = a > b ? a : b;
        if (sep) *sep = 0;
    } else if (n && (path[n - 1] == '\\' || path[n - 1] == '/')) {
        path[n - 1] = 0;
    }
    char *file = line_of("%s\\mvc2_ipc.port", path);
    free(path);
    return file;
}

static unsigned read_port(const char *port_file)
{
    FILE *f = fopen(port_file, "r");
    unsigned port = 0;
    if (!f) return 0;
    if (fscanf(f, "%u", &port) != 1 || port > 65535u) port = 0;
    fclose(f);
    return port;
}

bool game_reload_send(const char *port_file, int char_id, unsigned wait_ms, bool (*stop)(void *), void *ctx,
                      char **line)
{
    unsigned port = read_port(port_file);
    if (!port) {
        *line = line_of("the game has not said where it listens (no port in %s): it may still be starting", port_file);
        return false;
    }
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        *line = util_xstrdup("Windows sockets could not be started");
        return false;
    }
    bool ok = false;
    *line = NULL;
    struct sockaddr_in dst;
    memset(&dst, 0, sizeof dst);
    dst.sin_family = AF_INET;
    dst.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    dst.sin_port = htons((u_short)port);
    char message[32];
    int len = snprintf(message, sizeof message, "RELOAD %02X", char_id & 0xff);
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    /* connected: only that port's answer is taken, and a closed port is reported */
    if (s == INVALID_SOCKET || connect(s, (const struct sockaddr *)&dst, sizeof dst) != 0 ||
        send(s, message, len, 0) != len) {
        *line = line_of("the message could not be sent to port %u", port);
    } else {
        ULONGLONG t0 = GetTickCount64();
        while (!*line && GetTickCount64() - t0 < wait_ms && !(stop && stop(ctx))) {
            fd_set fds;
            FD_ZERO(&fds);
            FD_SET(s, &fds);
            struct timeval tv = {0, 100000};
            if (select(0, &fds, NULL, NULL, &tv) <= 0) continue;
            char reply[512];
            int n = recv(s, reply, (int)sizeof reply - 1, 0);
            if (n < 0) {
                *line = line_of("nothing listens on port %u: the game may have closed, or still be starting", port);
                break;
            }
            reply[n] = 0;
            ok = !strncmp(reply, "RELOAD ", 7) && strstr(reply, " OK:") != NULL;
            *line = util_xstrdup(reply);
        }
        if (!*line) *line = line_of("the game did not answer on port %u in %u s", port, wait_ms / 1000);
    }
    if (s != INVALID_SOCKET) closesocket(s);
    WSACleanup();
    return ok;
}
