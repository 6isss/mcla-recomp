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

target_link_libraries(mcla_android PRIVATE
    ${log-lib}
    ${android-lib}
    ${vulkan-lib}
)

if(MCLA_ANDROID_WITH_RUNTIME)
    get_filename_component(MCLA_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)

    if(DEFINED REXSDK_DIR AND NOT REXSDK_DIR STREQUAL "")
        if(CMAKE_VERSION VERSION_LESS 3.25)
            message(FATAL_ERROR
                "MCLA_ANDROID_WITH_RUNTIME with REXSDK_DIR needs CMake 3.25+ for the "
                "ReXGlue SDK (found ${CMAKE_VERSION}); set -Pmcla.android.cmakeVersion or "
                "use REXGLUE_ANDROID_RUNTIME_LIB with a prebuilt runtime")
        endif()
        if(NOT EXISTS "${MCLA_REPO_ROOT}/generated/default/sources.cmake")
            message(FATAL_ERROR
                "generated/default/sources.cmake is missing. Run rexglue codegen with your "
                "own disc image first; see android/port/README.md")
        endif()
        add_subdirectory("${MCLA_REPO_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/mcla-runtime")
        target_link_libraries(mcla_android PRIVATE mcla_android_runtime)

        set(_mcla_stage_libs mcla_android_runtime)
        if(TARGET rexruntime)
            list(APPEND _mcla_stage_libs rexruntime)
        endif()
        if(TARGET rexgpu-xenos)
            list(APPEND _mcla_stage_libs rexgpu-xenos)
        endif()
        foreach(_mcla_lib IN LISTS _mcla_stage_libs)
            add_custom_command(TARGET mcla_android POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "$<TARGET_FILE:${_mcla_lib}>"
                    "$<TARGET_FILE_DIR:mcla_android>"
                VERBATIM)
        endforeach()
    elseif(DEFINED REXGLUE_ANDROID_RUNTIME_LIB AND NOT REXGLUE_ANDROID_RUNTIME_LIB STREQUAL "")
        get_filename_component(_mcla_runtime_lib "${REXGLUE_ANDROID_RUNTIME_LIB}" ABSOLUTE)
        if(NOT EXISTS "${_mcla_runtime_lib}")
            message(FATAL_ERROR "REXGLUE_ANDROID_RUNTIME_LIB not found: ${_mcla_runtime_lib}")
        endif()
        add_library(mcla_android_runtime SHARED IMPORTED GLOBAL)
        set_target_properties(mcla_android_runtime PROPERTIES
            IMPORTED_LOCATION "${_mcla_runtime_lib}")
        target_link_libraries(mcla_android PRIVATE mcla_android_runtime)

        get_filename_component(_mcla_runtime_dir "${_mcla_runtime_lib}" DIRECTORY)
        set(_mcla_stage_libs "${_mcla_runtime_lib}")
        if(DEFINED REXGLUE_ANDROID_RUNTIME_EXTRA_LIBS)
            foreach(_mcla_extra IN LISTS REXGLUE_ANDROID_RUNTIME_EXTRA_LIBS)
                get_filename_component(_mcla_extra_abs "${_mcla_extra}" ABSOLUTE)
                list(APPEND _mcla_stage_libs "${_mcla_extra_abs}")
            endforeach()
        endif()
        foreach(_mcla_dep librexruntime.so librexgpu-xenos.so)
            if(EXISTS "${_mcla_runtime_dir}/${_mcla_dep}")
                list(APPEND _mcla_stage_libs "${_mcla_runtime_dir}/${_mcla_dep}")
            endif()
        endforeach()
        add_custom_command(TARGET mcla_android POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${_mcla_stage_libs}
                "$<TARGET_FILE_DIR:mcla_android>"
            VERBATIM)
    else()
        message(FATAL_ERROR
            "MCLA_ANDROID_WITH_RUNTIME=ON needs REXSDK_DIR or REXGLUE_ANDROID_RUNTIME_LIB "
            "and generated/default/ from rexglue codegen; see android/README.md")
    endif()
endif()
