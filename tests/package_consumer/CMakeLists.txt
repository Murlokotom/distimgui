cmake_minimum_required(VERSION 3.20)
project(distimgui_consumer LANGUAGES CXX)

# Uses the installed package only: no add_subdirectory, no source tree.
find_package(DistImgui CONFIG REQUIRED)

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE
    DistImgui::imgui_core
    DistImgui::imgui_widgets
    DistImgui::imgui_fonts_stb
    DistImgui::imgui_renderer_null)

enable_testing()
add_test(NAME consumer_smoke COMMAND consumer)
