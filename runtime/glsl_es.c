/* GLSL 330 -> ES 300 (runtime/glsl_es.h — the design and the reasons). */
#include <stdlib.h>
#include <string.h>

#include "glsl_es.h"

/* The ES header every translated shader starts with: the version, then the
 * default precision ES requires (float, int, and the three sampler types
 * gl_render.c's shaders use — highp all: the fog computes 24-bit depth from
 * a sampled colour, and the DS's 5-bit colour work deserves its bits back). */
static const char ES_HEAD[] =
    "#version 300 es\n"
    "precision highp float; precision highp int;\n"
    "precision highp sampler2D; precision highp usampler2D; precision highp isampler2D;\n";

const char* glsl_es300(const char* src) {
    static const char DESKTOP[] = "#version 330 core";
    static const char NOPERSP[] = "noperspective ";
    if (!src) return src;
    /* only the renderer's own sources pass through the translation: anything
     * else (a future shader, a bad edit) reaches the driver as it is, and
     * the compile error names it */
    if (strncmp(src, DESKTOP, sizeof DESKTOP - 1) != 0) return src;
    char* out = malloc(strlen(src) + sizeof ES_HEAD + 1);
    if (!out) return src;   /* no translation is never a fatal day: the compile names it */
    memcpy(out, ES_HEAD, sizeof ES_HEAD - 1);
    char* w = out + sizeof ES_HEAD - 1;
    const char* r = src + sizeof DESKTOP - 1;         /* past the version line; its \n stays */
    while (*r) {
        if (strncmp(r, NOPERSP, sizeof NOPERSP - 1) == 0) { r += sizeof NOPERSP - 1; continue; }
        *w++ = *r++;
    }
    *w = 0;
    return out;
}
