/* The launcher's JNI surface (the port plan's M8).
 *
 * The Android launcher (LauncherActivity.java) is the product's own
 * first screen: the player picks their ROM and the workspace folder
 * there, and the app prepares the game folder itself — no PC, no USB
 * push. The preparation is the payload's own extractor (rom_extract.c,
 * the port of tools/extract_rom.py the equivalence test holds), so the
 * folder a phone prepares is the desktop build's own game folder, and
 * the game then runs through the runtime's interpreter (the empty
 * tables fall to it by construction; dispatch.c), the timing
 * interp.c carries since M8.
 *
 * Android only: on every other platform this file compiles to nothing
 * (the desktop's own prepare is BUILD.sh and its Python), the same
 * shape runtime/coro_aarch64.c set for the platform's own files.
 */
#ifdef __ANDROID__

#include <jni.h>
#include <string.h>

#include "rom_extract.h"

/* LauncherActivity.prepareWorkspace(rom, outDir): the ROM copied into
 * the workspace (data/dqix.nds) extracted into data/code. Returns the
 * status — the game it found, the extraction's own line — or throws
 * with the one human line that says why it could not. */
JNIEXPORT jstring JNICALL
Java_com_rakmahefa_dqix_LauncherActivity_prepareWorkspace(JNIEnv* env, jobject thiz,
                                                          jstring jrom, jstring jout) {
    (void)thiz;
    const char* rom = (*env)->GetStringUTFChars(env, jrom, NULL);
    const char* out = (*env)->GetStringUTFChars(env, jout, NULL);
    if (!rom || !out) return NULL;                        /* OutOfMemoryError already pending */
    char status[512];
    int r = rom_extract(rom, out, status, sizeof status);
    (*env)->ReleaseStringUTFChars(env, jrom, rom);
    (*env)->ReleaseStringUTFChars(env, jout, out);
    if (r != 0) {
        jclass ex = (*env)->FindClass(env, "java/lang/IllegalArgumentException");
        if (ex) (*env)->ThrowNew(env, ex, status);       /* the launcher shows the line */
        return NULL;
    }
    return (*env)->NewStringUTF(env, status);
}

#else

/* the desktop's own prepare is BUILD.sh and its Python: nothing here */

#endif /* __ANDROID__ */
