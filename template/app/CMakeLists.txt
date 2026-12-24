# The application: a display module and the example widgets. No graphics header appears here.
set(_display "DistImgui::imgui_display_${DISTIMGUI_TEMPLATE_DISPLAY}")
if(NOT TARGET ${_display})
    message(FATAL_ERROR "the installed package has no ${_display}; set DISTIMGUI_TEMPLATE_DISPLAY to a "
                        "display module this composition provides")
endif()

add_executable(example_app main.cpp)
target_compile_features(example_app PRIVATE cxx_std_11)
set_target_properties(example_app PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_options(example_app PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(example_app PRIVATE
    example_gauge
    ${_display}
    DistImgui::imgui_fonts_stb
    DistImgui::imgui_demo
    DistImgui::dist_imgui_widget_tunnel
    DistImgui::dist_imgui_loader)
