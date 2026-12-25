#	ObjectTalk Scripting Language
#	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
#
#	This work is licensed under the terms of the MIT license.
#	For a copy, see <https://opensource.org/licenses/MIT>.

file(GLOB MSFA_SOURCES CONFIGURE_DEPENDS *.cpp *.h)
add_library(msfa STATIC ${MSFA_SOURCES})
target_include_directories(msfa PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_options(msfa PRIVATE
	$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/wd4805>)

set_target_properties(msfa PROPERTIES FOLDER 3rdParty)
