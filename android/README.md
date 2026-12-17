# MCLA Android port

Android host and port scaffolding for **mcla-recomp** (*Midnight Club: Los
Angeles Complete Edition*, Xbox 360 title `545407F8`). It builds an installable
APK with a native (NDK/C++20 + JNI) library and a Vulkan presentation probe.

## What works in this APK

- **Android host app** (`com.mcla.android`, minSdk 26, targetSdk 35, arm64-v8a
  + x86_64): dark launcher UI with runtime diagnostics, game-data validation,
  display aspect calculation, `mcla.toml` editor/writer and a runtime screen.
- **Native core** (`libmcla_android.so`):
  - `mcla_android_core.cpp`: game-folder check ported from
    `MclaApp::ConstructRuntime` (5 required files) and
    `scripts/extract_game.py::xex_title_id` (XEX2 header title ID `545407F8`);
    `mcla.toml` writer for the fork's setting keys (defaults from
    `docs/settings.md`, Android forces `mcla_gpu_backend = "vulkan"`,
    `hdr = "off"`); aspect-ratio math ported from
    `src/aspect_ratio.cpp::MclaApplyAspectRatio` (720-line guest height,
    width 1280..4095, 16:9/43:18/auto, HUD correction `1280/width`).
  - `android_vulkan.cpp`: enumerates the Vulkan device for diagnostics and
    runs a real `VK_KHR_android_surface` + `VK_KHR_swapchain` clear-present
    probe on the game screen's `SurfaceView` (12 frames, R8G8B8A8 preferred).
  - `mcla_android_jni.cpp`: JNI bridge (`NativeBridge` Java class), thread-safe
    surface handoff via `ANativeWindow_fromSurface`, and the
    `MclaAndroidRunGame(ANativeWindow*, game_dir, config_path)` hook.
- **Build outputs**: 16 KB-page-aligned (`-Wl,-z,max-page-size=16384`) native
  libs for arm64-v8a and x86_64; debug APK signed with the debug key.
- **Full runtime integration (opt-in)**: `patches/rexglue-android-port.patch`
  patches ReXGlue v0.10.0 for Android (`surface_android`, Android CMake
  branches, ANativeWindow SDL window path, `AndroidRunWindowedApp` entry
  point); the root `CMakeLists.txt` has an `ANDROID` target that builds
  `libmcla_android_runtime.so` with `MclaAndroidRunGame` implemented in
  `port/mcla_android_runtime_example.cpp`; the app CMake/Gradle can link and
  stage that runtime into the APK with `-Pmcla.android.withRuntime=true`.

## What is not included

The repository contains **no game code, assets or keys**. The recompiled game
(`generated/default/`, ~29k functions) can only be generated locally with
ReXGlue codegen from the user's own legally obtained Xbox 360 disc image.
The SDK Android patch, runtime CMake target and entry point are provided in
this fork, but building the full runtime still requires initializing the SDK
third-party submodules, CMake 3.25+ for the SDK, and the generated sources;
device testing remains outstanding. See [`port/README.md`](port/README.md) for
the patch summary, exact build order and remaining limitations. Until the
runtime is built, the default APK reports `MCLA_ANDROID_WITH_RUNTIME=OFF` and
the "尝试启动游戏运行时" button explains what is missing after validating the
game data.

## Build

Requirements: Android SDK with platform 35, build-tools 35.0.0, CMake 3.22.1,
NDK 27.2.12479018; JDK 17+; Gradle 8.10 (or the generated wrapper).

```bash
export ANDROID_HOME=/path/to/android-sdk
cd android
./gradlew :app:assembleDebug       # or: ./scripts/build_apk.sh
```

Artifact: `android/app/build/outputs/apk/debug/app-debug.apk`
(copied to `android/dist/mcla-android-debug.apk` by `scripts/build_apk.sh`).

### Full runtime build (opt-in)

Requires the user's own disc image for `generated/default/`, initialized
ReXGlue SDK submodules, the SDK patch applied, and CMake 3.25+ for the SDK.
After following `port/README.md` steps 1–5, either let Gradle configure the
runtime from the SDK source tree (CMake 3.25+ selected with
`-Pmcla.android.cmakeVersion`) or point it at the prebuilt
`libmcla_android_runtime.so`:

