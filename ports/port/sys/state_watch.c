/*
 * state_watch.c  The host's watch on the undo log's pages (state_undo.c): pages made read-only, and the
 * fault of a first write reported and let go on (Windows: VirtualProtect and a vectored handler; Linux: mprotect
 * and SIGSEGV; the 3DS: svcControlProcessMemory and libctru's exception handler, or, where those are missing (an
 * emulator), none: the log compares). None on the PSP yet.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "../env/host_env.h"
#include "naomi_host.h"
#include "naomi_state.h"

#if !defined(__3DS__) && !defined(__PSP__)
/* MVC2_STATE_FAULTS=2: faults in main RAM only, the rest compared, as on the 3DS */
static int in_ram(const void* p, size_t n) {
    const unsigned char* lo = HOST_RAM(SH4_RAM_BASE);
    return (const unsigned char*)p >= lo && (const unsigned char*)p + n <= lo + host_ram_size;
}

static int faults_mode(void) {
    const char* e = host_env_str("MVC2_STATE_FAULTS");
    return e != NULL ? atoi(e) : 1;
}
#endif

#if defined(_WIN32)
#include <stdlib.h>
#include <windows.h>

static LONG CALLBACK on_fault(EXCEPTION_POINTERS* e) {
    const EXCEPTION_RECORD* r = e->ExceptionRecord;
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2 &&
        r->ExceptionInformation[0] == 1 && state_undo_written((void*)r->ExceptionInformation[1])) {
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static int protect(void* p, size_t n, int read_only) {
    DWORD old;
    return VirtualProtect(p, n, read_only ? PAGE_READONLY : PAGE_READWRITE, &old) != 0;
}

static const STATE_WATCH watch = { 4096, protect }, compare = { 4096, NULL },
                         ram = { 4096, protect, 0, 0, in_ram };

/* MVC2_STATE_FAULTS=0: none, the log compares, as on a host without them */
const STATE_WATCH* state_watch_host(void) {
    static int on;
    if (faults_mode() == 0) {
        return &compare;
    }
    if (!on) {
        AddVectoredExceptionHandler(1, on_fault);
        on = 1;
    }
    return faults_mode() == 2 ? &ram : &watch;
}

#elif !defined(__3DS__) && !defined(__PSP__)
#include <signal.h>
#include <string.h>
#include <sys/mman.h>

static struct sigaction before;

static void on_fault(int sig, siginfo_t* si, void* ctx) {
    if (state_undo_written(si->si_addr)) {
        return;
    }
    /* not main RAM's: what would have happened */
    if (before.sa_flags & SA_SIGINFO && before.sa_sigaction != NULL) {
        before.sa_sigaction(sig, si, ctx);
    } else if (before.sa_handler != SIG_DFL && before.sa_handler != SIG_IGN) {
        before.sa_handler(sig);
    } else {
        signal(SIGSEGV, SIG_DFL);
        raise(SIGSEGV);
    }
}

static int protect(void* p, size_t n, int read_only) {
    return mprotect(p, n, read_only ? PROT_READ : PROT_READ | PROT_WRITE) == 0;
}

#ifdef __arm__
#define COLD 32     /* an A9's faults cost more than its copies: hot pages kept longer */
#else
#define COLD 0
#endif
static const STATE_WATCH watch = { 4096, protect, 0, 0, NULL, COLD }, ram = { 4096, protect, 0, 0, in_ram, COLD };

const STATE_WATCH* state_watch_host(void) {
    static int on;
    if (!on) {
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = on_fault;
        sa.sa_flags = SA_SIGINFO | SA_NODEFER;
        sigemptyset(&sa.sa_mask);
        if (sigaction(SIGSEGV, &sa, &before) != 0) {
            return NULL;
        }
        on = 1;
    }
    return faults_mode() == 2 ? &ram : &watch;
}

#elif defined(__3DS__)
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <3ds.h>

#include "naomi_host.h"

#define PAGE 4096u
#define PROBE_PAGES 16

static Handle self;
static unsigned char* volatile probe_at;
static volatile unsigned probe_hits;

void ctr_fault_resume(CpuRegisters* r) __attribute__((noreturn));

/* r0: the registers as the fault left them, below the faulting stack's pointer */
__asm__(".section .text.ctr_fault_resume, \"ax\", %progbits\n"
        ".arm\n"
        ".align 2\n"
        ".global ctr_fault_resume\n"
        ".type ctr_fault_resume, %function\n"
        "ctr_fault_resume:\n"
        "    ldr r1, [r0, #64]\n"       /* cpsr */
        "    ldr r2, [r0, #60]\n"       /* pc */
        "    tst r1, #0x20\n"
        "    orrne r2, r2, #1\n"        /* Thumb */
        "    str r2, [r0, #60]\n"
        "    msr cpsr_fs, r1\n"         /* the flags and GE */
        "    ldm r0, {r0-r12, sp, lr, pc}\n"
        ".size ctr_fault_resume, .-ctr_fault_resume\n");

void ctr_stop(const char* text);

static unsigned splits, slow;

static int set(u32 a, u32 n, u32 perm) {
    return R_SUCCEEDED(svcControlProcessMemory(self, a, a, n, MEMOP_PROT, perm));
}

/* the kernel changes a range in one go only where its pages agree: else in halves, down to a page */
static void set_split(u32 a, u32 n, u32 perm) {
    u32 half = (n / 2 + PAGE - 1) & ~(PAGE - 1);
    if (set(a, n, perm)) {
        return;
    }
    if (n <= PAGE) {
        host_log("state: page %08lX could not be made %s", (unsigned long)a, perm & MEMPERM_WRITE ? "writable" : "read-only");
        ctr_stop("Netplay stopped: the system would not change a page of the game's memory. See the log.");
    }
    splits++;
    set_split(a, half, perm);
    set_split(a + half, n - half, perm);
}

static int protect(void* p, size_t n, int read_only) {
    u32 perm = read_only ? MEMPERM_READ : MEMPERM_READ | MEMPERM_WRITE, at = (u32)p, end = (u32)p + n;
    unsigned before = splits;
    uint64_t t;
    if (set(at, n, perm)) {
        return 1;
    }
    t = svcGetSystemTick();
    /* block by block, as the kernel holds them */
    while (at < end) {
        MemInfo m;
        PageInfo pi;
        u32 to = end;
        if (R_SUCCEEDED(svcQueryProcessMemory(&m, &pi, self, at)) && m.base_addr + m.size > at) {
            to = m.base_addr + m.size < end ? m.base_addr + m.size : end;
            if ((m.perm & (MEMPERM_READ | MEMPERM_WRITE)) == perm) {
                at = to;
                continue;
            }
        }
        set_split(at, to - at, perm);
        at = to;
    }
    if (slow++ < 32) {
        host_log("state: %08lX+%lX made %s in pieces, %u halvings, %.2f ms", (unsigned long)p, (unsigned long)n,
                 read_only ? "read-only" : "writable", splits - before,
                 (double)(svcGetSystemTick() - t) * 1000.0 / SYSCLOCK_ARM11);
    }
    return 1;
}

static void __attribute__((target("arm"))) on_fault(ERRF_ExceptionInfo* e, CpuRegisters* r) {
    if (e->type == ERRF_EXCEPTION_DATA_ABORT) {
        unsigned char* a = (unsigned char*)(uintptr_t)e->far;
        if (probe_at != NULL && a >= probe_at && a < probe_at + PROBE_PAGES * PAGE) {
            protect((void*)((uintptr_t)a & ~(uintptr_t)(PAGE - 1)), PAGE, 0);
            probe_hits++;
            ctr_fault_resume(r);
        }
        if (state_undo_written(a)) {
            ctr_fault_resume(r);
        }
    }
    ERRF_ExceptionHandler(e, r);
}

static void __attribute__((noinline)) poke(volatile uint32_t* p, uint32_t v) {
    *p = v;
}

/* the faults tried on pages of their own first: each write lands, after one fault */
static int probe(void) {
    unsigned char* buf = memalign(PAGE, PROBE_PAGES * PAGE);
    unsigned i, bad = 0;
    uint64_t t;
    if (buf == NULL) {
        return 0;
    }
    memset(buf, 0, PROBE_PAGES * PAGE);
    if (!set((u32)buf, PROBE_PAGES * PAGE, MEMPERM_READ)) {
        free(buf);
        return 0;
    }
    host_log("state: trying write faults (a crash here: the system gives a program none)");
    probe_at = buf;
    t = svcGetSystemTick();
    for (i = 0; i < PROBE_PAGES; i++) {
        poke((volatile uint32_t*)(buf + i * PAGE + 8), 0xC0DE0000u + i);
    }
    t = svcGetSystemTick() - t;
    probe_at = NULL;
    for (i = 0; i < PROBE_PAGES; i++) {
        bad += ((uint32_t*)(buf + i * PAGE))[2] != 0xC0DE0000u + i;
    }
    host_log("state: write faults: %u of %u, %u wrong, %.1f us each", probe_hits, PROBE_PAGES, bad,
             (double)t * 1000000.0 / SYSCLOCK_ARM11 / PROBE_PAGES);
    protect(buf, PROBE_PAGES * PAGE, 0);
    free(buf);
    return probe_hits == PROBE_PAGES && bad == 0;
}

/* MVC2_STATE_FAULTS=0: none tried */
const STATE_WATCH* state_watch_host(void) {
    /* GekkoNet's limited saving goes back to its last save: a few marks are plenty */
    static const STATE_WATCH faults = { PAGE, protect, 12u << 20, 12 }, none = { PAGE, NULL, 4u << 20, 12 };
    static const STATE_WATCH* w;
    const char* e = host_env_str("MVC2_STATE_FAULTS");
    if (w == NULL) {
        w = &none;
        if ((e == NULL || atoi(e) != 0) && R_SUCCEEDED(svcDuplicateHandle(&self, CUR_PROCESS_HANDLE))) {
            threadOnException(on_fault, RUN_HANDLER_ON_FAULTING_STACK, WRITE_DATA_TO_FAULTING_STACK);
            w = probe() ? &faults : &none;
        }
    }
    return w;
}

#else
const STATE_WATCH* state_watch_host(void) {
    return NULL;
}
#endif
