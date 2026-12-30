find_package(Qt6 6.5 CONFIG REQUIRED COMPONENTS Widgets)

set(WINTOOLS_QT_SOURCES
    qt/WinToolsMain.cpp
    qt/WinToolsMainWindow.cpp
    qt/AnimationDocumentModel.cpp
    qt/EntityDocumentModel.cpp
    qt/FightingCharacterDocumentModel.cpp
    qt/AudioPreview.cpp
    qt/GridGraphicsView.cpp
    qt/WaveformWidget.cpp
    editors/EntityWorkspace.cpp
    editors/AudioConnector.cpp
    editors/ParticleConnector.cpp
    editors/DataStudioWorkspace.cpp
    editors/TiledMapWorkspace.cpp
    qt/WinToolsMainWindow.ui
    qt/HomePage.ui
    qt/AnimationPage.ui
    qt/LevelPage.ui
    qt/EntityPage.ui
    qt/AudioPage.ui
    qt/ParticlePage.ui
    qt/DataStudioPage.ui
    qt/FightingCharacterPage.ui
    qt/GameDataPage.ui)

add_executable(WinTools ${WINTOOLS_QT_SOURCES})
set_target_properties(WinTools PROPERTIES
    AUTOMOC ON
    AUTOUIC ON
    AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/qt"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/WinTools")
target_compile_definitions(WinTools PRIVATE
    WINTOOLS_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
target_link_libraries(WinTools PRIVATE WinEngine Qt6::Widgets)
target_link_libraries(WinTools PRIVATE
    "${WINENGINE_TMXLITE_LIBRARY}"
    "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libzstd.a"
    "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libz.a")

set(WINTOOLS_QT_ASSET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets")
add_custom_command(TARGET WinTools POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${WINTOOLS_QT_ASSET_DIR}"
        "$<TARGET_FILE_DIR:WinTools>/assets"
    VERBATIM)

find_program(WINTOOLS_WINDEPLOYQT_EXECUTABLE
    NAMES windeployqt6 windeployqt
    PATHS "${WINENGINE_MINGW_ROOT}/bin"
    NO_DEFAULT_PATH)
if(WINTOOLS_WINDEPLOYQT_EXECUTABLE)
    add_custom_command(TARGET WinTools POST_BUILD
        COMMAND "${WINTOOLS_WINDEPLOYQT_EXECUTABLE}" --no-translations
            "$<TARGET_FILE:WinTools>"
        VERBATIM)
endif()
add_custom_command(TARGET WinTools POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINENGINE_HARFBUZZ_RUNTIME}"
        "$<TARGET_FILE_DIR:WinTools>"
    VERBATIM)

option(WINTOOLS_BUILD_LEGACY "Build the previous ImGui-based WinTools application" OFF)
if(WINTOOLS_BUILD_LEGACY
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/WinToolsMain.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/AnimEditor.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/AudioConnector.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/ParticleConnector.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/EntityWorkspace.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/FightingCharacterWorkspace.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/TiledMapWorkspace.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/editors/DataStudioWorkspace.cpp"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/FrameExporter.cpp")
    add_executable(WinToolsLegacy
        WinToolsMain.cpp
        editors/AnimEditor.cpp
        editors/AudioConnector.cpp
        editors/ParticleConnector.cpp
        editors/DataStudioWorkspace.cpp
        editors/EntityWorkspace.cpp
        editors/FightingCharacterWorkspace.cpp
        editors/TiledMapWorkspace.cpp
        editors/DataStudioWorkspace.cpp
        FrameExporter.cpp)
    target_link_libraries(WinToolsLegacy PRIVATE WinEngine)
    target_link_libraries(WinToolsLegacy PRIVATE
        "${WINENGINE_TMXLITE_LIBRARY}"
        "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libzstd.a"
        "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libz.a")
    if(WIN32)
        target_link_libraries(WinToolsLegacy PRIVATE comdlg32 shell32)
    endif()
    set_target_properties(WinToolsLegacy PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/InputManagerGamepadTester.cpp")
    add_executable(WinEngineGamepadTester
        tests/InputManagerGamepadTester.cpp)
    target_link_libraries(WinEngineGamepadTester PRIVATE WinEngine)
endif()

if(BUILD_TESTING)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/WinToolsQtTests.cpp")
        add_executable(WinToolsQtTests
            tests/WinToolsQtTests.cpp
            qt/WinToolsMainWindow.cpp
            qt/AnimationDocumentModel.cpp
            qt/EntityDocumentModel.cpp
            qt/FightingCharacterDocumentModel.cpp
            qt/AudioPreview.cpp
            qt/GridGraphicsView.cpp
            qt/WaveformWidget.cpp
            editors/EntityWorkspace.cpp
            editors/AudioConnector.cpp
            editors/ParticleConnector.cpp
            editors/DataStudioWorkspace.cpp
            editors/TiledMapWorkspace.cpp
            qt/WinToolsMainWindow.ui
            qt/HomePage.ui
            qt/AnimationPage.ui
            qt/LevelPage.ui
            qt/EntityPage.ui
            qt/AudioPage.ui
            qt/ParticlePage.ui
            qt/DataStudioPage.ui
            qt/FightingCharacterPage.ui
            qt/GameDataPage.ui)
        set_target_properties(WinToolsQtTests PROPERTIES
            AUTOMOC ON
            AUTOUIC ON
            AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/qt")
        target_compile_definitions(WinToolsQtTests PRIVATE
            WINTOOLS_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
        target_link_libraries(WinToolsQtTests PRIVATE WinEngine Qt6::Widgets)
        target_link_libraries(WinToolsQtTests PRIVATE
            "${WINENGINE_TMXLITE_LIBRARY}"
            "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libzstd.a"
            "${WINENGINE_THIRD_PARTY_PREFIX}/lib/libz.a")
        add_test(NAME WinToolsQtTests COMMAND WinToolsQtTests)
        set_tests_properties(WinToolsQtTests PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=windows")
    endif()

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