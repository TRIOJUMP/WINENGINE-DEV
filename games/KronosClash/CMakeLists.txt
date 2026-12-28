cmake_minimum_required(VERSION 3.21)

project(KronosClash VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(WINENGINE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../WinEngine"
    CACHE PATH "Path to the WinEngine source directory")
set(WINENGINE_MINGW_ROOT "C:/msys64/ucrt64"
    CACHE PATH "MSYS2 UCRT64 prefix")

if(NOT EXISTS "${WINENGINE_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "WinEngine introuvable dans : ${WINENGINE_SOURCE_DIR}")
endif()

option(KRONOS_BUILD_WINTOOLS "Build WinTools target when configuring WinEngine" OFF)

# Integre WinEngine tel quel (sans modifier WinEngine ni WinTools)
add_subdirectory("${WINENGINE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/WinEngine" EXCLUDE_FROM_ALL)

set(KRONOS_SOURCES
    src/main.cpp
    src/FontLoader.cpp
    src/ProceduralAudio.cpp
    src/Roster.cpp
    src/Projectile.cpp
    src/FighterRenderer.cpp
    src/StageRenderer.cpp
    src/FighterAI.cpp
    src/FightHUD.cpp
    src/MenuScene.cpp
    src/FightScene.cpp
)

add_executable(KronosClash ${KRONOS_SOURCES})

target_include_directories(KronosClash
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(KronosClash
    PRIVATE
        WinEngine::WinEngine
)

if(WIN32)
    target_compile_definitions(KronosClash PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# Sortie propre dans build/bin
set_target_properties(KronosClash PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# Copie d'eventuels assets locaux s'ils existent
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets")
    add_custom_command(TARGET KronosClash POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets"
            "$<TARGET_FILE_DIR:KronosClash>/assets"
        VERBATIM
    )
endif()
