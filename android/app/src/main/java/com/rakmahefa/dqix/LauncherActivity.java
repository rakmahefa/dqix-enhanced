package com.rakmahefa.dqix;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * The launcher (the port plan's M8): the product's own first screen, the
 * same launcher + payload system the desktop ships — the player picks
 * their ROM and the workspace folder here, and the app prepares the game
 * folder itself (the payload's own extractor, runtime/rom_extract.c, the
 * port of the build's tools/extract_rom.py), then plays. No PC, no USB
 * push, no game code in the download (the first non-negotiable): the
 * payload's tables stay the template's empty ones and the game runs
 * through the runtime's own interpreter.
 *
 * The workspace is one of the app's own folders — the places the game's
 * files can live as plain paths, which is what the runtime's I/O is:
 * the app's external dir on each mounted volume (the one over-USB
 * reachable), or the internal one. The saved choice persists; the
 * folders and everything the game writes in them (the save, its
 * backups, settings.ini) survive updates, and a folder prepared here
 * is byte-for-byte the desktop build's own game folder.
 *
 * Everything this screen does lands in its own log (launcher.log, in
 * the workspace), and "Export the log" sends that trail with the
 * game's own last-run.log (runtime/android_log.c — the phone has no
 * console, so the run writes its own) and the newest bug report
 * (reports/, the F10/crash folder) wherever the player wants it: a
 * crash on a phone leaves its own trail, never silence again.
 */
public class LauncherActivity extends Activity {

    /** The preparation, in the payload (runtime/android_launcher.c):
     *  the ROM extracted into the workspace's data/code. Returns the
     *  status — the game it found, the extraction's line — or throws
     *  with the one line that says why it could not. */
    private native String prepareWorkspace(String rom, String outDir);

    // the same names DQIXActivity reads (the workspace hand-off)
    private static final String PREFS = DQIXActivity.PREFS;
    private static final String PREF_WORKSPACE = DQIXActivity.PREF_WORKSPACE;
    private static final int PICK_ROM = 41;
    private static final int SAVE_LOG = 42;

    private File workspace = null;
    private TextView status = null;
    private TextView subtitle = null;
    private Button prepareButton = null;
    private Button playButton = null;
    private Button logButton = null;
    private Button sourceButton = null;
    private boolean working = false;

    // ------------------------------------------------------------- the log

    /** The launcher's own log (launcher.log, in the workspace): every
     *  step this screen takes, the trail "Export the log" sends with
     *  the game's own last-run.log (runtime/android_log.c). Appended,
     *  timestamped, and never fatal on its own bad day. */
    private void log(String line) {
        Log.d("dqix", line);
        try {
            File f = new File(workspace, "launcher.log");
            try (OutputStream out = new FileOutputStream(f, true)) {
                out.write(String.format(Locale.US, "%1$tF %1$tT  %2$s%n",
                        System.currentTimeMillis(), line).getBytes("UTF-8"));
            }
        } catch (IOException | RuntimeException e) {
            /* the log must never crash the launcher */
        }
    }

    /** Read a text file into the builder, under the given heading —
     *  a section of the exported log. */
    private static void appendFile(StringBuilder b, File f, String what) {
        b.append('\n').append("----- ").append(what).append(" -----").append('\n');
        try (InputStream in = new FileInputStream(f)) {
            byte[] buffer = new byte[1 << 15];
            int n;
            while ((n = in.read(buffer)) > 0) b.append(new String(buffer, 0, n, "UTF-8"));
        } catch (IOException e) {
            b.append("(not there: ").append(f.getName()).append(')').append('\n');
        }
    }

    // ---------------------------------------------------------------- UI

    private static int dp(float v) {
        return Math.round(v * android.content.res.Resources.getSystem().getDisplayMetrics().density);
    }

    private static final int NIGHT = 0xFF0C102A;
    private static final int PANEL = 0xFF161A40;
    private static final int GOLD = 0xFFF0C75C;
    private static final int GOLD_LIGHT = 0xFFFFE8A8;
    private static final int IVORY = 0xFFF0F3FD;
    private static final int MUTED = 0xFF96A2C5;

