include(CMakeSources.cmake)

if(POLICY CMP0177)
	cmake_policy(SET CMP0177 NEW)
endif()

add_library(GGPO
	${GGPO_LIB_SRC}
)

add_common_flags(GGPO)

target_include_directories(GGPO PUBLIC
	$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
	$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/lib/ggpo>
)

if(WIN32)
	if(MSVC)
		target_compile_options(GGPO PRIVATE "/W4" "/WX")
	endif()
	# Consumers of the static library also need Multimedia API and Winsocks.
	target_link_libraries(GGPO PUBLIC winmm ws2_32)
	if(BUILD_SHARED_LIBS)
		add_definitions(-DGGPO_SHARED_LIB)
		add_definitions(-DGGPO_SDK_EXPORT)
	endif()
endif()

set_target_properties(GGPO PROPERTIES VERSION ${PROJECT_VERSION})

# Install
install(
	DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include
	DESTINATION ./
	FILES_MATCHING
	PATTERN "*.h"
	PATTERN "*.hpp"
)

install(
	TARGETS GGPO
	EXPORT ggpo
	RUNTIME DESTINATION bin
	LIBRARY DESTINATION lib
	ARCHIVE DESTINATION lib
)

if(MSVC)
	if(BUILD_SHARED_LIBS)
		install(
			FILES $<TARGET_PDB_FILE:GGPO>
			DESTINATION lib
			OPTIONAL
		)
	else()
		## NOTE: This is rather hacky, since CMake doesn't allow to install the PDB files for
		##	     static libraries, so we get the debug PDB file and copy it there.
		install(
			FILES "${CMAKE_ARCHIVE_OUTPUT_DIRECTORY_DEBUG}/GGPO.pdb"
			DESTINATION lib
			OPTIONAL
		)
	endif()
else()
## TODO place the symbols install when GGPO became cross-platform
endif()