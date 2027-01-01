cmake_minimum_required(VERSION 3.20)

project(EasyGen VERSION 2.0.5 LANGUAGES CXX DESCRIPTION "Terrain generator and editor for Quake III engine games")

if(WIN32)
	enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(EASYGEN_BUILD_CLI "Build the easygen-cli tool" ON)
option(EASYGEN_BUILD_TESTS "Build parser and CLI tests" ON)
option(EASYGEN_BUILD_EDITOR "Build the SDL2/ImGui editor" ON)
option(EASYGEN_BUILD_LEGACY_MFC "Build the legacy MFC application" OFF)

find_package(ZLIB REQUIRED)

function(easygen_copy_runtime_dlls target)
	if(MINGW)
		get_filename_component(_easygen_mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
		set(_easygen_runtime_dlls
			"${_easygen_mingw_bin}/zlib1.dll"
			"${_easygen_mingw_bin}/libwinpthread-1.dll"
			"${_easygen_mingw_bin}/libgcc_s_seh-1.dll"
			"${_easygen_mingw_bin}/libgcc_s_dw2-1.dll"
			"${_easygen_mingw_bin}/libstdc++-6.dll"
		)
		foreach(_easygen_dll IN LISTS _easygen_runtime_dlls)
			if(EXISTS "${_easygen_dll}")
				add_custom_command(TARGET ${target} POST_BUILD
					COMMAND ${CMAKE_COMMAND} -E copy_if_different
						"${_easygen_dll}"
						"$<TARGET_FILE_DIR:${target}>"
				)
			endif()
		endforeach()
	endif()
endfunction()

add_subdirectory(core)

if(EASYGEN_BUILD_CLI)
	add_subdirectory(cli)
endif()

if(EASYGEN_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()

if(EASYGEN_BUILD_EDITOR)
	find_package(SDL2 CONFIG REQUIRED)
	find_package(OpenGL REQUIRED)
	add_subdirectory(third_party/imgui)
	add_subdirectory(app)
endif()

if(EASYGEN_BUILD_LEGACY_MFC)
	add_subdirectory(legacy)
endif()
