cmake_minimum_required(VERSION 3.22.1)
project(mcla_android LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(MCLA_ANDROID_WITH_RUNTIME "Link the generated ReXGlue runtime" OFF)

add_library(mcla_android SHARED
    mcla_android_jni.cpp
    mcla_android_core.cpp
    android_vulkan.cpp
)

target_compile_options(mcla_android PRIVATE -Wall -Wextra -Wpedantic)
target_link_options(mcla_android PRIVATE "-Wl,-z,max-page-size=16384")
target_compile_definitions(mcla_android PRIVATE
    $<$<BOOL:${MCLA_ANDROID_WITH_RUNTIME}>:MCLA_ANDROID_WITH_RUNTIME=1>)

find_library(log-lib log)
find_library(android-lib android)
find_library(vulkan-lib vulkan)

target_link_libraries(mcla_android
    ${log-lib}
    ${android-lib}
    ${vulkan-lib}
)

if(MCLA_ANDROID_WITH_RUNTIME)
    # Integration hook for a build that has generated/default (requiring the
    # user's disc image) and a ReXGlue SDK cross-compiled for Android:
    # supply an MclaAndroidRunGame() implementation and link rex::runtime here.
    if(NOT DEFINED REXGLUE_ANDROID_RUNTIME_LIB AND NOT DEFINED REXSDK_DIR)
        message(FATAL_ERROR
            "MCLA_ANDROID_WITH_RUNTIME=ON needs REXSDK_DIR or REXGLUE_ANDROID_RUNTIME_LIB "
            "and generated/default/ from rexglue codegen; see android/README.md")
    endif()
endif()
