# CMake generated Testfile for 
# Source directory: C:/Dev/WinEngine/WinTools
# Build directory: C:/Dev/WinEngine/build/WinTools
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test("WinToolsQtTests" "C:/Dev/WinEngine/build/WinTools/WinToolsQtTests.exe")
set_tests_properties("WinToolsQtTests" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=windows" _CMAKE_TEST_BUILD_DEPENDS "C:/Dev/WinEngine/build/WinTools/WinToolsQtTests.exe" _BACKTRACE_TRIPLES "C:/Dev/WinEngine/WinTools/CMakeLists.txt;142;add_test;C:/Dev/WinEngine/WinTools/CMakeLists.txt;0;")
add_test("WinToolsViewportTests" "C:/Dev/WinEngine/build/WinTools/WinToolsViewportTests.exe")
set_tests_properties("WinToolsViewportTests" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "C:/Dev/WinEngine/build/WinTools/WinToolsViewportTests.exe" _BACKTRACE_TRIPLES "C:/Dev/WinEngine/WinTools/CMakeLists.txt;161;add_test;C:/Dev/WinEngine/WinTools/CMakeLists.txt;0;")
add_test("WinToolsAssetTests" "C:/Dev/WinEngine/build/WinTools/WinToolsAssetTests.exe")
set_tests_properties("WinToolsAssetTests" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "C:/Dev/WinEngine/build/WinTools/WinToolsAssetTests.exe" _BACKTRACE_TRIPLES "C:/Dev/WinEngine/WinTools/CMakeLists.txt;178;add_test;C:/Dev/WinEngine/WinTools/CMakeLists.txt;0;")
add_test("WinToolsEntityColliderTests" "C:/Dev/WinEngine/build/WinTools/WinToolsEntityColliderTests.exe")
set_tests_properties("WinToolsEntityColliderTests" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "C:/Dev/WinEngine/build/WinTools/WinToolsEntityColliderTests.exe" _BACKTRACE_TRIPLES "C:/Dev/WinEngine/WinTools/CMakeLists.txt;191;add_test;C:/Dev/WinEngine/WinTools/CMakeLists.txt;0;")
add_test("WinEngineIntegrationTests" "C:/Dev/WinEngine/build/WinTools/WinEngineIntegrationTests.exe")
set_tests_properties("WinEngineIntegrationTests" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "C:/Dev/WinEngine/build/WinTools/WinEngineIntegrationTests.exe" _BACKTRACE_TRIPLES "C:/Dev/WinEngine/WinTools/CMakeLists.txt;202;add_test;C:/Dev/WinEngine/WinTools/CMakeLists.txt;0;")
add_test("WinVideoAudioTests" "C:/Dev/WinEngine/build/WinTools/WinVideoAudioTests.exe")
set_tests_properties("WinVideoAudioTests" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "C:/Dev/WinEngine/build/WinTools/WinVideoAudioTests.exe" _BACKTRACE_TRIPLES "C:/Dev/WinEngine/WinTools/CMakeLists.txt;212;add_test;C:/Dev/WinEngine/WinTools/CMakeLists.txt;0;")
add_test("WinVideoSystemTests" "C:/Dev/WinEngine/build/WinTools/WinVideoSystemTests.exe")
set_tests_properties("WinVideoSystemTests" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "C:/Dev/WinEngine/build/WinTools/WinVideoSystemTests.exe" _BACKTRACE_TRIPLES "C:/Dev/WinEngine/WinTools/CMakeLists.txt;217;add_test;C:/Dev/WinEngine/WinTools/CMakeLists.txt;0;")
add_test("GGPOHarness" "C:/Dev/WinEngine/build/WinTools/GGPOHarness.exe")
set_tests_properties("GGPOHarness" PROPERTIES  TIMEOUT "30" WORKING_DIRECTORY "C:/Dev/WinEngine" _CMAKE_TEST_BUILD_DEPENDS "C:/Dev/WinEngine/build/WinTools/GGPOHarness.exe" _BACKTRACE_TRIPLES "C:/Dev/WinEngine/WinTools/CMakeLists.txt;227;add_test;C:/Dev/WinEngine/WinTools/CMakeLists.txt;0;")
