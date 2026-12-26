#include <process.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <tcl.h>

#include "app_test.h"
#include "input_log.h"
#include "key_event_fixture.h"
#include "test.h"

typedef struct {
    HDESK desktop;
    void (*suite)(void);
    InputLog *log; /* what the suite reads, when the runner notes it */
} KeyEventSuite;

static __thread bool private_desktop;

static unsigned __stdcall run_suite(void *context)
{
    const KeyEventSuite *run = context;
    if (!SetThreadDesktop(run->desktop)) {
        fprintf(stderr, "key event tests: cannot attach to private desktop (%lu)\n", GetLastError());
        return 1;
    }
    private_desktop = true;
    if (run->log) input_log_push(run->log);
    run->suite();
    if (run->log) input_log_pop();
    Tcl_FinalizeThread();
    return 0;
}

void key_event_suite(void (*suite)(void))
{
    static unsigned serial;
    char name[64];
    snprintf(name, sizeof name, "mvc2-key-tests-%lu-%u", GetCurrentProcessId(), ++serial);
    HDESK desktop = CreateDesktopA(name, NULL, NULL, 0, GENERIC_ALL, NULL);
    CHECK(desktop != NULL);
    if (!desktop) return;

    /* The runner waits here so the suite retains exclusive access to its test state. */
    KeyEventSuite run = { desktop, suite, input_log_active() ? input_log_new() : NULL };
    HANDLE thread = (HANDLE)_beginthreadex(NULL, 0, run_suite, &run, 0, NULL);
    CHECK(thread != NULL);
    if (thread) {
        WaitForSingleObject(thread, INFINITE);
        DWORD code = 1;
        GetExitCodeThread(thread, &code);
        CHECK_INT_EQ(code, 0);
        CloseHandle(thread);
    }
    if (run.log) { /* the logs of a thread are its own (input_log.h): this one's get the notes here */
        input_log_note_log(run.log);
        input_log_free(run.log);
    }
    CloseDesktop(desktop);
}

bool key_event_on_private_desktop(void)
{
    return private_desktop;
}

/* app_test.h: the shared editor of each thread. Each suite destroys its editor at app_test_shared_close (with
 * app_test_shared_at_exit destroying a main-thread editor left open if a suite ends early). */
static __thread AppTestShared shared_editor;

AppTestShared *app_test_shared_state(void)
{
    return &shared_editor;
}

static void (*shared_destroy)(void);

static void shared_at_exit(void)
{
    if (shared_destroy) shared_destroy();
}

void app_test_shared_at_exit(void (*destroy)(void))
{
    if (!shared_destroy) atexit(shared_at_exit);
    shared_destroy = destroy;
}

Tkc *key_event_open_tk(char **error)
{
    Tkc *tk = tkc_new(!private_desktop, error);
    if (tk && private_desktop) TKC(tk, "wm", "withdraw", ".");
    return tk;
}

void key_event_send(Tkc *tk, const char *widget, const char *sequence)
{
    CHECK(private_desktop && widget);
    if (!private_desktop || !widget) return;

    TKC(tk, "focus", "-force", widget);
    tkc_update(tk);
    TKC(tk, "focus", "-displayof", widget);
    CHECK_STR_EQ(tkc_result(tk), widget);
    if (!strcmp(tkc_result(tk), widget))
        CHECK(TKC_TRY(tk, "event", "generate", widget, sequence));
}

void key_event_check_keypad_enter(Tkc *tk, const char *widget)
{
    /* Windows Tk reports the physical keypad Enter as Return. Check the separate binding directly. */
    TKC(tk, "bind", widget, "<KP_Enter>");
    StrList binding = tkc_result_list(tk);
    CHECK(binding.n > 0);
    if (binding.n) {
        TKC(tk, "catch", binding.v[0]);
        CHECK_STR_EQ(tkc_result(tk), "3");
    }
    strlist_free(&binding);
}
