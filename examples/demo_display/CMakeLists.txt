# Demo built on a display module: no OpenGL, GLFW or Win32 header appears here (ADR 0010).
add_executable(demo_display main.cpp)
target_compile_options(demo_display PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(demo_display PRIVATE DISTIMGUI_DEMO_VARIANT="${DISTIMGUI_VARIANT_NAME}")
target_link_libraries(demo_display PRIVATE
    imgui_display_glfw_gl3 imgui_widgets imgui_fonts_stb imgui_demo dist_imgui_abi dist_imgui_loader)

# V4: shared modules need their DLLs next to the executable.
distimgui_copy_runtime_dlls(demo_display
    imgui_runtime imgui_display_glfw_gl3 imgui_fonts_stb imgui_demo
    imgui_platform_glfw imgui_renderer_gl3)

add_test(NAME display_smoke COMMAND demo_display)
set_tests_properties(display_smoke PROPERTIES ENVIRONMENT "DISTIMGUI_DISPLAY_SMOKE=1")

set(DISTIMGUI_EXEC_DESTINATION "exec/${DISTIMGUI_VARIANT_NAME}-display")
install(TARGETS demo_display RUNTIME DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")
foreach(_module imgui_runtime imgui_display_glfw_gl3 imgui_fonts_stb imgui_demo)
    if(TARGET ${_module})
        get_target_property(_type ${_module} TYPE)
        if(_type STREQUAL "SHARED_LIBRARY")
            install(FILES $<TARGET_FILE:${_module}> DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")
        endif()
    endif()
endforeach()
