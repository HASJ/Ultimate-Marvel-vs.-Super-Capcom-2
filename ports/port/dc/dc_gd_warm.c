/*
 * dc_gd_warm.c  Windows: the disc folder's files opened, read through and closed on a thread of their own, ahead of
 * the game. The first open of a file the virus scanner has not seen costs the opening thread about 7 ms whatever the
 * file's size, and a fight's load frame opens several; once a file is seen, an open costs under 0.1 ms, from any
 * thread, and the read that follows comes from the file cache. The thread runs below normal priority and calls Win32
 * alone (no C library, no allocation, no log): the process may end while it runs, and a thread ended inside the C
 * library can leave a lock held that the exit then waits for. The main thread writes its line once it is done.
 * Started by the host (dc_gd_warm, MVC2_DISC_WARM); only in folder mode, never for a disc image.
 */

#include <stdint.h>
#include <stdio.h>

#include "naomi_host.h"

#ifdef _WIN32
#include <windows.h>

#define WARM_MAX_FILE (64u << 20)   /* DUMMY.DAT (420 MiB) is never opened */
#define WARM_BUF (1u << 20)

/* three passes, in the order the game opens its files (MVC2_FRAMELOG's "fl open" lines of a start-up run): what the
   boot and the menus open, then the characters' files (PL*), then the rest; a pass leaves out an earlier pass's files */
static const char* const warm_pass1[] = { "AICADRV.BIN", "SE_*", "FONT.BIN", "DEBUG.BIN", "VS4.BIN", "ERR_MES.BIN",
                                          "DM*", "SEL*", "EFKY*", "ADX_SELC.BIN", NULL };
static const char* const warm_pass2[] = { "PL*", NULL };
static const char* const warm_pass3[] = { "*", NULL };
static const char* const* const warm_pass[] = { warm_pass1, warm_pass2, warm_pass3 };
#define WARM_PASSES 3

static char warm_dir[2][1024];          /* the overlay folder (or ""), then the disc folder */
static unsigned char warm_buf[WARM_BUF];
static HANDLE warm_thread;
static volatile LONG warm_stop_flag, warm_done;
static int warm_logged, warm_complete;  /* the main thread's */
/* the thread's results, read once warm_done is set */
static DWORD warm_files;
static uint64_t warm_bytes;
static double warm_secs, warm_pass_secs[3];   /* in all, and when each pass ended */
static int warm_all;                    /* every file read, not stopped */

/* to = a + "\\" + b, cut to size; no C library */
static void warm_join(char* to, size_t size, const char* a, const char* b) {
    size_t n = 0;
    while (*a != 0 && n + 1 < size) {
        to[n++] = *a++;
    }
    if (n + 1 < size) {
        to[n++] = '\\';
    }
    while (*b != 0 && n + 1 < size) {
        to[n++] = *b++;
    }
    to[n] = 0;
}

/* a file opened, read through and closed; 0 when told to stop */
static int warm_file(const char* path) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    DWORD got;
    if (h == INVALID_HANDLE_VALUE) {
        return 1;
    }
    warm_files++;
    while (!warm_stop_flag && ReadFile(h, warm_buf, WARM_BUF, &got, NULL) && got > 0) {
        warm_bytes += got;
    }
    CloseHandle(h);
    return !warm_stop_flag;
}

static char warm_upper(char c) {
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}

/* name matches pattern, whose '*' stands for any run of characters; letters of either case */
static int warm_like(const char* name, const char* pattern) {
    if (*pattern == '*') {
        do {
            if (warm_like(name, pattern + 1)) {
                return 1;
            }
        } while (*name++ != 0);
        return 0;
    }
    if (*pattern == 0) {
        return *name == 0;
    }
    return warm_upper(*name) == warm_upper(*pattern) && warm_like(name + 1, pattern + 1);
}

/* the pass a file name falls in */
static unsigned warm_pass_of(const char* name) {
    unsigned p, i;
    for (p = 0; p < WARM_PASSES; p++) {
        for (i = 0; warm_pass[p][i] != NULL; i++) {
            if (warm_like(name, warm_pass[p][i])) {
                return p;
            }
        }
    }
    return WARM_PASSES;
}

