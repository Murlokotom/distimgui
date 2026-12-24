# S8-4: the same UI drawn directly and through the tunnel must hash identically.
add_executable(dist_imgui_tunnel_parity main.cpp ../host/sha256.cpp)
target_compile_options(dist_imgui_tunnel_parity PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(dist_imgui_tunnel_parity PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${DISTIMGUI_VENDOR_DIR}")
target_link_libraries(dist_imgui_tunnel_parity PRIVATE
    imgui_widgets_tunnel dist_imgui_widget_tunnel dist_imgui_abi)

# The null renderer builds the font atlas; in monolithic compositions it lives in the bundle.
if(TARGET imgui_renderer_null)
    target_link_libraries(dist_imgui_tunnel_parity PRIVATE imgui_renderer_null)
endif()

distimgui_copy_runtime_dlls(dist_imgui_tunnel_parity imgui_runtime imgui_widgets imgui_renderer_null dist_imgui_abi)
if(TARGET dist_imgui)
    add_custom_command(TARGET dist_imgui_tunnel_parity POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:dist_imgui_tunnel_parity>
        VERBATIM)
endif()

add_test(NAME tunnel_parity COMMAND dist_imgui_tunnel_parity)
