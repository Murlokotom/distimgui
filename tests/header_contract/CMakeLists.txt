# The public contract compiled at the declared floor: C++11 (ADR 0015). Independent of the
# DISTIMGUI_CXX_STANDARD of the build, so a 20 build still proves the headers are 11-clean.
add_executable(dist_imgui_header_contract main.cpp)
set_target_properties(dist_imgui_header_contract PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON)
target_compile_options(dist_imgui_header_contract PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(dist_imgui_header_contract PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${DISTIMGUI_IMGUI_DIR}")
target_link_libraries(dist_imgui_header_contract PRIVATE
    dist_imgui_abi dist_imgui_widget_tunnel dist_imgui_loader)
add_test(NAME header_contract COMMAND dist_imgui_header_contract)
