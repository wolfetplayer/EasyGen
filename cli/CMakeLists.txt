add_executable(easygen-cli src/main.cpp)
target_link_libraries(easygen-cli PRIVATE easygen-core)
easygen_copy_runtime_dlls(easygen-cli)

if(MSVC)
	target_compile_options(easygen-cli PRIVATE /W4)
else()
	target_compile_options(easygen-cli PRIVATE -Wall -Wextra -Wpedantic)
endif()
