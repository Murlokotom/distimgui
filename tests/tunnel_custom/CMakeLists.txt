# S8-5: a custom widget, drawn directly and through the tunnel, must hash identically.
add_executable(dist_imgui_tunnel_custom main.cpp ../host/sha256.cpp)
target_compile_options(dist_imgui_tunnel_custom PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(dist_imgui_tunnel_custom PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${DISTIMGUI_VENDOR_DIR}")
target_link_libraries(dist_imgui_tunnel_custom PRIVATE
    imgui_custom_widgets dist_imgui_widget_tunnel dist_imgui_abi)

if(TARGET imgui_renderer_null)
    target_link_libraries(dist_imgui_tunnel_custom PRIVATE imgui_renderer_null)
endif()

distimgui_copy_runtime_dlls(dist_imgui_tunnel_custom imgui_runtime imgui_widgets imgui_renderer_null dist_imgui_abi)
if(TARGET dist_imgui)
    add_custom_command(TARGET dist_imgui_tunnel_custom POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:dist_imgui_tunnel_custom>
        VERBATIM)
endif()

add_test(NAME tunnel_custom COMMAND dist_imgui_tunnel_custom)
