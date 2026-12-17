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

## What is not included

The repository contains **no game code, assets or keys**. The recompiled game
(`generated/default/`, ~29k functions) can only be generated locally with
ReXGlue codegen from the user's own legally obtained Xbox 360 disc image, and
the ReXGlue v0.10.0 SDK lacks a complete Android window/entry-point path
(`surface_android.h` missing, CMake/SDL window code X11/Wayland-only). See
[`port/README.md`](port/README.md) for the audited gap list and exact build
order. Until that is done, the APK reports `MCLA_ANDROID_WITH_RUNTIME=OFF` and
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

## Verified in this environment

- Gradle build succeeds; APK is signed (v2) and passes `apksigner verify`,
  `aapt2 dump badging` (package `com.mcla.android`, minSdk 26, targetSdk 35).
- Both `libmcla_android.so` builds export all 9 JNI functions
  (`Java_com_mcla_android_NativeBridge_*`) and have `LOAD` alignment `0x4000`.
- Host core tests pass: game folder validation (good/wrong title/missing),
  aspect calculations (16:9, 43:18, 2400×1080, 3440×1440, 3840×1080, portrait,
  empty display) and TOML writing/injection rejection.

## Not verified here

- No Android device/emulator was available: UI rendering, SAF picker and the
  Vulkan surface probe were not executed at runtime (compile/link/package
  checks only).
- The full game runtime cannot be built: no disc image is provided and the
  ReXGlue Android port gaps in `port/README.md` remain.
