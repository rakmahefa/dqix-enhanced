package com.rakmahefa.dqix;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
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
 */
public class LauncherActivity extends Activity {

    /** The preparation, in the payload (runtime/android_launcher.c):
     *  the ROM extracted into the workspace's data/code. Returns the
     *  status — the game it found, the extraction's line — or throws
     *  with the one line that says why it could not. */
    private native String prepareWorkspace(String rom, String outDir);

    private static final String PREFS = "dqix-launcher";
    private static final String PREF_WORKSPACE = "workspace";
    private static final int PICK_ROM = 41;

    private File workspace = null;
    private TextView status = null;
    private TextView subtitle = null;
    private Button prepareButton = null;
    private Button playButton = null;
    private Button sourceButton = null;
    private boolean working = false;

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
        if (requestCode != PICK_ROM || resultCode != RESULT_OK || data == null || data.getData() == null) return;
        final Uri uri = data.getData();
        final File target = romFile();
        startWorking("Copying the ROM into the workspace…");
        new Thread(() -> {
            String error = copyRom(uri, target);
            runOnUiThread(() -> {
                stopWorking();
                if (error == null) {
                    Toast.makeText(this, "The ROM is in the workspace.", Toast.LENGTH_SHORT).show();
                } else {
                    //noinspection ResultOfMethodCallIgnored
                    target.delete();
                    Toast.makeText(this, error, Toast.LENGTH_LONG).show();
                }
                refresh();
            });
        }, "copy-rom").start();
    }

    /** Copy the picked document into the workspace as data/dqix.nds.
     *  A zip is opened and its .nds entry taken out (the same rule the
     *  desktop's BUILD scripts hold); anything else is copied raw. */
    private String copyRom(Uri uri, File target) {
        try (InputStream in = new java.io.BufferedInputStream(
                getContentResolver().openInputStream(uri), 8)) {
            if (in == null) return "The chosen file could not be read.";
            //noinspection ResultOfMethodCallIgnored
            target.getParentFile().mkdirs();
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
                            try (OutputStream out = new FileOutputStream(target)) {
                                pump(zip, out);
                            }
                            return null;
                        }
                    }
                    return "No Dragon Quest IX ROM (.nds) was found in that zip.";
                }
            }
            try (OutputStream out = new FileOutputStream(target)) {
                pump(in, out);
            }
            return null;
        } catch (IOException | SecurityException e) {
            return "The ROM could not be copied: " + e.getMessage();
        }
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
        return romPresent() && new File(codeDir(), "arm9_overlays/overlays.yaml").isFile();
    }

    // ---------------------------------------------------------- prepare

    private void prepare() {
        if (!romPresent() || working) return;
        startWorking("Preparing the game folder from the ROM…");
        final String rom = romFile().getAbsolutePath();
        final String out = codeDir().getAbsolutePath();
        new Thread(() -> {
            String note;
            try {
                note = prepareWorkspace(rom, out);
            } catch (IllegalArgumentException e) {
                note = null;
                final String message = e.getMessage();
                runOnUiThread(() -> {
                    stopWorking();
                    Toast.makeText(this, message, Toast.LENGTH_LONG).show();
                    refresh();
                });
                return;
            }
            final String shown = note;
            runOnUiThread(() -> {
                stopWorking();
                Toast.makeText(this, shown, Toast.LENGTH_LONG).show();
                refresh();
            });
        }, "prepare").start();
    }

    // ------------------------------------------------------------ play

    private void play() {
        if (!prepared()) return;
        startActivity(new Intent(this, DQIXActivity.class));
    }

    // ------------------------------------------------- the source export

    /** The source rides in the APK (assets/source.zip, the same tracked
     *  tree the source archive ships — the two-download contract, one
     *  download on Android) and exports to <workspace>/source/, the
     *  layout the desktop launcher searches beside itself. */
    private void exportSource() {
        if (working) return;
        startWorking("Exporting the source…");
        new Thread(() -> {
            File out = new File(workspace, "source");
            String error = unzipAsset("source.zip", workspace);
            runOnUiThread(() -> {
                stopWorking();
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
            ZipEntry entry;
            byte[] buffer = new byte[1 << 16];
            while ((entry = zip.getNextEntry()) != null) {
                if (entry.isDirectory()) continue;
                File target = new File(outDir, entry.getName());
                File parent = target.getParentFile();
                if (parent != null) //noinspection ResultOfMethodCallIgnored
                    parent.mkdirs();
                try (OutputStream out = new FileOutputStream(target)) {
                    int n;
                    while ((n = zip.read(buffer)) > 0) out.write(buffer, 0, n);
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
