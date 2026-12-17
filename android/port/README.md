# Android port notes: ReXGlue SDK v0.10.0 gaps and integration path

This directory documents the Android integration work for the fork. The
default APK build (`MCLA_ANDROID_WITH_RUNTIME=OFF`) still builds and runs
without generated game code or an Android build of ReXGlue, but the SDK gaps
found in v0.10.0 are now patched and the fork has a build target and entry
point for the full runtime.

No game code, assets or keys are in the repository; `generated/default/` is
only produced locally from the user's own ISO and is git-ignored.

## What the fork repository already provides

- `scripts/extract_game.py`: XDVDFS extractor and XEX2 title-ID check
  (`default.xex`, title `545407F8`). Ported to native C++ in
  `app/src/main/cpp/mcla_android_core.cpp`.
- `scripts/make_pc.ps1`, `docs/building.md`: host (Windows/Linux) build of
  ReXGlue v0.10.0 (`f5337cdc947ff6d4c4196737e2c807a48f2a1fc2`), extraction,
  `rexglue codegen mcla_manifest.toml` and the patched fork sources.
- `src/aspect_ratio.cpp` (`MclaApplyAspectRatio`): 720p-derived guest width
  (1280..4095), 16:9/43:18 selection, HUD correction 1280/width. Ported to
  `ComputeAspect()` for phone displays.
- `docs/settings.md` + `mcla_manifest.toml` config: the `mcla.toml` keys the
  Android settings screen writes.
- `patches/rexglue-android-port.patch`: the Android SDK patch described below.
- `CMakeLists.txt` (Android branch): builds `mcla_android_runtime`
  (`libmcla_android_runtime.so`) from the fork sources plus
  `android/port/mcla_android_runtime_example.cpp`.
- `android/port/mcla_android_runtime_example.cpp`: implements
  `MclaAndroidRunGame(ANativeWindow*, game_dir, config_path)` with game-data
  validation, path environment setup and `rex::ui::AndroidRunWindowedApp`.
- `android/app/src/main/cpp/CMakeLists.txt`: links the runtime into
  `libmcla_android.so` and stages runtime shared libraries for APK packaging.

## What ReXGlue SDK v0.10.0 already had for Android

- `include/rex/platform.h`: `REX_PLATFORM_ANDROID` when `__ANDROID__`, also
  sets `REX_PLATFORM_LINUX`.
- `src/core/memory_posix.cpp`, `src/core/mapped_memory_posix.cpp`,
  `src/core/threading_posix.cpp`: Android branches for page mapping, memory
  protection and thread affinity/priority.
- `include/rex/platform/dynlib.h`, `include/rex/filesystem.h`,
  `include/rex/system.h`, `include/rex/memory/*`: Android path/so handling.
- `include/rex/ui/surface.h`: `kTypeIndex_AndroidNativeWindow` /
  `kTypeFlag_AndroidNativeWindow`.
- `src/ui/vulkan/vulkan_presenter.cpp`: `VK_USE_PLATFORM_ANDROID_KHR`,
  `vkCreateAndroidSurfaceKHR`, R8G8B8A8 swapchain preference.
