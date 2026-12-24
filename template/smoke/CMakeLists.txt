# Headless: direct and tunnelled drawing of the same gauge must hash identically.
add_executable(example_smoke main.cpp)
target_compile_features(example_smoke PRIVATE cxx_std_11)
set_target_properties(example_smoke PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_options(example_smoke PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(example_smoke PRIVATE
    example_gauge
    DistImgui::imgui_renderer_null
    DistImgui::dist_imgui_widget_tunnel)
