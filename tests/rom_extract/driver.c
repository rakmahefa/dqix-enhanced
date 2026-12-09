/* The C extractor's driver (tests/rom_extract): the Python side of the
 * equivalence test runs tools/extract_rom.py on the same synthetic ROM
 * and the two trees must be identical, byte for byte, file for file.
 *
 * The driver prints the status (the launcher's own line) to stderr and
 * returns the extractor's code, so the failure paths are tested the way
 * the launcher sees them.
 */
#include <stdio.h>

#include "rom_extract.h"

int main(int argc, char** argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <rom> <out dir>\n", argv[0]);
        return 2;
    }
    char status[1024];
    int r = rom_extract(argv[1], argv[2], status, sizeof status);
    fprintf(stderr, "%s\n", status);
    return r;
}
