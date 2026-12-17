# Android port notes: ReXGlue SDK v0.10.0 gaps and integration path

This directory documents the remaining work to link the real recompiled game
into `libmcla_android.so`. Everything in `android/app` builds and runs without
these steps, but the game runtime itself is `MCLA_ANDROID_WITH_RUNTIME=OFF`
until the generated code (which needs the user's own Xbox 360 disc image) and
an Android build of ReXGlue exist.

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

No game code, assets or keys are in the repository; `generated/default/` is
only produced locally from the user's ISO and is git-ignored.

## What ReXGlue SDK v0.10.0 already has for Android

Checked in the v0.10.0 source archive:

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

## What is missing / Windows-only in v0.10.0 (to patch before the full build)

1. **Missing Android surface type.** `src/ui/vulkan/vulkan_presenter.cpp:36`
   includes `<rex/ui/surface_android.h>` when `REX_PLATFORM_ANDROID`, but the
   header/source does not exist in v0.10.0 (only `surface_gnulinux.h`,
   `surface_mac.h`, `surface_win.h`). Add `surface_android.h/.cpp` with an
   `AndroidNativeWindowSurface : Surface` holding `ANativeWindow*` and
   `GetType() == kTypeIndex_AndroidNativeWindow`.
2. **UI CMake still chooses desktop Linux.** `src/ui/CMakeLists.txt` picks
   `surface_gnulinux.cpp` for every non-WIN32/non-APPLE target and requires
   `x11-xcb` and `wayland-client` via pkg-config for `UNIX AND NOT APPLE`
   (Android has neither). Split out an `ANDROID` branch, link `android`, `log`,
   `vulkan`, and build SDL3 with its Android backend.
3. **SDL window code is X11/Wayland only.** `src/ui/window_sdl.cpp` includes
   `<X11/Xlib-xcb.h>` and `surface_gnulinux.h` on non-WIN32/non-APPLE builds.
   Add an Android path that creates the surface from the Java `Surface`'s
   `ANativeWindow*` (JNI `ANativeWindow_fromSurface` or SDL3 Android
   `SDL_PROP_ANDROID_WINDOW` / `SDL_CreateWindowFrom`).
4. **No Android app entry point.** `src/ui/windowed_app_main_sdl.cpp` is a
   desktop `main(argc, argv)` using `SDLWindowedAppContext`. Android needs an
   exported `Java_..._nativeRunGame(JNIEnv*, jclass, jobject surface, ...)` or
   `android_main` with `android_native_app_glue`, init cvars with
   `rex::cvar::Init` / `ApplyEnvironment`, then run
   `WindowedApp::GetCreator("mcla")(context)` lifecycle. `app/src/main/cpp`
   already provides the JNI hook `MclaAndroidRunGame(ANativeWindow*,
   const char*, const char*)` and sets up Surface -> ANativeWindow.
5. **CMake platform detection.** Top-level `CMakeLists.txt` classifies Android
   as `linux-arm64`; add an Android branch (`REX_PLATFORM=android-arm64`,
   no X11/Wayland, NDK toolchain). `android/toolchain/android-arm64.cmake` is
   provided for the cross build.
6. **Fork-side desktop assumptions.** Several fork files include Windows or
   desktop-only headers unconditionally or on non-PS5 paths:
   - `src/crash_trace.cpp` includes `<windows.h>` unconditionally.
   - `src/shader_storage_files.cpp` includes `<windows.h>`/`<dxgi1_4.h>` on
     non-PS5 paths.
   - `src/fma_fast.cpp` is x86 (`<emmintrin.h>`, `<windows.h>`), empty on other
     architectures only if compiled; exclude on Android.
   - `src/pc_triggers.cpp` uses `pc_triggers.h` DualSense/HID paths; guard or
     stub for Android (SDL3 Android gamepad vibration can replace it).
   - `src/mcla_app.cpp` has Windows-only DLL exports (`NvOptimusEnablement`,
     `AmdPowerXpressRequestHighPerformance`), `CommandLineToArgvW` restart
     helper, message boxes, dxgi/psapi/advapi32 links, and Direct3D 12 backend
     selection. Guard with `#if REX_PLATFORM_WIN32`; force
     `mcla_gpu_backend="vulkan"` on Android (the Android settings screen
     already writes this).
   - FSR/FidelityFX runtime, NVIDIA Reflex, AMD Anti-Lag, HDR Windows paths
     and Direct3D 12 are desktop-only; disable in the Android build.
7. **Paths and permissions.** Android app storage is
   `/data/user/0/com.mcla.android/files` (internal) and
   `/storage/emulated/0/Android/data/com.mcla.android/files` (shared app
   dir). Pass the game directory and `mcla.toml` path from the Activity (as
   `MclaAndroidRunGame` does) and configure the SDK path config
   (`OnConfigurePaths`) accordingly; saves/shader storage go under app files.

## Build order for a full runtime APK

1. On an x86-64 Linux build host, build the `rexglue` CLI from the patched
   ReXGlue v0.10.0 SDK (host tool, not the game).
2. Extract the user's own disc image:
   `python3 scripts/extract_game.py /path/to/your.iso` -> `game/` (13 files,
   ~7 GB; must have title ID `545407F8`).
3. Generate recompiled C++:
   `third_party/rexglue-sdk/out/install/linux-amd64/bin/rexglue codegen mcla_manifest.toml`
   -> `generated/default/` (about 29k functions; never committed).
4. Patch SDK as listed above, cross-compile SDK with
   `-DCMAKE_TOOLCHAIN_FILE=android/toolchain/android-arm64.cmake`.
5. Build the recompiled objects and fork sources for arm64-v8a from the same
   SDK/generated tree (`generated/rexglue.cmake`, with `REXSDK_DIR` pointing at
   the Android SDK build). Provide `MclaAndroidRunGame` (see
   `mcla_android_runtime_example.cpp`) and link `rex::runtime` into
   `libmcla_android.so` with `-DMCLA_ANDROID_WITH_RUNTIME=ON`.
6. Copy `game/` to the device app folder (for example via
   `adb push game /sdcard/Android/data/com.mcla.android/files/game`) and start
   the app; "保存设置并进入游戏运行时" writes `mcla.toml` and calls
   `MclaAndroidRunGame`.

This full path cannot be verified in this environment: no Xbox 360 disc image
is provided (game content is user-supplied and must not be downloaded), and
the SDK's third-party submodules (FFmpeg, SDL3, glslang, SPIRV-Tools, ...) plus
the full Android SDK port are a large separate build. All gaps above are
reported from source inspection of the v0.10.0 archive.
