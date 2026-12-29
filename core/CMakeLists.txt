add_library(easygen-core STATIC
	src/map.cpp
	src/map_parser.cpp
	src/map_report.cpp
	src/mdf.cpp
	src/modifier.cpp
	src/model.cpp
	src/image_io.cpp
	src/project.cpp
	src/reference_mesh.cpp
	src/terrain.cpp
	src/terrain_import.cpp
	src/texture_library.cpp
)

target_include_directories(easygen-core PUBLIC include)
target_include_directories(easygen-core PRIVATE "${CMAKE_SOURCE_DIR}/third_party/stb")
target_compile_features(easygen-core PUBLIC cxx_std_17)
target_link_libraries(easygen-core PRIVATE ZLIB::ZLIB)

if(MSVC)
	target_compile_options(easygen-core PRIVATE /W4)
else()
	target_compile_options(easygen-core PRIVATE -Wall -Wextra -Wpedantic)
endif()
