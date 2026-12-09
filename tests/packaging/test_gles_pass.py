"""The GLSL 330 -> ES 300 pass (runtime/glsl_es.c) — the first device Play's
own story closed by proof, not hope.

The owner's first Play crashed inside the window: the renderer asked desktop
SDL for a 3.3 core context, and Android has no desktop GL — one library set,
GLES — so even the software fallback's window failed (SDL puts
SDL_WINDOW_OPENGL on every Android window, and the desktop profile poisons
the library load for both). The fix is the request (frontend_sdl.c asks an
ES 3.2 context on Android) and the translation (glsl_es.c: the shaders are
GLSL 330 core, and ES 300 is the same language minus a version line, the
default precision, and noperspective).

This suite holds all of it:

  * every shader in gl_render.c runs through the real glsl_es300 (compiled
    with the runtime's own file, driven from stdin — not a re-implementation)
    and the translation is asserted by shape: the ES version line, the
    precision block, no noperspective left, no 330 left;
  * glslangValidator compiles each translated shader as ES 300 — the pass
    held against a real compiler on every push (skipped only where the tool
    is absent: a contributor's minimal image; CI installs glslang-tools);
  * the request itself is held in the source text, the packaging suite's own
    idiom: Android asks PROFILE_ES 3.2, the desktop still asks PROFILE_CORE
    3.3, the renderer's desktop-only symbols are loaded-but-not-required and
    the ES-without-3.2 case is refused by name to the software renderer, and
    a startup failure ends the process clean (the device log's own marker,
    then _exit — the first device log's crash-after-summary was exit(1)
    tearing down with a live thread).

Skipped when no C compiler is present (as the extractor suite is).
"""
from __future__ import annotations

import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GLSL_ES_C = ROOT / "runtime" / "glsl_es.c"
DRIVER_C = ROOT / "tests" / "gles_pass" / "driver.c"
GL_RENDER_C = ROOT / "runtime" / "gl_render.c"
FRONTEND_SDL_C = ROOT / "runtime" / "frontend_sdl.c"

ES_HEAD = (
    "#version 300 es\n"
    "precision highp float; precision highp int;\n"
    "precision highp sampler2D; precision highp usampler2D; precision highp isampler2D;\n"
)

_C_ESCAPES = {"n": "\n", "t": "\t", '"': '"', "\\": "\\"}


def _decode_c_literals(spans: list[str]) -> str:
    """Concatenated C string literal bodies -> the real text (the shaders use
    \\n and nothing else exotic; anything else passes through as written)."""
    out = []
    for s in spans:
        i = 0
        while i < len(s):
            if s[i] == "\\" and i + 1 < len(s):
                out.append(_C_ESCAPES.get(s[i + 1], s[i : i + 2]))
                i += 2
            else:
                out.append(s[i])
                i += 1
    return "".join(out)


def shaders_from_gl_render() -> dict[str, str]:
    """Every `static const char* VS_*/FS_*` in gl_render.c, decoded to the
    text the driver hands the GL (a bad edit here fails the parse loudly)."""
    src = GL_RENDER_C.read_text()
    found: dict[str, str] = {}
    for m in re.finditer(r'static const char\* ((?:VS|FS)_\w+)\s*=', src):
        name, i = m.group(1), m.end()
        spans: list[str] = []
        while i < len(src):
            ch = src[i]
            if src.startswith("/*", i):                        # a C comment between the literals
                j = src.find("*/", i + 2)
                if j < 0:
                    raise AssertionError(f"{name}: unterminated comment")
                i = j + 2
            elif src.startswith("//", i):
                i = src.find("\n", i)
                i = len(src) if i < 0 else i
            elif ch == '"':                                   # one string literal
                j = i + 1
                lit = []
                while j < len(src) and src[j] != '"':
                    if src[j] == "\\":
                        lit.append(src[j : j + 2])
                        j += 2
                    else:
                        lit.append(src[j])
                        j += 1
                if j >= len(src):
                    raise AssertionError(f"{name}: unterminated string literal")
                spans.append("".join(lit))
                i = j + 1
            elif ch in " \t\r\n\\":
                i += 1                                      # the line-continuation joins
            elif ch == ";":
                break                                       # the definition's end
            else:
                raise AssertionError(f"{name}: unexpected text at {src[i:i+20]!r}")
        if not spans:
            raise AssertionError(f"{name}: no string literals")
        found[name] = _decode_c_literals(spans)
    if not found:
        raise AssertionError("no shaders found in gl_render.c")
    return found


