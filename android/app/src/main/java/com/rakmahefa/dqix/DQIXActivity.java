package com.rakmahefa.dqix;

import android.content.Intent;
import android.os.Bundle;
import android.system.Os;
import android.util.Log;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.security.MessageDigest;
import java.util.Arrays;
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
 * The HD text's fonts (fonts/labels.bin, fonts/main.ttf,
 * fonts/small.ttf — the menu's text) ride in the APK (the Makefile's
 * android-fonts) and are copied into the workspace at start, below:
 * the game looks them up beside its own folder (fonts/, as the cwd
 * spells it — the desktop's game folder carries the same folder, the
 * Makefile's assemble), so neither the launcher's prepare nor a USB
 * push has to carry them.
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

    // The game starts after this (SDL2 opens its app thread in onResume),
    // so the fonts are in place before SDL_main opens a file.
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        copyFontsIntoWorkspace();
    }

    /** The HD text fonts from the APK's assets (fonts/, the Makefile's
     *  android-fonts) into the workspace's fonts/, where the game reads
     *  them: the same folder the desktop's assemble stages into its game
     *  dir. Idempotent — a file already there at the same length stays
     *  (an update over an existing workspace rewrites only what
     *  changed) — and a copy that cannot happen (a folder that went
     *  away, a read-only volume) is logged and skipped: the game runs,
     *  the menu's text is the one thing missing (text_hd.c says so in
     *  the run's own log). */
    private static byte[] digest(File file) throws Exception {
        MessageDigest md = MessageDigest.getInstance("SHA-256");
        byte[] buf = new byte[1 << 16];
        try (InputStream in = new FileInputStream(file)) {
            for (int n; (n = in.read(buf)) > 0; ) md.update(buf, 0, n);
        }
        return md.digest();
    }

    private void copyFontsIntoWorkspace() {
        Intent intent = getIntent();
        String ws = intent != null ? intent.getStringExtra(EXTRA_WORKSPACE) : null;
        if (ws == null || ws.isEmpty())
            ws = getSharedPreferences(PREFS, MODE_PRIVATE).getString(PREF_WORKSPACE, null);
        File root = (ws != null && !ws.isEmpty()) ? new File(ws) : getExternalFilesDir(null);
        if (root == null) return;
        File dir = new File(root, "fonts");
        byte[] buf = new byte[1 << 16];
        try {
            String[] names = getAssets().list("fonts");
            if (names == null || names.length == 0) return;    // an APK without the fonts asset (make android-fonts)
            if (!dir.isDirectory() && !dir.mkdirs()) return;
            for (String name : names) {
                if (name.indexOf('/') >= 0 || name.indexOf('\\') >= 0 || name.equals(".") || name.equals(".."))
                    continue;
                File out = new File(dir, name);
                File tmp = File.createTempFile("font-", ".tmp", dir);
                try {
                    MessageDigest md = MessageDigest.getInstance("SHA-256");
                    try (InputStream in = getAssets().open("fonts/" + name);
                         OutputStream os = new FileOutputStream(tmp)) {
                        for (int n; (n = in.read(buf)) > 0; ) {
                            os.write(buf, 0, n);
                            md.update(buf, 0, n);
                        }
                    }
                    if (out.isFile() && Arrays.equals(md.digest(), digest(out))) continue;
                    Os.rename(tmp.getAbsolutePath(), out.getAbsolutePath());
                } catch (Exception e) {
                    Log.w("dqix", "fonts: " + name + " could not be copied: " + e);
                } finally {
                    if (tmp.exists()) tmp.delete();
                }
            }
            Log.i("dqix", "fonts: the HD text fonts are in " + dir);
        } catch (Exception e) {
            Log.w("dqix", "fonts: the HD text fonts could not be copied: " + e);
        }
    }
}
