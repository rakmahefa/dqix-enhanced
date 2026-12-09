/* The device log's own implementation (runtime/android_log.h — the
 * design, the file list and the callers). Android only: everything
 * below is inside the guard, and the desktop's build links an empty
 * object, the same shape runtime/android_launcher.c set. */
#ifdef __ANDROID__

#include <android/log.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/ucontext.h>
#include <time.h>
#include <unistd.h>

#include "android_log.h"
#include "version.h"

#define LOG_TAG "dqix"

static int g_log_fd = -1;

/* The previous run, kept when it did not end cleanly: a crash must
 * survive the re-run that follows it, or "export the last log" exports
 * the wrong crash. */
static const char ENDED[] = "*** ended, status ";

void device_log_line(const char* line) {
    __android_log_write(ANDROID_LOG_INFO, LOG_TAG, line);
}

/* ---------------------------------------------------------------- crashes
 * Async-signal-safety: write() only, one buffer, snprintf to build the
 * one line (the pragmatic choice every crash reporter makes; a crash
 * path that cannot format is a crash path that cannot name itself). */
static void crash_handler(int sig, siginfo_t* si, void* vctx) {
    static const char* names[] = { 0, "SIGHUP", "SIGINT", "SIGQUIT", "SIGILL", "SIGTRAP",
                                   "SIGABRT", "SIGBUS", "SIGFPE", 0, 0, "SIGSEGV" };
    const char* name = sig > 0 && sig < 12 && names[sig] ? names[sig] : "signal";
    char b[512];
    int n = snprintf(b, sizeof b, "\n*** crash: %s (%d), fault address %p\n", name, sig, si->si_addr);
#if defined(__aarch64__)
    ucontext_t* u = (ucontext_t*)vctx;
    n += snprintf(b + n, sizeof b - (size_t)n, "pc %llx lr %llx sp %llx (arm64)\n",
                   (unsigned long long)u->uc_mcontext.pc,
                   (unsigned long long)u->uc_mcontext.regs[30],
                   (unsigned long long)u->uc_mcontext.sp);
#endif
    if (g_log_fd >= 0) (void)write(g_log_fd, b, (size_t)n);
    __android_log_write(ANDROID_LOG_ERROR, LOG_TAG, b);
    signal(sig, SIG_DFL);                    /* the system's own tombstone follows */
    raise(sig);
}

/* ----------------------------------------------------------------- the log
 * The one run's own file: <dir>/last-run.log, the same name the Windows
 * build's own no-console path writes. */
void device_log_start(const char* dir) {
    char path[600];
    snprintf(path, sizeof path, "%s/last-run.log", dir);
    /* a log that did not end cleanly is the crash's own: keep it */
    FILE* old = fopen(path, "r");
    if (old) {
        fseek(old, 0, SEEK_END);
        long len = ftell(old);
        char last[96];
        size_t got = 0;
        if (len > 0) {
            size_t tail = len < (long)(sizeof last - 1) ? (size_t)len : sizeof last - 1;
            fseek(old, -((long)tail), SEEK_END);
            got = fread(last, 1, tail, old);
        }
        last[got] = 0;
        fclose(old);
        if (!strstr(last, ENDED)) {          /* no clean end: the crash survives the re-run */
            char kept[600];
            snprintf(kept, sizeof kept, "%s/last-run-crash.log", dir);
            remove(kept);
            rename(path, kept);
        }
    }
    g_log_fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (g_log_fd < 0) return;                /* no log is never a fatal day */

    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    char head[128];
    int n = snprintf(head, sizeof head, "DQIX Enhanced %s (%s), started %04d-%02d-%02d %02d:%02d:%02d\n",
                     DQIX_VERSION, DQIX_VERSION_DATE,
                     t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    (void)write(g_log_fd, head, (size_t)n);
    device_log_line(head);

    /* everything the runtime prints, in the file: on Android the
     * standard streams go to /dev/null anyway, so this only ever adds */
    fflush(stdout);
    fflush(stderr);
    dup2(g_log_fd, 1);
    dup2(g_log_fd, 2);
    setvbuf(stdout, NULL, _IONBF, 0);        /* a crash keeps everything */
    setvbuf(stderr, NULL, _IONBF, 0);

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = crash_handler;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGABRT, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);                /* the network goes away; the game must not */
}

void device_log_exit(int status) {
    if (g_log_fd < 0) return;
    char b[128];
    int n = snprintf(b, sizeof b, "%s%d ***\n", ENDED, status);
    (void)write(g_log_fd, b, (size_t)n);
    close(g_log_fd);
    g_log_fd = -1;
}

#endif /* __ANDROID__ */
