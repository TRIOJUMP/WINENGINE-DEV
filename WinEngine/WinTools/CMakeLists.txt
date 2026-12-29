add_executable(WinTools
    WinToolsMain.cpp
    editors/AnimEditor.cpp
    editors/AudioConnector.cpp
    editors/ParticleConnector.cpp
    editors/EntityWorkspace.cpp
    editors/FightingCharacterWorkspace.cpp
    editors/TiledMapWorkspace.cpp
    FrameExporter.cpp)
target_link_libraries(WinTools PRIVATE WinEngine)
target_link_libraries(WinTools PRIVATE
    "${WINENGINE_TMXLITE_LIBRARY}"
    "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libzstd.a"
    "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libz.a")
if(WIN32)
    target_link_libraries(WinTools PRIVATE comdlg32)
    add_executable(WinEngineGamepadTester
        tests/InputManagerGamepadTester.cpp)
    target_link_libraries(WinEngineGamepadTester PRIVATE WinEngine)
endif()
set_target_properties(WinTools PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

if(BUILD_TESTING)
    add_executable(WinToolsAssetTests
        tests/WinToolsAssetTests.cpp
        editors/AnimEditor.cpp
        editors/TiledMapWorkspace.cpp
        FrameExporter.cpp)
    target_link_libraries(WinToolsAssetTests PRIVATE WinEngine)
    target_link_libraries(WinToolsAssetTests PRIVATE
        "${WINENGINE_TMXLITE_LIBRARY}"
        "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libzstd.a"
        "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libz.a")
    add_test(NAME WinToolsAssetTests COMMAND WinToolsAssetTests)

    add_executable(WinEngineIntegrationTests
        tests/WinEngineIntegrationTests.cpp)
    target_link_libraries(WinEngineIntegrationTests PRIVATE WinEngine)
    target_link_libraries(WinEngineIntegrationTests PRIVATE
        "${WINENGINE_TMXLITE_LIBRARY}"
        "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libzstd.a"
        "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libz.a")
    add_test(NAME WinEngineIntegrationTests COMMAND WinEngineIntegrationTests)

    if(WINENGINE_ENABLE_GGPO)
        add_executable(GGPOHarness
            tests/GGPOHarness.cpp)
        target_link_libraries(GGPOHarness PRIVATE WinEngine)
        if(WIN32)
            target_link_libraries(GGPOHarness PRIVATE ws2_32)
        endif()
        add_test(NAME GGPOHarness COMMAND GGPOHarness)
        set_tests_properties(GGPOHarness PROPERTIES
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            TIMEOUT 30)
    endif()
endif()
