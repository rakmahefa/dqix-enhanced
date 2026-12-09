/* The ES pass's own driver (tests/packaging/test_gles_pass.py): reads one
 * shader source from stdin, applies glsl_es300, writes the translation to
 * stdout — so the suite proves the real function, not a re-implementation. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "glsl_es.h"

int main(void) {
    char* buf = NULL;
    size_t cap = 0, len = 0;
    for (;;) {
        if (len + 65536 > cap) { cap = cap ? cap * 2 : 1 << 20; buf = realloc(buf, cap); }
        size_t got = fread(buf + len, 1, cap - len - 1, stdin);
        if (!got) break;
        len += got;
    }
    if (!buf) { fprintf(stderr, "no input\n"); return 1; }
    buf[len] = 0;
    const char* out = glsl_es300(buf);
    fwrite(out, 1, strlen(out), stdout);
    return 0;
}