    private TextView text(String s, int color, float size, boolean serif) {
        TextView v = new TextView(this);
        v.setText(s);
        v.setTextColor(color);
        v.setTextSize(size);
        if (serif) v.setTypeface(Typeface.SERIF, Typeface.BOLD);
        v.setLineSpacing(dp(2), 1f);
        return v;
    }

    private Button button(String label, boolean gold, View.OnClickListener onClick) {
        Button b = new Button(this);
        b.setText(label);
        b.setAllCaps(false);
        b.setTextSize(16);
        b.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        b.setTextColor(gold ? NIGHT : IVORY);
        b.setPadding(dp(18), dp(12), dp(18), dp(12));
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(gold ? GOLD : 0x22FFFFFF);
        shape.setCornerRadius(dp(10));
        shape.setStroke(dp(1), gold ? GOLD : 0x44FFE8A8);
        b.setBackground(shape);
        b.setOnClickListener(onClick);
        return b;
    }

    private View panel() {
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(PANEL);
        shape.setCornerRadius(dp(16));
        shape.setStroke(dp(1), 0x2EF0C75C);
        View v = new View(this);
        v.setBackground(shape);
        return v;
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        System.loadLibrary("dqix");          // SDL2 rides in as its dependency
        workspace = restoreWorkspace();

        // a launcher's own crash is a log line, never a silent death:
        // the trail the export sends needs every step this app took
        final Thread.UncaughtExceptionHandler previous = Thread.getDefaultUncaughtExceptionHandler();
        Thread.setDefaultUncaughtExceptionHandler((t, e) -> {
            try {
                Log.e("dqix", "the launcher crashed", e);
                File f = new File(workspace, "launcher.log");
                try (OutputStream out = new FileOutputStream(f, true)) {
                    out.write(String.format(Locale.US, "%1$tF %1$tT  the launcher crashed (%s):%n",
                            System.currentTimeMillis(), t.getName()).getBytes("UTF-8"));
                    out.write(Log.getStackTraceString(e).getBytes("UTF-8"));
                }
            } catch (IOException | RuntimeException ignored) {
                /* nothing more can be done here */
            }
            if (previous != null) previous.uncaughtException(t, e);
        });

        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(NIGHT);
        scroll.setFillViewport(true);
        LinearLayout body = new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        body.setPadding(dp(24), dp(28), dp(24), dp(20));
        scroll.addView(body);

        TextView title = text("DQIX Enhanced", GOLD_LIGHT, 34, true);
        subtitle = text("", MUTED, 13, false);
        body.addView(title);
        body.addView(subtitle);
        body.addView(spacer(10));

        status = text("", IVORY, 15, false);
        LinearLayout statusCard = new LinearLayout(this);
        statusCard.setOrientation(LinearLayout.VERTICAL);
        statusCard.setPadding(dp(18), dp(16), dp(18), dp(16));
        statusCard.addView(status);
        View cardPanel = panel();
        LinearLayout card = new LinearLayout(this);
        card.setPadding(0, 0, 0, 0);
        card.addView(statusCard);
        // the panel behind the card
        android.widget.FrameLayout cardFrame = new android.widget.FrameLayout(this);
        cardFrame.setForegroundGravity(Gravity.CENTER);
        cardFrame.addView(cardPanel, new android.widget.FrameLayout.LayoutParams(
                android.widget.FrameLayout.LayoutParams.MATCH_PARENT,
                android.widget.FrameLayout.LayoutParams.MATCH_PARENT));
        cardFrame.addView(card, new android.widget.FrameLayout.LayoutParams(
                android.widget.FrameLayout.LayoutParams.MATCH_PARENT,
                android.widget.FrameLayout.LayoutParams.MATCH_PARENT));
        body.addView(cardFrame);
        body.addView(spacer(14));

        body.addView(button("Choose the ROM (.nds or .zip)", false, v -> pickRom()));
        body.addView(spacer(8));
        body.addView(button("Workspace folder", false, v -> pickWorkspace()));
        body.addView(spacer(8));
        prepareButton = button("Prepare the game folder", true, v -> prepare());
        body.addView(prepareButton);
        body.addView(spacer(8));
        playButton = button("Play", true, v -> play());
        body.addView(playButton);
        body.addView(spacer(8));
        logButton = button("Export the log", false, v -> exportLog());
        body.addView(logButton);
        body.addView(spacer(8));
        sourceButton = button("Export the source", false, v -> exportSource());
        body.addView(sourceButton);
        body.addView(spacer(16));

        TextView note = text("", MUTED, 12, false);
        note.setLineSpacing(dp(3), 1f);
        note.setText("Your ROM, your folder, your phone — the game's code is prepared here"
                + " from your own cartridge dump and never leaves this device.\n"
                + "The same folder also works over USB: " + workspaceHint());
        body.addView(note);

        setContentView(scroll);
        log("the launcher opened (the workspace " + workspace + ")");
        refresh();
    }

