# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Release")
  file(REMOVE_RECURSE
  [[WinTools\CMakeFiles\WinToolsQtTests_autogen.dir\AutogenUsed.txt]]
  [[WinTools\CMakeFiles\WinToolsQtTests_autogen.dir\ParseCache.txt]]
  [[WinTools\CMakeFiles\WinTools_autogen.dir\AutogenUsed.txt]]
  [[WinTools\CMakeFiles\WinTools_autogen.dir\ParseCache.txt]]
  [[WinTools\WinToolsQtTests_autogen]]
  [[WinTools\WinTools_autogen]]
  )
endif()
