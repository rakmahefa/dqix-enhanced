/* The build's own ROM extractor (tools/extract_rom.py), in C.
 *
 * The desktop build extracts the ROM with the Python script; the Android
 * launcher (the port plan's M8) has no Python and no PC — the player picks
 * their ROM in the app, and the app prepares the game folder itself. The
 * extractor is the whole no-PC pipeline's data half: the ROM's code comes
 * out as data/code, the same layout the Python writes, and the runtime
 * loads it exactly as it loads the desktop build's.
 *
 * The output is byte-identical to the Python's (tests/packaging/
 * test_rom_extract.py proves it on a synthetic ROM — never a real one,
 * the first non-negotiable), so a workspace prepared on either side runs
 * on both: the same files, the same formats, the same folder layout.
 */
#ifndef DQIX_ROM_EXTRACT_H
#define DQIX_ROM_EXTRACT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Extract the game's code from a DS ROM into out_dir (the data/code
 * folder the runtime loads: arm9/, arm7/, arm9_overlays/).
 *
 * The ROM is checked first the way tools/check-rom.py checks it: the
 * Nintendo DS header must be complete and its game-code field sane; the
 * known DQIX codes are named in the status, unknown ones pass through
 * as the legacy script did.
 *
 * Returns 0 on success. On any failure returns nonzero and status
 * carries the one human line that says why (never a crash: a
 * malformed file is a launcher's bad day, not a fatal one).
 */
int rom_extract(const char* rom_path, const char* out_dir,
                char* status, size_t status_size);

#ifdef __cplusplus
}
#endif

#endif /* DQIX_ROM_EXTRACT_H */