    private View spacer(int h) {
        View v = new View(this);
        v.setLayoutParams(new LinearLayout.LayoutParams(1, dp(h)));
        return v;
    }

    private String workspaceHint() {
        return workspace != null ? workspace.getAbsolutePath() : "";
    }

    // -------------------------------------------------------- the workspace

    /** The folders the game can live in as plain paths: the app's own
     *  external dir on every mounted volume (USB reachable), plus the
     *  internal one. The saved choice persists; a volume that went
     *  away falls back to the first that exists. */
    private List<File> workspaceChoices() {
        List<File> dirs = new ArrayList<>();
        File[] external = getExternalFilesDirs(null);
        if (external != null)
            for (File dir : external)
                if (dir != null) dirs.add(dir);
        dirs.add(getFilesDir());
        return dirs;
    }

    private File restoreWorkspace() {
        android.content.SharedPreferences prefs = getSharedPreferences(PREFS, MODE_PRIVATE);
        String saved = prefs.getString(PREF_WORKSPACE, null);
        if (saved != null && new File(saved).isDirectory()) return new File(saved);
        List<File> dirs = workspaceChoices();
        for (File dir : dirs)
            if (dir.isDirectory()) return dir;
        return getFilesDir();
    }

    private void pickWorkspace() {
        List<File> dirs = workspaceChoices();
        CharSequence[] labels = new CharSequence[dirs.size()];
        int checked = -1;
        for (int i = 0; i < dirs.size(); i++) {
            File dir = dirs.get(i);
            long free = dir.getFreeSpace(), total = dir.getTotalSpace();
            String volume = (dir.equals(getFilesDir())) ? " (internal)" :
                    (i == 0 ? " (this device's storage)" : " (a removable card)");
            labels[i] = dir.getAbsolutePath() + volume
                    + "\n" + humanBytes(free) + " free of " + humanBytes(total);
            if (dir.equals(workspace)) checked = i;
        }
        int[] chosen = {Math.max(checked, 0)};
        new AlertDialog.Builder(this)
                .setTitle("The workspace folder")
                .setSingleChoiceItems(labels, chosen[0], (d, which) -> chosen[0] = which)
                .setPositiveButton("Use this folder", (d, which) -> {
                    workspace = dirs.get(chosen[0]);
                    getSharedPreferences(PREFS, MODE_PRIVATE)
                            .edit().putString(PREF_WORKSPACE, workspace.getAbsolutePath()).apply();
                    log("the workspace chosen: " + workspace.getAbsolutePath());
                    refresh();
                })
                .setNegativeButton("Cancel", null)
                .show();
    }

    private static String humanBytes(long b) {
        if (b >= 1L << 30) return String.format(java.util.Locale.US, "%.1f GB", b / (double) (1L << 30));
        if (b >= 1L << 20) return String.format(java.util.Locale.US, "%.1f MB", b / (double) (1L << 20));
        return b + " B";
    }

    // ------------------------------------------------------------ the ROM

