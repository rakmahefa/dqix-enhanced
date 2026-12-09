package com.rakmahefa.dqix;

import android.content.Intent;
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
 * The workspace the launcher chose is handed over as the one SDL
 * argument (getArguments below): the game plays the folder the player
 * picked — the one the launcher prepared — wherever it is (a removable
 * card, the internal one, the primary storage), and writes its run's
 * log there (runtime/android_log.c: last-run.log, the file the
 * launcher's "Export the log" sends wherever the player wants it).
 *
 * Everything else is SDL2's own glue: the surface, the touch (delivered
 * as the mouse, which the game's existing input layer feeds as the
 * stylus), the gamepad, the back button.
 */
public class DQIXActivity extends SDLActivity {

    /** The launcher's hand-off: the workspace folder this game plays. */
    public static final String EXTRA_WORKSPACE = "workspace";

    /** The launcher's saved workspace (LauncherActivity's own key, the
     *  fallback when the activity was recreated and no extra came). */
    public static final String PREFS = "dqix-launcher";
    public static final String PREF_WORKSPACE = "workspace";

    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL2",     // first: the payload links against it
            "dqix"      // the game: SDL_main is here (runtime/exe_main.c)
        };
    }

    // The payload plays the workspace the launcher chose, passed as the
    // one argument (exe_main.c's Android branch chdirs to it and opens
    // the run's log there). No argument — the launcher's saved choice
    // gone — keeps the app's own external folder, the USB-push flow.
    @Override
    protected String[] getArguments() {
        Intent intent = getIntent();
        String ws = intent != null ? intent.getStringExtra(EXTRA_WORKSPACE) : null;
        if (ws == null || ws.isEmpty())
            ws = getSharedPreferences(PREFS, MODE_PRIVATE).getString(PREF_WORKSPACE, null);
        return ws != null && !ws.isEmpty() ? new String[] { ws } : new String[0];
    }
}
