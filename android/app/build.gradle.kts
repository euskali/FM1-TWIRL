// SPDX-License-Identifier: GPL-3.0-only
import java.io.File

plugins {
    id("com.android.application")
}

// CI and the scripts pass -PversionCode=N so every sideloaded build upgrades in place.
val appVersionCode = (providers.gradleProperty("versionCode").orNull ?: "1").toInt()
val ndkVer = "29.0.14206865"

android {
    namespace = "com.uskali.twirl"
    compileSdk = 36
    ndkVersion = ndkVer

    defaultConfig {
        applicationId = "com.uskali.twirl"
        minSdk = 28          // the HiFi Walker G7 runs Android 9 (API 28)
        targetSdk = 36
        versionCode = appVersionCode
        versionName = "0.1.$appVersionCode"
    }
    signingConfigs {
        // One key for debug and release, kept in the repo (the repo is private): an update only installs over the
        // app when it is signed with the same key. Move it to a secret before the repo goes public.
        create("twirl") {
            storeFile = rootProject.file("keystore/twirl.jks")
            storePassword = providers.gradleProperty("TWIRL_STORE_PASSWORD").orNull ?: "twirlmustache"
            keyAlias = "twirl"
            keyPassword = providers.gradleProperty("TWIRL_KEY_PASSWORD").orNull ?: "twirlmustache"
        }
    }
    buildTypes {
        debug { signingConfig = signingConfigs.getByName("twirl") }
        release {
            isMinifyEnabled = false
            signingConfig = signingConfigs.getByName("twirl")
        }
    }
    buildFeatures { buildConfig = true }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    packaging {
        // The firmware program must be a real file on the player (it is run, not loaded): keep the "libs" unpacked.
        jniLibs { useLegacyPackaging = true }
    }
    testOptions { unitTests.isReturnDefaultValues = true }
}

dependencies {
    testImplementation("junit:junit:4.13.2")
}

// ---- The Twirl firmware, built for the player. The very same C the FM-1 runs (firmware/src/twirl.c) with the
// computer harness the tests use (tests/host.c): run with a song and a script, it writes what the FM-1 would play.
// Built with the NDK's clang into src/main/jniLibs/<abi>/libtwirlfm1.so (an executable; the name only has to look
// like a library for the installer to unpack it next to the app's other native code).
val fm1Repo: File = rootProject.projectDir.parentFile
val fm1Abis = mapOf("arm64-v8a" to "aarch64-linux-android28", "x86_64" to "x86_64-linux-android28")
val fm1Native = tasks.register("fm1Native") {
    description = "Builds firmware/src/twirl.c with tests/host.c for the player (NDK $ndkVer)"
    val sdk = androidComponents.sdkComponents.sdkDirectory
    val outDir = project.file("src/main/jniLibs")
    inputs.dir(File(fm1Repo, "firmware/src"))
    inputs.dir(File(fm1Repo, "firmware/hal"))
    inputs.dir(File(fm1Repo, "firmware/gen"))
    inputs.file(File(fm1Repo, "tests/host.c"))
    outputs.dir(outDir)
    doLast {
        val os = System.getProperty("os.name").lowercase()
        val hostTag = when {
            os.contains("win") -> "windows-x86_64"
            os.contains("mac") -> "darwin-x86_64"
            else -> "linux-x86_64"
        }
        val suffix = if (os.contains("win")) ".cmd" else ""
        val bin = File(sdk.get().asFile, "ndk/$ndkVer/toolchains/llvm/prebuilt/$hostTag/bin")
        if (!bin.isDirectory) throw GradleException("NDK $ndkVer not found at $bin: install it (Android Studio > SDK Manager > SDK Tools > NDK, side by side)")
        for ((abi, target) in fm1Abis) {
            val out = File(outDir, "$abi/libtwirlfm1.so")
            out.parentFile.mkdirs()
            val cmd = listOf(
                File(bin, "$target-clang$suffix").path, "-O2", "-Wall", "-Wno-unused-function", "-DDINGHY_HOST",
                "-I${File(fm1Repo, "firmware/hal")}", "-I${File(fm1Repo, "firmware/src")}",
                "-I${File(fm1Repo, "firmware/gen")}", "-o", out.path, File(fm1Repo, "firmware/src/twirl.c").path
            )
            val p = ProcessBuilder(cmd).redirectErrorStream(true).start()
            val log = p.inputStream.bufferedReader().readText()
            if (p.waitFor() != 0) throw GradleException("fm1Native ($abi) failed:\n$log")
            if (log.isNotBlank()) logger.lifecycle(log)
        }
    }
}
tasks.named("preBuild") { dependsOn(fm1Native) }
