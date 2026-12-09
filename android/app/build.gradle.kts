plugins {
    id("com.android.application")
}

/*
 * The port plan's M7, the launcher M8: the Gradle launcher APK, after
 * DQ9Recompiled's android/ project (birabittoh, MIT — the NOTICE beside
 * this file carries the attribution). This Gradle project does NOT
 * drive CMake or the recompiler: the payload (libdqix.so, holding
 * SDL_main) is built separately — the template by CI, a player's own
 * full-speed one from their own ROM on their PC (this fork distributes
 * no game code ever, MILESTONES.md's first non-negotiable):
 *
 *     make android-sdl2          # SDL2 for arm64, the NDK (once)
 *     make android ROM=...       # the payload, staged into jniLibs
 *     make android-source        # the source asset (the launcher's Export)
 *     gradle assembleRelease     # this project, into the installable APK
 *
 * The launcher (LauncherActivity, M8) is the app's first screen: the
 * player picks their ROM and the workspace folder on the phone, the
 * app prepares the game folder itself, and the game runs through the
 * runtime's interpreter — no PC needed for the template flow. The APK
 * assembles without a payload staged too (CI does exactly that, with
 * the empty game surface riding in), so the packaging is provable
 * without a ROM. See android/README.md for the whole flow.
 */

/*
 * The version comes from the newest v* tag reachable from HEAD, so a CI
 * build and a local build of the same commit agree. Override with
 * -PappVersionName= or DQIX_VERSION_NAME when git history is unavailable
 * (after DQ9Recompiled's own trick, MIT).
 */
val appVersionName: String = run {
    val override = (project.findProperty("appVersionName") as String?)
        ?: System.getenv("DQIX_VERSION_NAME")
    if (!override.isNullOrBlank()) return@run override.removePrefix("v")
    try {
        val proc = ProcessBuilder("git", "describe", "--tags", "--abbrev=0", "--match", "v*")
            .directory(rootProject.projectDir)
            .redirectErrorStream(true)
            .start()
        val out = proc.inputStream.bufferedReader().readText().trim()
        if (proc.waitFor() == 0 && out.isNotEmpty()) out.removePrefix("v") else "0.0.0"
    } catch (e: Exception) {
        "0.0.0"
    }
}

// Packed major/minor/patch so it rises with every release; Android refuses
// to install an APK whose versionCode is lower than the installed one.
val appVersionCode: Int = run {
    val parts = Regex("""^(\d+)\.(\d+)\.(\d+)""").find(appVersionName)?.destructured
        ?: return@run 1
    val (major, minor, patch) = parts
    maxOf(1, major.toInt() * 1_000_000 + minor.toInt() * 1_000 + patch.toInt())
}

android {
    namespace = "com.rakmahefa.dqix"
    compileSdk = 34

    defaultConfig {
        applicationId = "com.rakmahefa.dqix"
        // 24 = Android 7.0: the same minimum the NDK build targets
        // (the Makefile's NDK_API); the first with a libc complete
        // enough for the game's runtime.
        minSdk = 24
        targetSdk = 34
        versionCode = appVersionCode
        versionName = appVersionName

        ndk {
            // Only arm64 is built (the phones; the tablets to come).
            abiFilters += "arm64-v8a"
        }
    }

    /*
     * A stable sideload signing key, when there is one: a machine's debug
     * keystore makes every build a different signer, so installing over
     * an existing copy fails with INSTALL_FAILED_UPDATE_INCOMPATIBLE and
     * the app (and its saves) has to be uninstalled first. The keystore
     * is not in the repository; create one with:
     *
     *   keytool -genkeypair -keystore android/keystore/sideload.jks \
     *     -storetype PKCS12 -storepass dqixenhanced -keypass dqixenhanced \
     *     -alias dqixenhanced -keyalg RSA -keysize 2048 -validity 10950 \
     *     -dname "CN=DQIX Enhanced Sideload"
     *
     * Path, alias and passwords are overridable through gradle properties
     * (-PsideloadKeystore=...) or the environment; without a keystore the
     * build falls back to debug signing.
     */
    fun signingSetting(property: String, env: String, fallback: String): String =
        listOf(project.findProperty(property) as String?, System.getenv(env), fallback)
            .firstOrNull { !it.isNullOrBlank() }!!

    // Resolved against android/, not app/.
    val sideloadKeystore = rootProject.file(
        signingSetting("sideloadKeystore", "DQIX_KEYSTORE", "keystore/sideload.jks")
    )

    signingConfigs {
        if (sideloadKeystore.isFile) {
            create("sideload") {
                storeFile = sideloadKeystore
                storePassword = signingSetting(
                    "sideloadKeystorePassword", "DQIX_KEYSTORE_PASSWORD", "dqixenhanced")
                keyAlias = signingSetting(
                    "sideloadKeyAlias", "DQIX_KEY_ALIAS", "dqixenhanced")
                keyPassword = signingSetting(
                    "sideloadKeyPassword", "DQIX_KEY_PASSWORD", "dqixenhanced")
            }
        }
    }

    // The prebuilt native libraries: SDL2 and the payload, staged into
    // jniLibs/arm64-v8a/ by the Makefile's android target (or the stub).
    sourceSets["main"].jniLibs.srcDirs(
        layout.projectDirectory.dir("jniLibs")
    )

    /*
     * SDL2's Android Java glue (org.libsdl.app.*) comes from the SDL2
     * source tree libSDL2.so was built from, not from this repository:
     * the native side registers its methods against these exact classes,
     * so a copy that drifts from the library aborts the app in
     * System.loadLibrary.
     *
     * Point -PsdlJavaDir=... or SDL2_JAVA_DIR at
     * <SDL2 source>/android-project/app/src/main/java.
     */
    val sdlJavaDir = rootProject.file(
        (project.findProperty("sdlJavaDir") as String?)
            ?: System.getenv("SDL2_JAVA_DIR")
            ?: "../build/sdl2-android/src/android-project/app/src/main/java"
    )
    require(sdlJavaDir.isDirectory) {
        "SDL2 Java glue not found at $sdlJavaDir: set SDL2_JAVA_DIR to " +
        "<SDL2 source>/android-project/app/src/main/java (make android-sdl2 fetches the source)"
    }
    sourceSets["main"].java.srcDirs(sdlJavaDir)

    buildTypes {
        release {
            isMinifyEnabled = false
            signingConfig = signingConfigs.findByName("sideload")
                ?: signingConfigs.getByName("debug")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    packaging {
        jniLibs.keepDebugSymbols += "**/*.so"
        jniLibs.useLegacyPackaging = true
    }
}

dependencies {
    // Nothing beyond the platform: the game's UI is its own (the in-game
    // menu), the netplay rides the payload's own stack, and updates are
    // the sideload flow (android/README.md).
}
