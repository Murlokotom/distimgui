# Host services v5: UI tunnel plus the v4 input snapshot, clipboard and mesh drawing.
add_executable(host_services_v5_test main.cpp)
target_compile_options(host_services_v5_test PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(host_services_v5_test PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${DISTIMGUI_IMGUI_DIR}")
target_link_libraries(host_services_v5_test PRIVATE
    imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_null
    dist_imgui_widget_tunnel dist_imgui_host_services dist_imgui_abi)
distimgui_copy_runtime_dlls(host_services_v5_test
    imgui_runtime imgui_widgets imgui_fonts_stb imgui_renderer_null dist_imgui_abi)
if(TARGET dist_imgui)
    add_custom_command(TARGET host_services_v5_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:host_services_v5_test>
        VERBATIM)
endif()
add_test(NAME host_services_v5 COMMAND host_services_v5_test)
