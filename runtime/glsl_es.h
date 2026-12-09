/* GLSL 330 -> ES 300 (runtime/gl_render.c's shaders on Android).
 *
 * The renderer's shaders are desktop GLSL 330 core — and the language ES 3.0
 * speaks is the same for everything they use (in/out, flat, texture(),
 * texelFetch(), textureGrad(), gl_FragDepth, the integer ops, the dynamic
 * indexing), minus exactly three things:
 *
 *   1. the version line:      #version 330 core  ->  #version 300 es
 *   2. the default precision  ES requires one for float and int (and the
 *                              samplers: highp — the fog reads 24-bit depth
 *                              as a colour, and a lowp sampler would eat it)
 *   3. noperspective           ES 300 has no screen-linear interpolation.
 *                              Only the edge weights' barycentrics use it;
 *                              they go perspective-correct instead — the
 *                              same falloff to 0 at each edge, distributed
 *                              slightly differently along a perspective view.
 *
 * One pure function, no GL and no SDL: the packaging suite compiles it on
 * the host and runs every one of the renderer's own shaders through it,
 * and glslangValidator (glslang-tools) then compiles the translated source
 * as ES 300 in CI — the pass is tested, never blind. Android calls it from
 * gl_render.c's compile(); the desktop never does (a core 3.3 context
 * takes the sources as they are).
 */
#pragma once

const char* glsl_es300(const char* src);
