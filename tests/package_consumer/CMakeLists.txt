# Package smoke test: built against an installed DistImgui package, not the source tree.
cmake_minimum_required(VERSION 3.20)
project(distimgui_consumer LANGUAGES CXX)

find_package(DistImgui CONFIG REQUIRED)

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE
    DistImgui::runtime
    DistImgui::imgui_renderer_null)
# In SINGLE_SHARED/SEPARATED_SHARED the runtime is a DLL and the null renderer is part of the
# runtime (single modes) or a separate static library (separated mode). When fonts are separate
# DLLs (SEPARATED_SHARED or FONT_PLUGIN), link the font targets too.
if(TARGET DistImgui::imgui_fonts_stb)
    target_link_libraries(consumer PRIVATE DistImgui::imgui_fonts_stb)
endif()
if(TARGET DistImgui::imgui_fonts_freetype)
    target_link_libraries(consumer PRIVATE DistImgui::imgui_fonts_freetype)
endif()

enable_testing()
add_test(NAME consumer_smoke COMMAND consumer)
