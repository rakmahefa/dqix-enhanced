package com.rakmahefa.dqix;

import android.os.Bundle;

import org.libsdl.app.SDLActivity;

/**
 * Thin wrapper around SDL2's SDLActivity that names the native libraries
 * to load: SDL2 itself, then the payload built as a shared library (it
 * holds SDL_main — runtime/exe_main.c, the same entry the desktop's dqix
 * binary has; the port plan's M7, after DQ9Recompiled's own activity,
 * MIT).
 *
 * Everything else is SDL2's own glue: the surface, the touch (delivered
 * as the mouse, which the game's existing input layer feeds as the
 * stylus), the gamepad, the back button. The game's own folder is the
 * app's external dir (Android/data/com.rakmahefa.dqix/files — reachable
 * over USB), holding the same data/ layout the desktop's folder does:
 * data/dqix.nds, data/code and the saves beside them.
 */
public class DQIXActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL2",     // first: the payload links against it
            "dqix"      // the game: SDL_main is here (runtime/exe_main.c)
        };
    }

    // The payload takes no arguments: with none it plays its own folder
    // (runtime/exe_main.c's no-argument path), as the desktop does.
    @Override
    protected String[] getArguments() {
        return new String[0];
    }
}
