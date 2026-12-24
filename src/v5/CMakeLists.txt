# dist_imgui_v5: the host-side half of V5. The runtime is static in the executable; this library
# resolves the peripheral modules' dist/* entry points from the plugins at run time.
set_source_files_properties("${DISTIMGUI_FACADE_DIR}/distimgui_api_bindings.cpp" PROPERTIES GENERATED TRUE)

add_library(dist_imgui_v5 STATIC loader_v5.cpp "${DISTIMGUI_FACADE_DIR}/distimgui_api_bindings.cpp")

target_include_directories(dist_imgui_v5
    PUBLIC "${PROJECT_SOURCE_DIR}/include"
    PRIVATE "${DISTIMGUI_FACADE_DIR}")
target_compile_features(dist_imgui_v5 PUBLIC cxx_std_11)
target_compile_options(dist_imgui_v5 PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(dist_imgui_v5 PRIVATE "DISTIMGUI_V5_MODULES=\"${DISTIMGUI_V5_MODULES}\"")
add_dependencies(dist_imgui_v5 distimgui_facade)

if(WIN32)
    target_link_libraries(dist_imgui_v5 PRIVATE kernel32)
endif()
