# Host side of the isolated display plugin test (ADR 0018, stage D). The host links no GLFW and no
# OpenGL: the plugin owns the window, the context, the input and the renderer.
add_executable(isolated_display_glfw_gl3_test main.cpp)
target_compile_options(isolated_display_glfw_gl3_test PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(isolated_display_glfw_gl3_test PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${DISTIMGUI_IMGUI_DIR}")
target_link_libraries(isolated_display_glfw_gl3_test PRIVATE
    imgui_core imgui_widgets dist_imgui_host_services dist_imgui_loader dist_imgui_widget_tunnel dist_imgui_abi)
add_dependencies(isolated_display_glfw_gl3_test isolated_display_glfw_gl3)
distimgui_copy_runtime_dlls(isolated_display_glfw_gl3_test imgui_runtime imgui_widgets dist_imgui_abi)
if(TARGET dist_imgui)
    add_custom_command(TARGET isolated_display_glfw_gl3_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:isolated_display_glfw_gl3_test>
        VERBATIM)
endif()

add_test(NAME isolated_display_glfw_gl3
    COMMAND isolated_display_glfw_gl3_test $<TARGET_FILE:isolated_display_glfw_gl3>)

add_test(NAME isolated_display_glfw_gl3_no_host_imports
    COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/check_isolated.py"
            --binary $<TARGET_FILE:isolated_display_glfw_gl3>
            --objdump ${CMAKE_OBJDUMP}
            --forbid imgui dist_imgui isolated_display_glfw_gl3_test)