- `include/rex/ui/windowed_app.h`: `XE_UI_WINDOWED_APPS_IN_LIBRARY` and
  `WindowedApp::GetCreator("mcla")` registration path for app-in-a-library
  (`REX_DEFINE_APP` in the project's `src/main.cpp`).

## What `patches/rexglue-android-port.patch` adds

Apply from the ReXGlue SDK source root:

```bash
git apply /path/to/mcla-recomp/patches/rexglue-android-port.patch
```

The patch addresses the audited gaps:

1. **Android surface type.** Adds `include/rex/ui/surface_android.h` and
   `src/ui/surface_android.cpp` (`AndroidNativeWindowSurface : Surface`,
   `GetType() == kTypeIndex_AndroidNativeWindow`) plus a global
   `Set/GetAndroidNativeWindow` handoff for a host-owned `ANativeWindow*`.
2. **UI CMake.** `src/ui/CMakeLists.txt` selects `surface_android.cpp` on
   Android, links `android` and `log` instead of requiring X11/Wayland
   pkg-config; `src/core/CMakeLists.txt` links `android`, `log`, `dl`; top-level
   `CMakeLists.txt` detects `android-arm64`/`android-x86_64` and excludes the
   desktop x86-64 `-mcmodel=large` / `--no-relax` flags on Android.
3. **SDL window path.** `src/ui/window_sdl.cpp` uses the supplied
   `ANativeWindow*` (or SDL's `SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER`) without
   requiring an SDL-created desktop window, returns it as the native handle,
   creates `AndroidNativeWindowSurface`, and queues paints through the UI
   pending-function queue. `SDLWindowedAppContext` tolerates unavailable SDL
   video on Android with a 1 ms polling loop and guards SDL event calls.
4. **Android entry point.** `src/ui/windowed_app_main_sdl.cpp` exports
   `rex::ui::AndroidRunWindowedApp(ANativeWindow*, app_identifier, argc, argv)`
   (declared in `include/rex/ui/android_entrypoint.h`), which binds the
   ANativeWindow, looks up the app via `WindowedApp::GetCreator` (because
   Android uses `XE_UI_WINDOWED_APPS_IN_LIBRARY`) and runs the normal
   `RunWindowedApp` lifecycle. `ReXApp::OnClosing` stops the UI loop on Android
   instead of hard-exiting the app process.
5. **SDK CMake platform detection.** Covered by the top-level `ANDROID` branch
   above; `android/toolchain/android-arm64.cmake` is provided for the cross
   build.
6. **Fork-side desktop assumptions.** `src/crash_trace.cpp`,
   `src/shader_storage_files.cpp`, `src/fma_fast.cpp`, `src/pc_triggers.cpp`,
   `src/shader_prepare.cpp`, `src/mcla_app.cpp` guard Windows headers and APIs
   with `#ifdef _WIN32`; the Android build compiles the non-Windows paths and
   `mcla_app.cpp` forces the Vulkan backend path without Direct3D 12.
7. **Paths, logging and plugins.** `src/ui/rex_app.cpp` reads
   `REX_ANDROID_CONFIG_PATH` when set and places logs under
   `user_dir/logs` on Android; `src/system/gpu_plugin_loader.cpp` tries the
   plugin soname through the Android dynamic linker before a filesystem path;
   `src/core/filesystem_posix.cpp` adds Android user-folder defaults and
   content-URI helper stubs; `src/core/system_posix.cpp` provides
   `GetAndroidApiLevel` and no-op browser/file-explorer hooks.

These changes are source-level integration work; they have not yet been built
together with all SDK third-party submodules or run on a device (see limits
below).

## Build order for a full runtime APK

1. Initialize the ReXGlue SDK submodules and apply the patch:
   `git -C thirdparty/rexglue-sdk submodule update --init --recursive` and
   `git -C thirdparty/rexglue-sdk apply ../.../patches/rexglue-android-port.patch`.
2. On an x86-64 Linux build host, build the `rexglue` CLI from the patched
   ReXGlue v0.10.0 SDK (host tool, not the game).
3. Extract the user's own disc image:
   `python3 scripts/extract_game.py /path/to/your.iso` -> `game/` (13 files,
   ~7 GB; must have title ID `545407F8`).
4. Generate recompiled C++:
   `third_party/rexglue-sdk/out/install/linux-amd64/bin/rexglue codegen mcla_manifest.toml`
   -> `generated/default/` (about 29k functions; never committed).
5. Build the Android runtime (`libmcla_android_runtime.so`). Use CMake 3.25+
   with the NDK toolchain, because the SDK requires CMake 3.25:

   ```bash
   cmake -S . -B out/build/android-arm64 \
     -DCMAKE_TOOLCHAIN_FILE=android/toolchain/android-arm64.cmake \
     -DREXSDK_DIR=thirdparty/rexglue-sdk \
     -DREXGLUE_ENABLE_TRACY=OFF
   cmake --build out/build/android-arm64 --target mcla_android_runtime -j
   ```

   This produces `libmcla_android_runtime.so`, `librexruntime.so` and
   `librexgpu-xenos.so`. Alternatively let the Gradle app CMake add the root
   project as a subdirectory when CMake 3.25+ is installed and selected with
   `-Pmcla.android.cmakeVersion`.

6. Build and package the APK with the runtime enabled. Either point Gradle at
   the SDK source (requires CMake 3.25+ for the SDK):

   ```bash
   cd android
   ./gradlew :app:assembleDebug \
     -Pmcla.android.withRuntime=true \
     -Pmcla.android.rexsdkDir=/absolute/path/to/rexglue-sdk \
     -Pmcla.android.cmakeVersion=3.25.0
   ```

   or point Gradle at the standalone runtime library built in step 5:

   ```bash
   ./gradlew :app:assembleDebug \
     -Pmcla.android.withRuntime=true \
     -Pmcla.android.runtimeLib=/absolute/path/out/build/android-arm64/libmcla_android_runtime.so
   ```

   Use `-Pmcla.android.abis=arm64-v8a,x86_64` if per-ABI prebuilt libraries
   are available; the single `runtimeLib` path defaults to `arm64-v8a` only.

   `install` and release variants may use `assembleRelease`; see
   `android/README.md` for the install command.

7. Copy `game/` to the device app folder (for example via
   `adb push game /sdcard/Android/data/com.mcla.android/files/game`) and start
   the app; "保存设置并进入游戏运行时" writes `mcla.toml` and calls
   `MclaAndroidRunGame`. Watch `adb logcat -s MclaAndroid MclaAndroidRuntime`.

## Remaining limitations

- **Not built or run in this environment:** the SDK's third-party submodules
  (FFmpeg, SDL3, glslang, SPIRV-Tools, ...) are not initialized, the system
  CMake is 3.22.1 (below the SDK's 3.25 floor), and no disc image or Android
  device/emulator is available. The full runtime path above is therefore
  source-integrated and syntax-checked, not device-verified.
- **Game data:** the repository intentionally contains no game code, assets or
  keys; `generated/default/` must be produced locally from the user's ISO.
- **Runtime libraries in the APK:** in addition to
  `libmcla_android_runtime.so`, the APK needs `librexruntime.so`,
  `librexgpu-xenos.so` (and the NDK STL library). The integrated CMake path
  stages them next to `libmcla_android.so`; when using a prebuilt runtime, keep
  the three SDK libraries in the same directory or pass
  `-Pmcla.android.runtimeExtraLibs="lib1.so;lib2.so"`.
- **Lifecycle/input:** `GameActivity` passes the `SurfaceView`'s
  `ANativeWindow` to a background JNI thread. Pause/resume, surface
  destruction, orientation/configuration changes, back-button shutdown and
  SDLActivity input integration are not wired yet; if SDL video cannot
  initialize, the runtime uses the polling path and device input/gamepad/audio
  behavior still needs device testing.
- **GPU plugin/backend:** the xenos plugin must be present as
  `librexgpu-xenos.so` in the APK's native library directory; the Android
  settings force `mcla_gpu_backend = "vulkan"` and HDR off. Vulkan
  presentation through the Android surface still needs a device run.
