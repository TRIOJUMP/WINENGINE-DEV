cmake_minimum_required(VERSION 3.21)

project(WinEngine VERSION 1.0.0 LANGUAGES CXX)

include(CTest)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(WINENGINE_ENABLE_SPINE "Enable the optional Spine animation integration" OFF)
option(WINENGINE_ENABLE_GGPO "Enable the GGPO rollback networking integration" ON)
option(WINENGINE_ENABLE_EOS "Enable the optional Epic Online Services integration" OFF)
option(WINENGINE_ENABLE_ESPEAK "Enable optional eSpeak NG synthetic TTS (auto-detected if present)" ON)
option(WINENGINE_ENABLE_PIPER "Enable optional Sherpa-ONNX (Piper / Kokoro) TTS (auto-detected if present)" ON)

set(WINENGINE_MINGW_ROOT "C:/msys64/ucrt64" CACHE PATH "MSYS2 UCRT64 prefix")
set(WINENGINE_THIRD_PARTY_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/third_party/install" CACHE PATH
    "Prefix containing WinEngine's locally built dependencies")
set(WINENGINE_EOS_SDK_ROOT "" CACHE PATH
    "Epic Online Services SDK directory containing Include, Lib, and Bin")
set(WINENGINE_GGPO_SOURCE_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sources/ggpo-7ddadef8546a7d99ff0b3530c6056bc8ee4b9c0a")
list(PREPEND CMAKE_PREFIX_PATH "${WINENGINE_THIRD_PARTY_PREFIX}" "${WINENGINE_MINGW_ROOT}")

find_library(WINENGINE_HARFBUZZ_LIBRARY
    NAMES harfbuzz
    PATHS "${WINENGINE_MINGW_ROOT}/lib"
    NO_DEFAULT_PATH
    REQUIRED)
set(HarfBuzz_LIBRARY "${WINENGINE_HARFBUZZ_LIBRARY}" CACHE FILEPATH
    "HarfBuzz library matching the MSYS2 SFML/FreeType runtime" FORCE)
find_file(WINENGINE_HARFBUZZ_RUNTIME
    NAMES libharfbuzz-0.dll
    PATHS "${WINENGINE_MINGW_ROOT}/bin"
    NO_DEFAULT_PATH
    REQUIRED)

if(WINENGINE_ENABLE_EOS)
    set(WINENGINE_EOS_IMPORT_LIBRARY
        "${WINENGINE_EOS_SDK_ROOT}/Lib/EOSSDK-Win64-Shipping.lib")
    foreach(required_path
            "${WINENGINE_EOS_SDK_ROOT}/Include/eos_sdk.h"
            "${WINENGINE_EOS_IMPORT_LIBRARY}"
            "${WINENGINE_EOS_SDK_ROOT}/Bin/EOSSDK-Win64-Shipping.dll")
        if(NOT EXISTS "${required_path}")
            message(FATAL_ERROR "Required EOS SDK file is missing: ${required_path}")
        endif()
    endforeach()
endif()

if(WINENGINE_ENABLE_GGPO)
    if(NOT EXISTS "${WINENGINE_GGPO_SOURCE_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "GGPO source is missing: ${WINENGINE_GGPO_SOURCE_DIR}")
    endif()
    set(BUILD_SHARED_LIBS OFF)
    add_subdirectory("${WINENGINE_GGPO_SOURCE_DIR}"
        "${CMAKE_BINARY_DIR}/third_party/ggpo" EXCLUDE_FROM_ALL)
endif()

set(SFML_STATIC_LIBRARIES ON)
set(TGUI_STATIC_LIBRARIES ON)

find_package(SFML 3 CONFIG REQUIRED COMPONENTS Graphics Audio Network)
find_package(SDL3 CONFIG REQUIRED)
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
find_package(OpenGL REQUIRED)
find_package(zstd CONFIG REQUIRED)
find_package(TGUI CONFIG REQUIRED)
set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sources/imgui-1.91.9b")
add_subdirectory(
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sources/imgui-sfml-3.0"
    "${CMAKE_CURRENT_BINARY_DIR}/third_party/imgui-sfml"
    EXCLUDE_FROM_ALL)
find_package(recastnavigation CONFIG REQUIRED)
set(Effekseer_DIR "${WINENGINE_THIRD_PARTY_PREFIX}/lib/cmake")
set(EffekseerRendererGL_DIR "${WINENGINE_THIRD_PARTY_PREFIX}/lib/cmake")
find_package(Effekseer CONFIG REQUIRED)
set(EffekseerRendererCommon_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/install/lib/cmake")
find_package(EffekseerRendererCommon CONFIG REQUIRED)
find_package(EffekseerRendererGL CONFIG REQUIRED)

find_library(WINENGINE_BOX2D_LIBRARY
    NAMES box2d.a libbox2d.a
    PATHS "${WINENGINE_THIRD_PARTY_PREFIX}/lib" "${WINENGINE_MINGW_ROOT}/lib"
    NO_DEFAULT_PATH
    REQUIRED)
find_library(WINENGINE_LUA_LIBRARY
    NAMES lua5.4.a liblua5.4.a
    PATHS "${WINENGINE_MINGW_ROOT}/lib"
    NO_DEFAULT_PATH
    REQUIRED)
find_library(WINENGINE_TMXLITE_LIBRARY
    NAMES tmxlite-s.a libtmxlite-s.a
    PATHS "${WINENGINE_MINGW_ROOT}/lib"
    NO_DEFAULT_PATH
    REQUIRED)
find_library(WINENGINE_PUGIXML_LIBRARY
    NAMES pugixml.a libpugixml.a
    PATHS "${WINENGINE_MINGW_ROOT}/lib"
    NO_DEFAULT_PATH
    REQUIRED)

# --- Video : FFmpeg (pacman -S mingw-w64-ucrt-x86_64-ffmpeg) ---
set(WINENGINE_FFMPEG_LIBRARIES)
foreach(component avformat avcodec swscale swresample avutil)
    find_library(WINENGINE_${component}_LIBRARY
        NAMES ${component}
        PATHS "${WINENGINE_MINGW_ROOT}/lib"
        NO_DEFAULT_PATH
        REQUIRED)
    list(APPEND WINENGINE_FFMPEG_LIBRARIES "${WINENGINE_${component}_LIBRARY}")
endforeach()

file(GLOB_RECURSE WINENGINE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
if(NOT WINENGINE_ENABLE_EOS)
    list(FILTER WINENGINE_SOURCES EXCLUDE REGEX "/EOSManager\\.cpp$")
endif()
if(NOT WINENGINE_ENABLE_GGPO)
    list(FILTER WINENGINE_SOURCES EXCLUDE REGEX "/GGPOIntegration\\.cpp$")
endif()

add_library(WinEngine STATIC ${WINENGINE_SOURCES})
add_library(WinEngine::WinEngine ALIAS WinEngine)

target_include_directories(WinEngine
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/win/Audio"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/simpleini"
        "${WINENGINE_THIRD_PARTY_PREFIX}/include"
        "${WINENGINE_MINGW_ROOT}/include"
        "${WINENGINE_MINGW_ROOT}/include/lua5.4"
        "${WINENGINE_THIRD_PARTY_PREFIX}/include/Effekseer"
        "${WINENGINE_THIRD_PARTY_PREFIX}/include/EffekseerRendererGL")

if(WINENGINE_ENABLE_EOS)
    target_include_directories(WinEngine PUBLIC "${WINENGINE_EOS_SDK_ROOT}/Include")
endif()

target_link_libraries(WinEngine
    PUBLIC
        SFML::Graphics
        SFML::Audio
        SFML::Network
        SDL3::SDL3-static
        TGUI::TGUI
        ImGui-SFML::ImGui-SFML
        OpenSSL::Crypto
        zstd::libzstd_static
        RecastNavigation::Recast
        RecastNavigation::Detour
        Effekseer
        EffekseerRendererGL
        "${WINENGINE_BOX2D_LIBRARY}"
        "${WINENGINE_LUA_LIBRARY}"
        "${WINENGINE_TMXLITE_LIBRARY}"
        "${WINENGINE_PUGIXML_LIBRARY}"
        ${WINENGINE_FFMPEG_LIBRARIES})

if(WINENGINE_ENABLE_GGPO)
    target_link_libraries(WinEngine PUBLIC GGPO)
endif()
if(WINENGINE_ENABLE_EOS)
    target_link_libraries(WinEngine PUBLIC "${WINENGINE_EOS_IMPORT_LIBRARY}")
endif()

if(WINENGINE_ENABLE_SPINE)
    target_compile_definitions(WinEngine PUBLIC WINENGINE_ENABLE_SPINE)
endif()

# --- VoiceSystem : detection automatique eSpeak NG (MSYS2 UCRT64) ---
if(WINENGINE_ENABLE_ESPEAK)
    find_path(WINENGINE_ESPEAK_INCLUDE_DIR
        NAMES espeak-ng/speak_lib.h
        PATHS "${WINENGINE_THIRD_PARTY_PREFIX}/include" "${WINENGINE_MINGW_ROOT}/include"
        NO_DEFAULT_PATH)
    find_library(WINENGINE_ESPEAK_LIBRARY
        NAMES espeak-ng libespeak-ng
        PATHS "${WINENGINE_THIRD_PARTY_PREFIX}/lib" "${WINENGINE_MINGW_ROOT}/lib"
        NO_DEFAULT_PATH)
    if(WINENGINE_ESPEAK_INCLUDE_DIR AND WINENGINE_ESPEAK_LIBRARY)
        message(STATUS "[VoiceSystem] eSpeak NG detecte : ${WINENGINE_ESPEAK_LIBRARY}")
        target_compile_definitions(WinEngine PUBLIC WINENGINE_WITH_ESPEAK)
        target_include_directories(WinEngine PUBLIC "${WINENGINE_ESPEAK_INCLUDE_DIR}")
        target_link_libraries(WinEngine PUBLIC "${WINENGINE_ESPEAK_LIBRARY}")
    else()
        message(STATUS "[VoiceSystem] eSpeak NG absent (repli Bleep actif).")
    endif()
endif()

# --- VoiceSystem : detection automatique Sherpa-ONNX (Piper + Kokoro) ---
if(WINENGINE_ENABLE_PIPER)
    set(WINENGINE_SHERPA_HEADER "${WINENGINE_THIRD_PARTY_PREFIX}/include/sherpa-onnx/c-api/c-api.h")
    set(WINENGINE_SHERPA_IMPORT_LIB "${WINENGINE_THIRD_PARTY_PREFIX}/lib/sherpa-onnx-c-api.lib")
    if(EXISTS "${WINENGINE_SHERPA_HEADER}" AND EXISTS "${WINENGINE_SHERPA_IMPORT_LIB}")
        message(STATUS "[VoiceSystem] Sherpa-ONNX detecte : ${WINENGINE_SHERPA_IMPORT_LIB}")
        target_compile_definitions(WinEngine PUBLIC WINENGINE_WITH_PIPER)
        target_include_directories(WinEngine PUBLIC "${WINENGINE_THIRD_PARTY_PREFIX}/include")
        target_link_libraries(WinEngine PUBLIC "${WINENGINE_SHERPA_IMPORT_LIB}")
    else()
        message(STATUS "[VoiceSystem] Sherpa-ONNX absent (repli actif).")
    endif()
endif()

if(MINGW)
    target_link_libraries(WinEngine PUBLIC winmm ole32 avrt)
endif()

set_target_properties(WinEngine PROPERTIES
    OUTPUT_NAME WinEngineCore
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

file(GLOB WINENGINE_DEPENDENCY_ARCHIVES CONFIGURE_DEPENDS
    "${WINENGINE_THIRD_PARTY_PREFIX}/lib/*.a")
list(APPEND WINENGINE_DEPENDENCY_ARCHIVES "${WINENGINE_PUGIXML_LIBRARY}")
if(WINENGINE_ENABLE_GGPO)
    list(APPEND WINENGINE_DEPENDENCY_ARCHIVES "$<TARGET_FILE:GGPO>")
endif()
set(WINENGINE_FULL_ARCHIVE "${CMAKE_BINARY_DIR}/lib/libWinEngine.a")

add_custom_command(
    OUTPUT "${WINENGINE_FULL_ARCHIVE}"
    COMMAND "${CMAKE_COMMAND}"
        "-DARCHIVER=${CMAKE_AR}"
        "-DOUTPUT_ARCHIVE=${WINENGINE_FULL_ARCHIVE}"
        "-DINPUT_ARCHIVES=$<TARGET_FILE:WinEngine>;${WINENGINE_DEPENDENCY_ARCHIVES}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/merge-static-archives.cmake"
    DEPENDS WinEngine ${WINENGINE_DEPENDENCY_ARCHIVES}
    VERBATIM)
add_custom_target(WinEngineFull ALL DEPENDS "${WINENGINE_FULL_ARCHIVE}")
if(WINENGINE_ENABLE_GGPO)
    add_dependencies(WinEngineFull GGPO)
endif()

install(FILES "${WINENGINE_FULL_ARCHIVE}" DESTINATION lib)
install(DIRECTORY "${WINENGINE_THIRD_PARTY_PREFIX}/include/" DESTINATION include)
set(WINENGINE_HEADER_INSTALL_EXCLUDES)
if(NOT WINENGINE_ENABLE_EOS)
    list(APPEND WINENGINE_HEADER_INSTALL_EXCLUDES PATTERN "EOSManager.hpp" EXCLUDE)
endif()
if(NOT WINENGINE_ENABLE_GGPO)
    list(APPEND WINENGINE_HEADER_INSTALL_EXCLUDES PATTERN "GGPOIntegration.hpp" EXCLUDE)
endif()
install(DIRECTORY include/win DESTINATION include
    ${WINENGINE_HEADER_INSTALL_EXCLUDES})
if(WINENGINE_ENABLE_GGPO)
    install(DIRECTORY "${WINENGINE_GGPO_SOURCE_DIR}/src/include/" DESTINATION include)
endif()
install(FILES third_party/simpleini/SimpleIni.h DESTINATION include)

add_subdirectory(WinTools)