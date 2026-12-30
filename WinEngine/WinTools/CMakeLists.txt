if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/WinToolsMain.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/AnimEditor.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/AudioConnector.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/ParticleConnector.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/EntityWorkspace.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/FightingCharacterWorkspace.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/TiledMapWorkspace.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/DataStudioWorkspace.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/FrameExporter.cpp")
    add_executable(WinTools
        WinToolsMain.cpp
        editors/AnimEditor.cpp
        editors/AudioConnector.cpp
        editors/ParticleConnector.cpp
        editors/EntityWorkspace.cpp
        editors/FightingCharacterWorkspace.cpp
        editors/TiledMapWorkspace.cpp
        editors/DataStudioWorkspace.cpp
        FrameExporter.cpp)
    target_link_libraries(WinTools PRIVATE WinEngine)
    target_link_libraries(WinTools PRIVATE
        "${WINENGINE_TMXLITE_LIBRARY}"
        "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libzstd.a"
        "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libz.a")
    if(WIN32)
        target_link_libraries(WinTools PRIVATE comdlg32 shell32)
    endif()
    set_target_properties(WinTools PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
else()
    message(WARNING "WinTools : certains fichiers sources .cpp manquent, cible WinTools ignoree.")
endif()

if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/InputManagerGamepadTester.cpp")
    add_executable(WinEngineGamepadTester
        tests/InputManagerGamepadTester.cpp)
    target_link_libraries(WinEngineGamepadTester PRIVATE WinEngine)
endif()

if(BUILD_TESTING)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/WinToolsViewportTests.cpp"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/AnimEditor.cpp"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/TiledMapWorkspace.cpp"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/FrameExporter.cpp")
        add_executable(WinToolsViewportTests
            tests/WinToolsViewportTests.cpp
            editors/AnimEditor.cpp
            editors/TiledMapWorkspace.cpp
            FrameExporter.cpp)
        target_link_libraries(WinToolsViewportTests PRIVATE WinEngine)
        target_link_libraries(WinToolsViewportTests PRIVATE
            "${WINENGINE_TMXLITE_LIBRARY}"
            "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libzstd.a"
            "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libz.a")
        add_test(NAME WinToolsViewportTests COMMAND WinToolsViewportTests)
    endif()

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/WinToolsAssetTests.cpp"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/AnimEditor.cpp"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/TiledMapWorkspace.cpp"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/FrameExporter.cpp")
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
    endif()

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/EntityColliderTests.cpp"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/EntityWorkspace.cpp"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/AudioConnector.cpp"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/ParticleConnector.cpp")
        add_executable(WinToolsEntityColliderTests
            tests/EntityColliderTests.cpp
            editors/EntityWorkspace.cpp
            editors/AudioConnector.cpp
            editors/ParticleConnector.cpp)
        target_link_libraries(WinToolsEntityColliderTests PRIVATE WinEngine)
        add_test(NAME WinToolsEntityColliderTests COMMAND WinToolsEntityColliderTests)
    endif()

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/WinEngineIntegrationTests.cpp")
        add_executable(WinEngineIntegrationTests
            tests/WinEngineIntegrationTests.cpp)
        target_link_libraries(WinEngineIntegrationTests PRIVATE WinEngine)
        target_link_libraries(WinEngineIntegrationTests PRIVATE
            "${WINENGINE_TMXLITE_LIBRARY}"
            "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libzstd.a"
            "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libz.a")
        add_test(NAME WinEngineIntegrationTests COMMAND WinEngineIntegrationTests)
    endif()

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/VideoSystemTests.cpp")
        add_executable(WinVideoAudioTests tests/VideoAudioTests.cpp)
        target_link_libraries(WinVideoAudioTests PRIVATE WinEngine)
        target_link_libraries(WinVideoAudioTests PRIVATE
            "${WINENGINE_TMXLITE_LIBRARY}"
            "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libzstd.a"
            "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libz.a")
        add_test(NAME WinVideoAudioTests COMMAND WinVideoAudioTests)

        add_executable(WinVideoSystemTests
            tests/VideoSystemTests.cpp)
        target_link_libraries(WinVideoSystemTests PRIVATE WinEngine)
        add_test(NAME WinVideoSystemTests COMMAND WinVideoSystemTests)
    endif()

    if(WINENGINE_ENABLE_GGPO AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/GGPOHarness.cpp")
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