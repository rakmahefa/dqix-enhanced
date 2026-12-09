/* The program's entry: the game itself is dqix_main (main.c), so the same
 * code can also run as a library (hosting.c).
 *
 * Started with no arguments (dqix.exe double-clicked, or a shortcut to it), it
 * plays the game in its own folder like play.bat does. On Windows the console
 * window that would open with it is closed, and what the game prints goes to
 * last-run.log instead.
 *
 * Android (the port plan's M7): the payload is a shared library the SDL2
 * activity calls - SDL_main.h renames main to SDL_main for the glue - and
 * the game's own folder is the workspace the launcher chose, passed here as
 * the one argument (DQIXActivity's getArguments): the folder the player
 * picked in the launcher, which is where the launcher prepared the game —
 * no argument (the USB-push flow, or a player's own activity) keeps the
 * app's own external dir, as before. What the game prints goes to
 * <workspace>/last-run.log (runtime/android_log.c — the phone's own
 * console: the standard streams are /dev/null there, and the launcher's
 * "Export the log" sends the file wherever the player wants it). */
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define chdir _chdir
#else
#include <unistd.h>
#endif
#ifdef __ANDROID__
#include <SDL.h>
#include <SDL_main.h>          /* main becomes SDL_main: the SDL2 activity calls it */
#include "android_log.h"
#endif

int dqix_main(int argc, char** argv);

static void to_own_folder(const char* argv0) {
    char dir[1024];
#ifdef _WIN32
    DWORD n = GetModuleFileNameA(NULL, dir, sizeof dir);
    if (n == 0 || n >= sizeof dir) return;
    char* s = strrchr(dir, '\\');
#else
    snprintf(dir, sizeof dir, "%s", argv0);
    char* s = strrchr(dir, '/');
#endif
    if (s) { *s = 0; chdir(dir); }
}

int main(int argc, char** argv) {
#ifdef __ANDROID__
    if (argc <= 2) {   /* the launcher's workspace (argc == 2), or the app's own folder */
        const char* ws = (argc == 2) ? argv[1] : NULL;
        if (!ws || !ws[0] || chdir(ws) != 0) {   /* a workspace that went away: the folder below */
            const char* dir = SDL_AndroidGetExternalStoragePath();
            if (!dir || !dir[0]) dir = SDL_AndroidGetInternalStoragePath();
            if (dir && dir[0]) chdir(dir);
        }
        device_log_start(".");                   /* the run's own file, beside the game folder */
        argc = 1;                                /* the no-argument path: the workspace's own folder */
    }
#else
    if (argc == 1) to_own_folder(argv[0]);
#endif
    if (argc == 1) {
        FILE* f = fopen("data/dqix.nds", "rb");
        if (f) {
            fclose(f);
#ifdef _WIN32
            DWORD procs[2];
            if (GetConsoleProcessList(procs, 2) <= 1) {      /* a console of our own (not cmd's), or none */
                FreeConsole();
                freopen("last-run.log", "w", stdout);
                freopen("last-run.log", "a", stderr);
                setvbuf(stderr, NULL, _IONBF, 0);
            }
#endif
            static char* def[] = {NULL, "data/dqix.nds", "data/code", "0", "1", "dqix.sav", NULL};
            def[0] = argv[0];
#ifdef __ANDROID__
            { int r = dqix_main(6, def); device_log_exit(r); return r; }
#else
            return dqix_main(6, def);
#endif
        }
    }
    {
        int r = dqix_main(argc, argv);
#ifdef __ANDROID__
        if (r == 2) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,
            "DQIX Enhanced",
            "The game's folder on this device is empty.\n\n"
            "Open the app's launcher (the DQIX Enhanced icon) and choose\n"
            "your ROM and the workspace folder there — it prepares the\n"
            "game folder itself, no PC needed.\n\n"
            "Or connect over USB and put the files under\n"
            "Android/data/com.rakmahefa.dqix/files/data/\n"
            "(data/dqix.nds and data/code - the same files the\n"
            "PC build makes).\n\n"
            "The whole flow is android/README.md in the repository.", NULL);
        device_log_exit(r);
#endif
        return r;
    }
}
