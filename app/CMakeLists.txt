add_executable(easygen
	src/main.cpp
	src/camera.cpp
)

target_include_directories(easygen PRIVATE src)
target_link_libraries(easygen PRIVATE
	easygen-core
	imgui
	SDL2::SDL2
	OpenGL::GL
	glu32
	comdlg32
	shell32
	ole32
)

if(WIN32)
	target_sources(easygen PRIVATE easygen.rc)
	target_link_libraries(easygen PRIVATE user32)
endif()

if(MSVC)
	target_compile_options(easygen PRIVATE /W4)
else()
target_compile_options(easygen PRIVATE -Wall -Wextra -Wpedantic)
endif()

easygen_copy_runtime_dlls(easygen)

if(MINGW)
	target_link_options(easygen PRIVATE -static-libgcc -static-libstdc++)
	add_custom_command(TARGET easygen POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_if_different
			$<TARGET_FILE:SDL2::SDL2>
			$<TARGET_FILE_DIR:easygen>
	)
endif()
