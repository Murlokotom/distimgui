# Host side of the isolated plugin test (ADR 0018).
add_executable(isolated_plugin_test main.cpp)
target_compile_options(isolated_plugin_test PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(isolated_plugin_test PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${DISTIMGUI_IMGUI_DIR}")
target_link_libraries(isolated_plugin_test PRIVATE
    imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_null
    dist_imgui_widget_tunnel dist_imgui_loader dist_imgui_host_services dist_imgui_abi)
add_dependencies(isolated_plugin_test isolated_gauge_plugin)
distimgui_copy_runtime_dlls(isolated_plugin_test
    imgui_runtime imgui_widgets imgui_fonts_stb imgui_renderer_null dist_imgui_abi)
if(TARGET dist_imgui)
    add_custom_command(TARGET isolated_plugin_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:isolated_plugin_test>
        VERBATIM)
endif()

add_test(NAME isolated_plugin
    COMMAND isolated_plugin_test $<TARGET_FILE:isolated_gauge_plugin>)

# The plugin must not import a single host symbol: the loader of the test is the host executable,
# so any dependency on it or on a distimgui module would be visible here.
add_test(NAME isolated_plugin_no_host_imports
    COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/check_isolated.py"
            --binary $<TARGET_FILE:isolated_gauge_plugin>
            --objdump ${CMAKE_OBJDUMP}
            --forbid imgui dist_imgui isolated_plugin_test)
