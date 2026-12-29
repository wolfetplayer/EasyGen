add_library(imgui STATIC
	imgui.cpp
	imgui_draw.cpp
	imgui_tables.cpp
	imgui_widgets.cpp
	backends/imgui_impl_sdl2.cpp
	backends/imgui_impl_opengl2.cpp
)

target_include_directories(imgui PUBLIC . backends)
target_compile_features(imgui PUBLIC cxx_std_17)
target_link_libraries(imgui PUBLIC SDL2::SDL2 OpenGL::GL)
