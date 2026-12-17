# CMake toolchain for cross-compiling ReXGlue / the port for Android arm64-v8a.
# Usage (after setting ANDROID_NDK_HOME):
#   cmake -B out/build/android-arm64 \
#         -DCMAKE_TOOLCHAIN_FILE=android/toolchain/android-arm64.cmake \
#         -DREXGLUE_USE_VULKAN=ON -DREXGLUE_USE_D3D12=OFF \
#         -DREXGLUE_ENABLE_TRACY=OFF

if(NOT DEFINED ANDROID_NDK_HOME)
    if(DEFINED ENV{ANDROID_NDK_HOME})
        set(ANDROID_NDK_HOME "$ENV{ANDROID_NDK_HOME}")
    elseif(DEFINED ENV{ANDROID_NDK_ROOT})
        set(ANDROID_NDK_HOME "$ENV{ANDROID_NDK_ROOT}")
    else()
        message(FATAL_ERROR "Set ANDROID_NDK_HOME to an NDK r27+ install (path containing toolchains/llvm)")
    endif()
endif()

set(CMAKE_SYSTEM_NAME Android)
set(CMAKE_SYSTEM_VERSION 26)
set(CMAKE_ANDROID_ARCH_ABI arm64-v8a)
set(CMAKE_ANDROID_NDK "${ANDROID_NDK_HOME}")
set(CMAKE_ANDROID_STL_TYPE c++_shared)

set(CMAKE_C_COMPILER
    "${ANDROID_NDK_HOME}/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android26-clang")
set(CMAKE_CXX_COMPILER
    "${ANDROID_NDK_HOME}/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android26-clang++")

set(CMAKE_FIND_ROOT_PATH "${ANDROID_NDK_HOME}/toolchains/llvm/prebuilt/linux-x86_64/sysroot")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# 16 KB page-size compatible shared libraries (Android 15+).
set(CMAKE_EXE_LINKER_FLAGS_INIT "-Wl,-z,max-page-size=16384")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-Wl,-z,max-page-size=16384")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "-Wl,-z,max-page-size=16384")