class GlslESPassTests(unittest.TestCase):
    """Compiled once for the class: the real glsl_es300 behind the driver."""

    driver: str | None = None

    @classmethod
    def setUpClass(cls):
        cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not cc:
            raise unittest.SkipTest("no C compiler (a contributor's minimal image)")
        cls.build = tempfile.mkdtemp(prefix="gles-pass-")
        exe = str(Path(cls.build) / "driver")
        r = subprocess.run(
            [cc, "-O2", "-w", "-I", str(ROOT / "runtime"),
             str(GLSL_ES_C), str(DRIVER_C), "-o", exe],
            capture_output=True, text=True)
        if r.returncode != 0:
            raise AssertionError(f"the pass does not compile:\n{r.stderr}")
        cls.driver = exe

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.build, ignore_errors=True)

    def pass_through(self, source: str) -> str:
        assert self.driver
        r = subprocess.run([self.driver], input=source.encode(),
                           capture_output=True, timeout=60)
        self.assertEqual(r.returncode, 0, r.stderr.decode())
        return r.stdout.decode()

    def test_every_shader_translates_and_compiles_as_es300(self):
        glslang = shutil.which("glslangValidator")
        shaders = shaders_from_gl_render()
        self.assertGreaterEqual(len(shaders), 9, "gl_render.c's shader set shrank")
        for name, src in sorted(shaders.items()):
            with self.subTest(shader=name):
                self.assertTrue(src.startswith("#version 330 core\n"), f"{name} is not desktop 330")
                out = self.pass_through(src)
                # the shape: the ES header, and nothing desktop left
                self.assertTrue(out.startswith(ES_HEAD), f"{name}: no ES header")
                self.assertNotIn("#version 330", out, f"{name}: the version line survived")
                self.assertNotIn("noperspective", out, f"{name}: noperspective survived")
                # the body carried: everything after the header is the shader's own
                self.assertIn(src.split("\n", 1)[1].replace("noperspective ", ""),
                              out.replace("noperspective ", ""))
                if glslang:
                    ext = ".vert" if name.startswith("VS") else ".frag"
                    f = Path(self.build) / (name + ext)
                    f.write_text(out)
                    r = subprocess.run([glslang, str(f)],
                                       capture_output=True, text=True, timeout=60)
                    self.assertEqual(r.returncode, 0, f"{name}: glslang rejects the translation:\n{r.stdout}{r.stderr}")

    def test_not_330_passes_through_unchanged(self):
        other = "#version 100\nvoid main() { gl_FragColor = vec4(1.0); }\n"
        self.assertEqual(self.pass_through(other), other)
        self.assertEqual(self.pass_through(""), "")

    def test_the_es_header_is_the_documented_one(self):
        header = GLSL_ES_C.read_text()
        self.assertIn('"#version 300 es\\n"', header)
        self.assertIn('"precision highp float; precision highp int;\\n"', header)
        self.assertIn('"precision highp sampler2D; precision highp usampler2D; precision highp isampler2D;\\n"', header)

    def test_frontend_asks_es32_on_android_core33_elsewhere(self):
        src = FRONTEND_SDL_C.read_text()
        body = src[src.index("static int try_gl"):src.index("SDL_GL_CreateContext")]
        m = re.search(r"#ifdef __ANDROID__(.*?)#else(.*?)#endif", body, re.S)
        self.assertTrue(m, "the try_gl platform split is gone")
        android, desktop = m.group(1), m.group(2)
        self.assertIn("SDL_GL_CONTEXT_PROFILE_ES", android)
        self.assertIn("SDL_GL_CONTEXT_MAJOR_VERSION, 3", android)
        self.assertIn("SDL_GL_CONTEXT_MINOR_VERSION, 2", android)
        self.assertIn("SDL_GL_CONTEXT_PROFILE_CORE", desktop)
        self.assertIn("SDL_GL_CONTEXT_MINOR_VERSION, 3", desktop)

    def test_the_indexed_state_is_optional_and_refused_by_name(self):
        src = GL_RENDER_C.read_text()
        m = re.search(r"#define GL_FUNCS_OPTIONAL\(X\) \\\n(.*?)\n\n", src, re.S)
        self.assertTrue(m, "the optional function list is gone")
        for name in ("glColorMaski", "glEnablei", "glDisablei", "glBindFragDataLocation"):
            self.assertIn(name, m.group(1), f"{name} left the optional list")
            self.assertNotIn(f"X(void, {name},", src.replace(m.group(1), ""),
                             f"{name} is still required at load")
        self.assertIn("OpenGL ES 3.2 needed", src, "the ES-without-3.2 refusal line is gone")
        self.assertIn("glsl_es300(src)", src, "compile() no longer translates on Android")

    def test_a_fatal_start_ends_the_process_clean(self):
        src = FRONTEND_SDL_C.read_text()
        self.assertIn("static void fatal_start(", src)
        self.assertIn("device_log_exit(1);", src)
        self.assertIn("_exit(1);", src)
        self.assertNotIn('"SDL_CreateWindow failed: %s\\n", SDL_GetError()); exit(1)',
                         src, "the old exit(1) path survived")


if __name__ == "__main__":
    unittest.main()
