# Host side of the isolated renderer test (ADR 0018): the C mirror equals ImDrawData.
add_executable(isolated_renderer_test main.cpp)
target_compile_options(isolated_renderer_test PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(isolated_renderer_test PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${DISTIMGUI_IMGUI_DIR}")
target_link_libraries(isolated_renderer_test PRIVATE
    imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_null
    dist_imgui_loader dist_imgui_host_services dist_imgui_abi)
add_dependencies(isolated_renderer_test isolated_renderer_record)
distimgui_copy_runtime_dlls(isolated_renderer_test
    imgui_runtime imgui_widgets imgui_fonts_stb imgui_renderer_null dist_imgui_abi)
if(TARGET dist_imgui)
    add_custom_command(TARGET isolated_renderer_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:isolated_renderer_test>
        VERBATIM)
endif()

add_test(NAME isolated_renderer
    COMMAND isolated_renderer_test $<TARGET_FILE:isolated_renderer_record>
            "${CMAKE_CURRENT_BINARY_DIR}/record.txt")

add_test(NAME isolated_renderer_no_host_imports
    COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/check_isolated.py"
            --binary $<TARGET_FILE:isolated_renderer_record>
            --objdump ${CMAKE_OBJDUMP}
            --forbid imgui dist_imgui isolated_renderer_test)
