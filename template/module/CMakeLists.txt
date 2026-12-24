# example_gauge: a module with visual elements. Plain CMake on purpose: an external module does not
# have the in-tree distimgui_add_module() helper, and does not need it (ADR 0013, ADR 0017).
add_library(example_gauge STATIC gauge.cpp)

target_include_directories(example_gauge PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(example_gauge PUBLIC cxx_std_11)
set_target_properties(example_gauge PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_options(example_gauge PRIVATE -Wall -Wextra -Wpedantic)

target_link_libraries(example_gauge PUBLIC
    DistImgui::imgui_widgets
    DistImgui::dist_imgui_widget_tunnel)
