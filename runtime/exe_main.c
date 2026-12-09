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
 * the game's own folder is the app's internal storage (the data/ layout
 * the desktop's own folder holds), so the no-argument path is the same
 * one. What the game prints goes to logcat: SDL2's Android backend
 * routes the standard streams there itself. */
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
    {   /* the app's own folder holds the data/ layout, like the desktop's.
         * The external app-specific dir (Android/data/<pkg>/files) is the
         * one the player can reach over USB, no permission needed; the
         * internal one is the fallback. */
        const char* dir = SDL_AndroidGetExternalStoragePath();
        if (!dir || !dir[0]) dir = SDL_AndroidGetInternalStoragePath();
        if (dir && dir[0]) chdir(dir);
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
            return dqix_main(6, def);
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
#endif
        return r;
    }
}
