cmake_minimum_required(VERSION 3.20)

project(EasyGen VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(EASYGEN_BUILD_CLI "Build the easygen-cli tool" ON)
option(EASYGEN_BUILD_TESTS "Build parser and CLI tests" ON)
option(EASYGEN_BUILD_EDITOR "Build the SDL2/ImGui editor" ON)
option(EASYGEN_BUILD_LEGACY_MFC "Build the legacy MFC application" OFF)

find_package(ZLIB REQUIRED)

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
