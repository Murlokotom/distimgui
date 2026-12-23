# dist_imgui_dyn: the host-side half of V2. Resolves the API table from the shared library and
# verifies the ABI hash. Contains no Dear ImGui code at all.
add_library(dist_imgui_dyn STATIC loader.cpp)

target_include_directories(dist_imgui_dyn
    PUBLIC "${PROJECT_SOURCE_DIR}/include"
    PRIVATE "${DISTIMGUI_FACADE_DIR}" "${DISTIMGUI_FACADE_DIR}/include" "${DISTIMGUI_VENDOR_DIR}")
target_compile_features(dist_imgui_dyn PUBLIC cxx_std_20)
target_compile_options(dist_imgui_dyn PRIVATE -Wall -Wextra -Wpedantic)
add_dependencies(dist_imgui_dyn distimgui_facade)
