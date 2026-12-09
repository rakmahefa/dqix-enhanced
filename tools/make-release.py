#!/usr/bin/env python3
"""Make the zips for sharing privately (run from the project folder).

  tools/make-release.py <out dir> [--apk <path>]   (zips go in <out dir>/stable or /nightly)

  DQIX-PC-<version>.zip         the project as committed (git archive of HEAD):
                                BUILD.bat, the recompiler, the runtime... no game
                                code, no ROM
  DQIX-PC-<version>-extras.zip  the optional extras (wfc/: DQIX's downloads and
                                the DQVC schedule): game data, share with care
  DQIX-Enhanced-<version>-Android-arm64.zip
                                (only with --apk, and stable versions only):
                                the Android product — the launcher APK with the
                                payload and the source integrated in it — plus the
                                install note and recomplauncher.json, the same
                                family as the Windows/Linux RecompLauncher zips

Both unzip into a folder called DQIX-PC, so unzipping the extras zip over the
project puts them in DQIX-PC/extras/ where BUILD.bat looks.
"""
import copy, io, os, re, subprocess, sys, zipfile

apk = None
args = sys.argv[1:]
out = args.pop(0) if args else '.'
while args:
    if args[0] == '--apk' and len(args) > 1:
        apk = args[1]; args = args[2:]
    else:
        raise SystemExit(f'usage: {sys.argv[0]} <out dir> [--apk <path>]')
os.makedirs(out, exist_ok=True)
ver = re.search(r'DQIX_VERSION "([^"]+)"', open('runtime/version.h').read()).group(1)
out = os.path.join(out, 'nightly' if 'nightly' in ver else 'stable')        # release/stable, release/nightly
os.makedirs(out, exist_ok=True)

# the project, exactly as committed, with Windows line endings for the .bat files
tar = subprocess.run(['git', 'archive', '--format=zip', '--prefix=DQIX-PC/', 'HEAD'], check=True, capture_output=True).stdout
src = zipfile.ZipFile(io.BytesIO(tar))
p = os.path.join(out, f'DQIX-PC-{ver}.zip')
with zipfile.ZipFile(p, 'w', zipfile.ZIP_DEFLATED) as z:
    for info in src.infolist():
        data = src.read(info)
        if info.filename.lower().endswith(('.bat', '.txt')) and not info.filename.startswith('DQIX-PC/config/'):
            data = data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
        out_info = copy.copy(info)                                     # (src's own entry stays readable)
        out_info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(out_info, data)