/* dir's files of pass p (not in a subfolder); 0 when told to stop */
static int warm_folder(const char* dir, unsigned p) {
    char path[1200];
    WIN32_FIND_DATAA fd;
    HANDLE find;
    int go = 1;
    warm_join(path, sizeof path, dir, "*");
    find = FindFirstFileA(path, &fd);
    if (find == INVALID_HANDLE_VALUE) {
        return 1;
    }
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && fd.nFileSizeHigh == 0 &&
            fd.nFileSizeLow <= WARM_MAX_FILE && warm_pass_of(fd.cFileName) == p) {
            warm_join(path, sizeof path, dir, fd.cFileName);
            go = warm_file(path);
        }
    } while (go && !warm_stop_flag && FindNextFileA(find, &fd));
    FindClose(find);
    return go && !warm_stop_flag;
}

static DWORD WINAPI warm_main(LPVOID arg) {
    LARGE_INTEGER t0, t1, hz;
    unsigned p, d;
    (void)arg;
    QueryPerformanceFrequency(&hz);
    QueryPerformanceCounter(&t0);
    for (p = 0; p < WARM_PASSES && !warm_stop_flag; p++) {
        for (d = 0; d < 2 && !warm_stop_flag; d++) {
            if (warm_dir[d][0] != 0) {
                warm_folder(warm_dir[d], p);
            }
        }
        QueryPerformanceCounter(&t1);
        warm_pass_secs[p] = (double)(t1.QuadPart - t0.QuadPart) / (double)hz.QuadPart;
    }
    QueryPerformanceCounter(&t1);
    warm_all = !warm_stop_flag;
    warm_secs = (double)(t1.QuadPart - t0.QuadPart) / (double)hz.QuadPart;
    InterlockedExchange(&warm_done, 1);
    return 0;
}

/* the thread's line, once it is done */
static void warm_note(void) {
    if (warm_thread != NULL && !warm_logged && warm_done) {
        warm_logged = 1;
        warm_complete = warm_all;
        host_log("disc warm-up: %lu files, %.1f MiB in %.2f s%s (passes ended at %.2f, %.2f and %.2f s)",
                 (unsigned long)warm_files, (double)warm_bytes / (1024.0 * 1024.0), warm_secs,
                 warm_all ? "" : " (stopped)", warm_pass_secs[0], warm_pass_secs[1], warm_pass_secs[2]);
    }
}

void dc_gd_warm_start(const char* overlay_dir, const char* disc_dir) {
    if (warm_thread != NULL || warm_complete || disc_dir == NULL || disc_dir[0] == 0) {
        return;
    }
    snprintf(warm_dir[0], sizeof warm_dir[0], "%s", overlay_dir != NULL ? overlay_dir : "");
    snprintf(warm_dir[1], sizeof warm_dir[1], "%s", disc_dir);
    warm_stop_flag = warm_done = 0;
    warm_logged = 0;
    warm_files = 0;
    warm_bytes = 0;
    warm_pass_secs[0] = warm_pass_secs[1] = warm_pass_secs[2] = 0.0;
    /* made suspended, so that it never runs at the priority of the thread that made it */
    warm_thread = CreateThread(NULL, 64 * 1024, warm_main, NULL, CREATE_SUSPENDED, NULL);
    if (warm_thread == NULL) {
        host_log("disc warm-up: no thread (error %lu)", (unsigned long)GetLastError());
        return;
    }
    SetThreadPriority(warm_thread, THREAD_PRIORITY_BELOW_NORMAL);
    ResumeThread(warm_thread);
    host_log("disc warm-up: started on %s%s%s", disc_dir, warm_dir[0][0] != 0 ? " and " : "", warm_dir[0]);
}

void dc_gd_warm_poll(void) {
    if (warm_thread != NULL && !warm_logged && warm_done) {
        warm_note();
    }
}

void dc_gd_warm_stop(void) {
    if (warm_thread == NULL) {
        return;
    }
    InterlockedExchange(&warm_stop_flag, 1);
    WaitForSingleObject(warm_thread, INFINITE);
    warm_note();
    CloseHandle(warm_thread);
    warm_thread = NULL;
}

#else

void dc_gd_warm_start(const char* overlay_dir, const char* disc_dir) {
    (void)overlay_dir;
    (void)disc_dir;
}

void dc_gd_warm_poll(void) {
}

void dc_gd_warm_stop(void) {
}

#endif
