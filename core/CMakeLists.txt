add_library(easygen-core STATIC
	src/map.cpp
	src/map_parser.cpp
	src/map_report.cpp
)

target_include_directories(easygen-core PUBLIC include)
target_compile_features(easygen-core PUBLIC cxx_std_17)

if(MSVC)
	target_compile_options(easygen-core PRIVATE /W4)
else()
	target_compile_options(easygen-core PRIVATE -Wall -Wextra -Wpedantic)
endif()
