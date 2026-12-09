/* The device log, the phone's own console (the M8 follow-through).
 *
 * Android drops the native stdout and stderr into /dev/null — SDL2
 * routes nothing to logcat (its Android glue logs its own lines only,
 * and the standard streams were never its to redirect) — so a game
 * that crashes on a phone dies silently: not a line of the runtime's
 * own diagnostics anywhere, and the owner's first device run crashed
 * with nothing to read. The desktop never had this hole because a
 * console is always there, and Windows already carries its own answer
 * (last-run.log, exe_main.c's console check).
 *
 * This is the Android answer, the same shape:
 *
 *   device_log_start(dir)  open <dir>/last-run.log, write the header
 *                          (the version, the date), then dup2 it over
 *                          stdout and stderr — every line the runtime
 *                          prints lands in the file, stderr unbuffered
 *                          so a crash keeps its tail — and install the
 *                          crash hooks: SIGSEGV and its kin write the
 *                          fault (the signal, the fault address, the
 *                          pc/lr/sp) before the system's own tombstone
 *                          takes over, and SIGPIPE is ignored outright
 *                          (a phone's network goes away under a
 *                          backgrounded game; the relay's writes must
 *                          not die for it). A previous log that did not
 *                          end cleanly is kept as last-run-crash.log —
 *                          the crash survives the re-run that follows
 *                          it, which is the whole point of "the last
 *                          log".
 *   device_log_line(s)    the same line to logcat (the live path:
 *                          adb logcat -s dqix).
 *   device_log_exit(r)    the closing line — "ended normally" — that
 *                          marks the log as one the next start may
 *                          overwrite.
 *
 * The launcher's "Export the log" button (LauncherActivity) sends the
 * file wherever the player wants it; the log is the workspace's own
 * file (beside the game folder, never inside it — that folder stays
 * byte-for-byte the desktop build's).
 *
 * Android only: on every other platform the header maps these to
 * no-ops (the desktop has a console), the same shape
 * runtime/android_launcher.c set for the platform's own files.
 */
#pragma once

#ifdef __ANDROID__

void device_log_start(const char* dir);
void device_log_line(const char* line);
void device_log_exit(int status);

#else

static inline void device_log_start(const char* dir) { (void)dir; }
static inline void device_log_line(const char* line) { (void)line; }
static inline void device_log_exit(int status) { (void)status; }

#endif /* __ANDROID__ */