    private void pickRom() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        startActivityForResult(intent, PICK_ROM);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == SAVE_LOG) {
            if (resultCode != RESULT_OK || data == null || data.getData() == null) return;
            final Uri uri = data.getData();
            startWorking("Exporting the log…");
            new Thread(() -> {
                String error = writeLogTo(uri);
                runOnUiThread(() -> {
                    stopWorking();
                    if (error == null) log("the log exported to " + uri);
                    else log("the log export failed: " + error);
                    Toast.makeText(this, error == null
                            ? "The log is exported." : error, Toast.LENGTH_LONG).show();
                    refresh();
                });
            }, "export-log").start();
            return;
        }
        if (requestCode != PICK_ROM || resultCode != RESULT_OK || data == null || data.getData() == null) return;
        final Uri uri = data.getData();
        log("the ROM picked: " + uri);
        final File target = romFile();
        startWorking("Copying the ROM into the workspace…");
        new Thread(() -> {
            String error = copyRom(uri, target);
            runOnUiThread(() -> {
                stopWorking();
                if (error == null) {
                    log("the ROM copied: " + humanBytes(target.length()) + " into " + target.getParentFile());
                    Toast.makeText(this, "The ROM is in the workspace.", Toast.LENGTH_SHORT).show();
                } else {
                    log("the ROM copy failed: " + error + " (the previous ROM, if any, is kept)");
                    Toast.makeText(this, error, Toast.LENGTH_LONG).show();
                }
                refresh();
            });
        }, "copy-rom").start();
    }

    /** Copy the picked document into the workspace as data/dqix.nds.
     *  A zip is opened and its .nds entry taken out (the same rule the
     *  desktop's BUILD scripts hold); anything else is copied raw.
     *  The copy lands in a temporary next to it and is renamed over the
     *  target when whole, so a failed copy leaves the old ROM in place. */
    private String copyRom(Uri uri, File target) {
        //noinspection ResultOfMethodCallIgnored
        target.getParentFile().mkdirs();
        File tmp = new File(target.getParentFile(), target.getName() + ".tmp");
        try (InputStream in = new java.io.BufferedInputStream(
                getContentResolver().openInputStream(uri), 8)) {
            if (in == null) return "The chosen file could not be read.";
            in.mark(4);
            int b0 = in.read(), b1 = in.read();
            in.reset();                              // replayed from the buffer
            if (b0 == 'P' && b1 == 'K') {
                try (ZipInputStream zip = new ZipInputStream(
                        getContentResolver().openInputStream(uri))) {
                    ZipEntry entry;
                    while ((entry = zip.getNextEntry()) != null) {
                        if (entry.isDirectory()) continue;
                        String name = entry.getName();
                        if (name.toLowerCase(java.util.Locale.US).endsWith(".nds")) {
                            try (OutputStream out = new FileOutputStream(tmp)) {
                                pump(zip, out);
                            }
                            return commitTmp(tmp, target, "The ROM");
                        }
                    }
                    return "No Dragon Quest IX ROM (.nds) was found in that zip.";
                }
            }
            try (OutputStream out = new FileOutputStream(tmp)) {
                pump(in, out);
            }
            return commitTmp(tmp, target, "The ROM");
        } catch (IOException | SecurityException e) {
            return "The ROM could not be copied: " + e.getMessage();
        } finally {
            if (tmp.exists()) {
                //noinspection ResultOfMethodCallIgnored
                tmp.delete();
            }
        }
    }

    /** Rename a finished temporary file over the target; the old file stays
     *  untouched until the new one is whole. */
    private static String commitTmp(File tmp, File target, String what) {
        //noinspection ResultOfMethodCallIgnored
        if (!tmp.renameTo(target)) return what + " could not be moved into place.";
        return null;
    }

    private static void pump(InputStream in, OutputStream out) throws IOException {
        byte[] buffer = new byte[1 << 16];
        int n;
        while ((n = in.read(buffer)) > 0) out.write(buffer, 0, n);
    }

    private File romFile() {
        return new File(new File(workspace, "data"), "dqix.nds");
    }

    private File codeDir() {
        return new File(new File(workspace, "data"), "code");
    }

    private boolean romPresent() {
        return romFile().isFile();
    }

    private boolean prepared() {
        File code = codeDir();
        return romPresent()
                && new File(code, "arm9/arm9.bin").isFile()
                && new File(code, "arm7/arm7.bin").isFile()
                && new File(code, "arm9_overlays/overlays.yaml").isFile();
    }

    // ---------------------------------------------------------- prepare

    private void prepare() {
        if (!romPresent() || working) return;
        log("Prepare: extracting the game folder from " + romFile());
        startWorking("Preparing the game folder from the ROM…");
        final String rom = romFile().getAbsolutePath();
        final String out = codeDir().getAbsolutePath();
        new Thread(() -> {
            String note;
            try {
                note = prepareWorkspace(rom, out);
            } catch (RuntimeException e) {
                note = null;
                final String message = e.getMessage() != null ? e.getMessage() : e.toString();
                runOnUiThread(() -> {
                    stopWorking();
                    log("Prepare failed: " + message);
                    Toast.makeText(this, message, Toast.LENGTH_LONG).show();
                    refresh();
                });
                return;
            }
            final String shown = note;
            runOnUiThread(() -> {
                stopWorking();
                log("Prepare: " + shown);
                Toast.makeText(this, shown, Toast.LENGTH_LONG).show();
                refresh();
            });
        }, "prepare").start();
    }

    // ------------------------------------------------------------ play

    private void play() {
        if (!prepared()) return;
        log("Play: starting the game (the workspace " + workspace + ")");
        Intent intent = new Intent(this, DQIXActivity.class);
        intent.putExtra(DQIXActivity.EXTRA_WORKSPACE, workspace.getAbsolutePath());
        startActivity(intent);
    }

    // --------------------------------------------------- the log's export

    /** "Export the log": everything this app can say about itself, one
     *  text file to wherever the player wants it — the launcher's own
     *  trail (launcher.log), the game's last run (last-run.log, the
     *  phone's own console, runtime/android_log.c), the kept crash log
     *  (last-run-crash.log) and the newest bug report (reports/, the
     *  F10/crash folder the runtime writes). The device's own line
     *  first: a log without its phone is a guess. */
    private void exportLog() {
        if (working) return;
        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("text/plain");
        intent.putExtra(Intent.EXTRA_TITLE, String.format(Locale.US,
                "dqix-log-%1$tY%1$tm%1$td-%1$tH%1$tM%1$tS.txt", System.currentTimeMillis()));
        startActivityForResult(intent, SAVE_LOG);
    }

    private String writeLogTo(Uri uri) {
        StringBuilder b = new StringBuilder(1 << 16);
        try {
            String version = "unknown";
            try {
                version = getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
            } catch (android.content.pm.PackageManager.NameNotFoundException e) {
                /* a version line is a nicety, never a failed export */
            }
            b.append("DQIX Enhanced ").append(version).append(" — the exported log\n");
            b.append(String.format(Locale.US, "%1$tF %1$tT%n", System.currentTimeMillis()));
            b.append("device: ").append(android.os.Build.MANUFACTURER).append(' ')
                    .append(android.os.Build.MODEL).append(", Android ")
                    .append(android.os.Build.VERSION.RELEASE).append(" (SDK ")
                    .append(android.os.Build.VERSION.SDK_INT).append(")\n");
            b.append("workspace: ").append(workspace.getAbsolutePath()).append('\n');
            appendFile(b, new File(workspace, "launcher.log"), "launcher.log (the launcher's own steps)");
            appendFile(b, new File(workspace, "last-run.log"), "last-run.log (the game's last run)");
            appendFile(b, new File(workspace, "last-run-crash.log"), "last-run-crash.log (the kept crash)");
            File reports = new File(workspace, "reports");
            File[] list = reports.listFiles();
            if (list != null && list.length > 0) {
                File newest = list[0];
                for (File r : list)
                    if (r.lastModified() > newest.lastModified()) newest = r;
                appendFile(b, new File(newest, "info.txt"), "reports/" + newest.getName() + "/info.txt");
                appendFile(b, new File(newest, "log.txt"), "reports/" + newest.getName() + "/log.txt");
            }
            try (OutputStream out = getContentResolver().openOutputStream(uri, "w")) {
                if (out == null) return "The chosen place could not be written.";
                out.write(b.toString().getBytes("UTF-8"));
            }
            return null;
        } catch (IOException | RuntimeException e) {
            return "The log could not be exported: " + e.getMessage();
        }
    }

    // ------------------------------------------------- the source export

    /** The source rides in the APK (assets/source.zip, the same tracked
     *  tree the source archive ships — the two-download contract, one
     *  download on Android) and exports to <workspace>/source/, the
     *  layout the desktop launcher searches beside itself. */
    private void exportSource() {
        if (working) return;
        log("Export the source: writing " + new File(workspace, "source"));
        startWorking("Exporting the source…");
        new Thread(() -> {
            File out = new File(workspace, "source");
            String error = unzipAsset("source.zip", workspace);
            runOnUiThread(() -> {
                stopWorking();
                log(error == null ? "the source exported to " + out : "the source export failed: " + error);
                Toast.makeText(this, error == null
                        ? "The source is in " + out.getAbsolutePath()
                        : error, Toast.LENGTH_LONG).show();
                refresh();
            });
        }, "export-source").start();
    }

    private String unzipAsset(String asset, File outDir) {
        try (ZipInputStream zip = new ZipInputStream(getAssets().open(asset))) {
            //noinspection ResultOfMethodCallIgnored
            outDir.mkdirs();
            String root = outDir.getCanonicalPath();
            ZipEntry entry;
            byte[] buffer = new byte[1 << 16];
            while ((entry = zip.getNextEntry()) != null) {
                if (entry.isDirectory()) continue;
                File target = new File(outDir, entry.getName());
                String path = target.getCanonicalPath();        /* refuses ../ entries (zip slip) */
                if (!path.startsWith(root + File.separator))
                    return "The source archive holds an unsafe path: " + entry.getName();
                File parent = target.getParentFile();
                if (parent == null) parent = outDir;
                //noinspection ResultOfMethodCallIgnored
                parent.mkdirs();
                File tmp = new File(parent, target.getName() + ".tmp");
                try {
                    try (OutputStream out = new FileOutputStream(tmp)) {
                        int n;
                        while ((n = zip.read(buffer)) > 0) out.write(buffer, 0, n);
                    }
                    if (!tmp.renameTo(target)) return "The source file could not be moved into place: " + entry.getName();
                } finally {
                    if (tmp.exists()) {
                        //noinspection ResultOfMethodCallIgnored
                        tmp.delete();
                    }
                }
            }
            return null;
        } catch (java.io.FileNotFoundException e) {
            return "This build carries no source asset (make android-source builds it into the APK).";
        } catch (IOException e) {
            return "The source could not be exported: " + e.getMessage();
        }
    }

    // ----------------------------------------------------------- state

    private void startWorking(String message) {
        working = true;
        status.setText(message);
        setButtons();
    }

    private void stopWorking() {
        working = false;
    }

    private void setButtons() {
        prepareButton.setEnabled(!working && romPresent());
        playButton.setEnabled(!working && prepared());
        logButton.setEnabled(!working);
        sourceButton.setEnabled(!working);
        float alpha = working ? 0.5f : 1f;
        prepareButton.setAlpha(romPresent() ? alpha : 0.5f);
        playButton.setAlpha(prepared() ? alpha : 0.5f);
    }

    private void refresh() {
        try {
            subtitle.setText("the launcher · version "
                    + getPackageManager().getPackageInfo(getPackageName(), 0).versionName);
        } catch (android.content.pm.PackageManager.NameNotFoundException e) {
            subtitle.setText("the launcher");
        }
        StringBuilder s = new StringBuilder();
        s.append("Workspace:  ").append(workspace.getAbsolutePath()).append('\n');
        s.append("ROM:  ").append(romPresent()
                ? "in the workspace (data/dqix.nds)" : "not chosen yet");
        if (romPresent()) {
            s.append("  (").append(humanBytes(romFile().length())).append(')');
        }
        s.append('\n');
        s.append("Game folder:  ").append(prepared()
                ? "ready — data/code is prepared" : "not prepared");
        status.setText(s.toString());
        setButtons();
    }
}