print(p, os.path.getsize(p) // 1024, 'KB,', len(src.infolist()), 'entries')

# RecompLauncher's zips (stable versions only: the launcher installs the newest
# release that has one, so a nightly's would reach every launcher player): the
# same project with recomplauncher.json at the zip's top, one zip per system.
# The Linux one leaves out the .bat files, so the launcher, trying
# recomplauncher.json's programs in order, finds BUILD.sh and game/dqix.
if 'nightly' not in ver:
    for system in ('Windows-x64', 'Linux-x64'):
        p = os.path.join(out, f'DQIX-Enhanced-{ver}-{system}.zip')
        n = 0
        with zipfile.ZipFile(p, 'w', zipfile.ZIP_DEFLATED) as z:
            for info in src.infolist():
                name = info.filename[len('DQIX-PC/'):]
                if not name or (system.startswith('Linux') and name.lower().endswith('.bat')):
                    continue
                data = src.read(info)
                if system.startswith('Windows') and name.lower().endswith(('.bat', '.txt')) and not name.startswith('config/'):
                    data = data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
                zi = zipfile.ZipInfo(name, info.date_time)
                zi.compress_type = zipfile.ZIP_DEFLATED
                zi.create_system = 3                                   # Unix, so the modes below count
                mode = 0o755 if name.endswith('.sh') or name.endswith('/') else 0o644
                zi.external_attr = ((0o40000 | mode) << 16 | 0x10) if name.endswith('/') else (0o100000 | mode) << 16
                z.writestr(zi, data); n += 1
        print(p, os.path.getsize(p) // 1024, 'KB,', n, 'entries (RecompLauncher)')

    # Android joins the family (the port plan's M8): the product is one
    # download there — the APK IS the launcher + payload + source, the
    # two-download contract merged — so its zip carries the APK, the
    # install note and recomplauncher.json, not the project tree. The
    # APK is a build output (gradle): the release workflow builds it at
    # the tag and passes it here (--apk). No ROM and no game code in it,
    # as everywhere: the template's tables are the stub's empty ones.
    if apk:
        if not os.path.isfile(apk):
            raise SystemExit(f'the APK was not built: {apk}')
        p = os.path.join(out, f'DQIX-Enhanced-{ver}-Android-arm64.zip')
        android_txt = (
            'DQIX Enhanced - Android (arm64)\n'
            '==============================\n\n'
            'One download, the whole product: the launcher, the payload (the\n'
            "game's runtime) and the source, all integrated in the APK. No ROM\n"
            'and no game code in it, ever - your own cartridge dump becomes the\n'
            'game on your own phone:\n\n'
            '1. Install the APK (allow "unknown sources" for your browser or\n'
            '   file app when asked).\n'
            '2. Open "DQIX Enhanced".\n'
            '3. Choose the ROM: your own Dragon Quest IX dump (.nds, or a .zip\n'
            '   with it inside) - the USA (YDQE) or European (YDQP) version.\n'
            '4. Choose the workspace folder: the app offers the folders its\n'
            '   files can live in as plain paths (the app\'s own folders; the\n'
            '   saves and everything the game writes live there, reachable\n'
            '   over USB).\n'
            '5. "Prepare the game folder", then "Play".\n\n'
            'The game runs through the runtime\'s own interpreter this way. The\n'
            'full-speed recompiled game: build the payload from your ROM on your\n'
            'PC (make android ROM=... in the repository, android/README.md) and\n'
            'install your own APK over this one - the same workspace, the same\n'
            'saves.\n\n'
            'The source the contract ships: "Export the source" in the launcher,\n'
            'or the source archive in the same release.\n'
        )
        entries = {
            f'DQIX-Enhanced-{ver}-Android-arm64.apk': open(apk, 'rb').read(),
            'ANDROID.txt': android_txt.replace('\n', '\r\n').encode('ascii'),
            'recomplauncher.json': open('recomplauncher.json', 'rb').read(),
        }
        with zipfile.ZipFile(p, 'w', zipfile.ZIP_DEFLATED) as z:
            for name in sorted(entries):
                zi = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))   # fixed: the APK is a build output, not a tree
                zi.compress_type = zipfile.ZIP_DEFLATED
                zi.create_system = 3
                mode = 0o755 if name.endswith('.apk') else 0o644
                zi.external_attr = (0o100000 | mode) << 16
                z.writestr(zi, entries[name])
        print(p, os.path.getsize(p) // 1024, 'KB,', len(entries), 'entries (Android)')

# the extras (only where they are: they don't change between nightlies)
if not os.path.isdir('wfc') or not any(os.path.isfile(os.path.join('wfc', g, '_list.txt')) for g in os.listdir('wfc')):
    print('no extras here (wfc/): skipped'); sys.exit(0)
p = os.path.join(out, f'DQIX-PC-{ver}-extras.zip')
n = 0
with zipfile.ZipFile(p, 'w', zipfile.ZIP_DEFLATED) as z:
    for game in sorted(os.listdir('wfc')):
        d = os.path.join('wfc', game)
        if not os.path.isfile(os.path.join(d, '_list.txt')):
            continue
        for f in sorted(os.listdir(d)):
            z.write(os.path.join(d, f), f'DQIX-PC/extras/wfc/{game}/{f}'); n += 1
print(p, os.path.getsize(p) // 1024, 'KB,', n, 'files')
