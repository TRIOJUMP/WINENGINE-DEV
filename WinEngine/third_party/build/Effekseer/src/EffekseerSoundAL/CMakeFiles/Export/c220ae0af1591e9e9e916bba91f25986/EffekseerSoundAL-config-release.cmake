#----------------------------------------------------------------
# Generated CMake target import file for configuration "Release".
#----------------------------------------------------------------

# Commands may need to know the format version.
set(CMAKE_IMPORT_FILE_VERSION 1)

# Import target "EffekseerSoundAL" for configuration "Release"
set_property(TARGET EffekseerSoundAL APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(EffekseerSoundAL PROPERTIES
  IMPORTED_LINK_INTERFACE_LANGUAGES_RELEASE "CXX"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/lib/libEffekseerSoundAL.a"
  )

list(APPEND _cmake_import_check_targets EffekseerSoundAL )
list(APPEND _cmake_import_check_files_for_EffekseerSoundAL "${_IMPORT_PREFIX}/lib/libEffekseerSoundAL.a" )

# Commands beyond this point should not need to know the version.
set(CMAKE_IMPORT_FILE_VERSION)
