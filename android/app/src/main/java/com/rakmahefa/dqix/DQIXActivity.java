package com.rakmahefa.dqix;

import android.os.Bundle;

import org.libsdl.app.SDLActivity;

/**
 * The game's own screen: SDL2's SDLActivity around the payload's
 * SDL_main (runtime/exe_main.c — the same entry the desktop's dqix
 * binary has). The launcher (LauncherActivity, the port plan's M8 —
 * the app's first screen) prepares the workspace and starts this;
 * a player's own PC build (make android ROM=...) replaces the whole
 * payload for the full-speed recompiled game, installing over the
 * same app with the same saves.
 *
 * Everything else is SDL2's own glue: the surface, the touch (delivered
 * as the mouse, which the game's existing input layer feeds as the
 * stylus), the gamepad, the back button. The game's own folder is the
 * workspace the launcher chose (the app's external dir by default —
 * Android/data/com.rakmahefa.dqix/files, reachable over USB — holding
 * the same data/ layout the desktop's folder does: data/dqix.nds,
 * data/code and the saves beside them).
 */
public class DQIXActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL2",     // first: the payload links against it
            "dqix"      // the game: SDL_main is here (runtime/exe_main.c)
        };
    }

    // The payload takes no arguments: it plays the workspace's own folder
    // (runtime/exe_main.c's no-argument path — data/dqix.nds and data/code
    // in the app folder the launcher prepared), as the desktop does.
    @Override
    protected String[] getArguments() {
        return new String[0];
    }
}
