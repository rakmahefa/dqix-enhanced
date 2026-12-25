# Credits and project history

DQIX Enhanced is a fork of [sackchief's dqix-enhanced](https://github.com/sackchief/dqix-enhanced),
the original Dragon Quest IX recompilation project. This fork continues from
that work with its own release channel, launcher, Android build, and
enhancements.

## The DQIX decompilation project

A big thank you to the [Dragon Quest IX decompilation project](https://github.com/DQIX/dqix-decomp)
(DQIX/dqix-decomp) and everyone who works on it. Its goal is to rebuild the
game's code as C that compiles back into the exact same game. DQIX Enhanced is
a port: it runs the game's own code on PC, with improvements on top.

### What this project uses

- The map of the game's code: `symbols.txt` and `relocs.txt` in
  `config/usa/arm9`. They identify where each of the main processor's
  approximately 14,800 functions starts and ends, how it is encoded, and for
  every call which part of the game's swappable code (its overlays) it goes
  to.
- Our recompiler reads that map to split the game into functions it can turn
  into C. About 1,300 of those functions have names in the map, which makes
  research much faster. Without it, this project would have taken far longer
  to get running.

### What the built game does not use

None of the decompilation project's decompiled C is included or used. Everything
in this repository — the recompiler, the runtime that stands in for the DS, the
renderers, multiplayer, mods, and tools — is this project's own work, with
parts translated from melonDS (see below). The decompilation project's data is
public domain; its notice is kept in `config/LICENSE-dqix-decomp.txt`.

### Independence

A copy of the symbol map lives in this repository, so nothing downloads
anything from the decompilation project. The second processor's code (ARM7) is
not in their map; our recompiler finds its functions itself.

### Our own decompilation work

This project also maintains a decompilation effort with a different aim:
understanding the parts of the game needed by its features (characters on the
field, menus, game data) so they can be changed safely. Each function rewritten
is checked against the game's own code while playing, and research-mode
recordings help determine how the code behaves. Sessions go to this project's
relay, not to the decompilation project's infrastructure.

That work builds on the decompilation project too: where a function is already
decompiled there, this project starts from their C (and their names for the
game's structures), rewrites it in this project's style, and checks it against
the game. Each such function records where it came from. If you would like to
help decompile the game in the open, the
[DQIX decompilation project](https://github.com/DQIX/dqix-decomp) welcomes
contributors.

## melonDS

The wireless chip, the 3D renderer, and the sound implementation follow research
from the [melonDS](https://github.com/melonDS-emu/melonDS) emulator. Translated
parts of melonDS are covered by GPL-3.0-or-later.

## License and third-party notices

DQIX Enhanced is licensed under **GPL-3.0-or-later**. See [LICENSE](../LICENSE).

Bundled or derived components include:

- public-domain game data from the DQIX decompilation project (`config/`), with
  its notice in `config/LICENSE-dqix-decomp.txt`;
- libslirp (BSD), under `third_party/libslirp`;
- stb_truetype, stb_image, and stb_vorbis (public domain);
- dr_flac (public domain / MIT-0);
- translated parts of melonDS (GPL-3.0-or-later).

Dragon Quest IX is © Square Enix / Level-5 / Armor Project / Bird Studio /
Koichi Sugiyama. This project is not affiliated with or endorsed by Square
Enix or Nintendo. It contains no game files and only works with a ROM dumped
from your own cartridge.
