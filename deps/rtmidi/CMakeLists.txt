#	ObjectTalk Scripting Language
#	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
#
#	This work is licensed under the terms of the MIT license.
#	For a copy, see <https://opensource.org/licenses/MIT>.

set(RTMIDI_BUILD_STATIC_LIBS ON CACHE BOOL "" FORCE)
set(RTMIDI_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(RTMIDI_BUILD_MODULES OFF CACHE BOOL "" FORCE)
set(RTMIDI_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(RTMIDI_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(rtmidi QUIET GIT_REPOSITORY "https://github.com/thestk/rtmidi" GIT_TAG "6.1.0")
FetchContent_MakeAvailable(rtmidi)

set_target_properties(rtmidi PROPERTIES FOLDER deps)
