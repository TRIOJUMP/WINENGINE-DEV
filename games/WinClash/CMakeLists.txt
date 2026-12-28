cmake_minimum_required(VERSION 3.21)

project(WinClash VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Standalone build against ../../WinEngine OR included via add_subdirectory
if(NOT TARGET WinEngine::WinEngine)
    set(WINENGINE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../WinEngine" CACHE PATH
        "Path to the WinEngine repository root")
    if(NOT EXISTS "${WINENGINE_SOURCE_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "WinEngine not found at: ${WINENGINE_SOURCE_DIR}")
    endif()
    add_subdirectory("${WINENGINE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/WinEngine")
endif()

add_executable(WinClash
    src/main.cpp
    src/game/FighterRoster.cpp
    src/game/FighterAI.cpp
    src/game/FighterRenderer.cpp
    src/game/WinToolsBridge.cpp
    src/game/ArenaStage.cpp
    src/game/FightScene.cpp
)

target_include_directories(WinClash PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(WinClash PRIVATE WinEngine::WinEngine)

# Copy WinTools-compatible assets beside the executable
add_custom_command(TARGET WinClash POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:WinClash>/assets"
    COMMENT "Copying WinClash assets (WinTools JSON documents)..."
)