```bash
cd android
./gradlew :app:assembleDebug \
  -Pmcla.android.withRuntime=true \
  -Pmcla.android.runtimeLib=/path/to/out/build/android-arm64/libmcla_android_runtime.so
```

`-Pmcla.android.runtimeExtraLibs="liba.so;libb.so"` can stage additional
shared libraries next to the runtime; `librexruntime.so` and
`librexgpu-xenos.so` in the runtime directory are copied automatically. A
prebuilt `runtimeLib` is a single-ABI artifact, so `withRuntime=true` defaults
the ABI filter to `arm64-v8a`; override with e.g.
`-Pmcla.android.abis=arm64-v8a,x86_64` when per-ABI libraries are available.

Host tests for the portable core (no Android device needed):

```bash
./scripts/run_host_tests.sh
```

Install/run on a device with Vulkan (use the game screen's "运行 Vulkan 呈现
测试" button):

```bash
adb install -r android/dist/mcla-android-debug.apk
adb shell am start -n com.mcla.android/.MainActivity
# Push extracted game data into the app folder (13 files, title 545407F8):
adb push game/. /sdcard/Android/data/com.mcla.android/files/game/
# Logs:
adb logcat -s MclaAndroid
```

## Screens

- **MainActivity**: native diagnostics (ABI/CPU/RAM/page size/Vulkan
  device/runtime state), game directory check (direct path + SAF folder
  inspection), screen aspect preview, settings editor writing `mcla.toml`,
  launch entry.
- **GameActivity**: runtime/data status, `SurfaceView`, Vulkan surface
  presentation probe, runtime launch attempt.

## Files added

- `android/app/src/main/java/com/mcla/android/{MainActivity,GameActivity,NativeBridge}.java`
- `android/app/src/main/cpp/{mcla_android_core,mcla_android_jni,android_vulkan}.*`, `CMakeLists.txt`
- `android/app/src/main/{AndroidManifest.xml,res/...}`
- `android/host_tests/test_core.cpp`
- `android/scripts/{build_apk.sh,run_host_tests.sh}`
- `android/toolchain/android-arm64.cmake`
- `android/port/{README.md,mcla_android_runtime_example.cpp}`
- `patches/rexglue-android-port.patch` (ReXGlue SDK Android patch)

## Verified in this environment

- Gradle build succeeds; APK is signed (v2) and passes `apksigner verify`,
  `aapt2 dump badging` (package `com.mcla.android`, minSdk 26, targetSdk 35).
- Both `libmcla_android.so` builds export all 9 JNI functions
  (`Java_com_mcla_android_NativeBridge_*`) and have `LOAD` alignment `0x4000`.
- Host core tests pass: game folder validation (good/wrong title/missing),
  aspect calculations (16:9, 43:18, 2400×1080, 3440×1440, 3840×1080, portrait,
  empty display) and TOML writing/injection rejection.
- `patches/rexglue-android-port.patch` applies cleanly (`git apply --check`) to
  the ReXGlue v0.10.0 source tree; Android-specific SDK sources pass NDK Clang
  syntax checks, as do `mcla_android_jni.cpp` (both with and without
  `MCLA_ANDROID_WITH_RUNTIME`) and `mcla_android_runtime_example.cpp`.
- The `MCLA_ANDROID_WITH_RUNTIME` Gradle path was exercised with a minimal
  arm64 stub library exporting `MclaAndroidRunGame`: the APK packaged
  `libmcla_android.so` (showing `U MclaAndroidRunGame`), the runtime stub and
  `libc++_shared.so`, and passed `apksigner verify`. The real SDK runtime was
  not linked.

## Not verified here

- No Android device/emulator was available: UI rendering, SAF picker and the
  Vulkan surface probe were not executed at runtime (compile/link/package
  checks only).
- The full game runtime was not compiled or run: no disc image is provided
  (`generated/default/` absent), ReXGlue SDK third-party submodules are not
  initialized, and the available CMake (3.22.1) is below the SDK's 3.25
  requirement. See `port/README.md` for remaining device-lifecycle and input
  integration work.
