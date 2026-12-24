# Demos built on display modules: no OpenGL, Direct3D, GLFW or Win32 header appears here (ADR 0010).
# The same source builds against both display modules; only the linked module differs.

function(distimgui_add_display_demo target display_module variant_suffix)
    add_executable(${target} main.cpp)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(${target} PRIVATE
        DISTIMGUI_DEMO_VARIANT="${DISTIMGUI_VARIANT_NAME}${variant_suffix}")
    target_link_libraries(${target} PRIVATE
        ${display_module} imgui_widgets imgui_fonts_stb imgui_demo dist_imgui_abi dist_imgui_loader)
    # The display module links its platform and renderer modules, so their DLLs travel with it.
    distimgui_copy_runtime_dlls(${target}
        imgui_runtime ${display_module}
        imgui_platform_glfw imgui_renderer_gl3 imgui_platform_win32 imgui_renderer_dx11
        imgui_fonts_stb imgui_demo)
    add_test(NAME ${target}_smoke COMMAND ${target})
    set_tests_properties(${target}_smoke PROPERTIES ENVIRONMENT "DISTIMGUI_DISPLAY_SMOKE=1")
endfunction()

distimgui_add_display_demo(demo_display imgui_display_glfw_gl3 "-display")

if(WIN32 AND TARGET imgui_display_win32_dx11)
    distimgui_add_display_demo(demo_display_dx11 imgui_display_win32_dx11 "-display-dx11")
endif()

if(TARGET imgui_display_glfw_vulkan)
    # A machine without a Vulkan device skips the smoke test instead of failing it.
    distimgui_add_display_demo(demo_display_vulkan imgui_display_glfw_vulkan "-display-vulkan")
    target_compile_definitions(demo_display_vulkan PRIVATE DISTIMGUI_DEMO_OPTIONAL_DEVICE=1)
    set_tests_properties(demo_display_vulkan_smoke PROPERTIES SKIP_RETURN_CODE 77)
endif()

set(DISTIMGUI_EXEC_DESTINATION "exec/${DISTIMGUI_VARIANT_NAME}-display")
install(TARGETS demo_display RUNTIME DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")
if(TARGET demo_display_dx11)
    install(TARGETS demo_display_dx11 RUNTIME DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")
endif()
foreach(_module imgui_runtime imgui_display_glfw_gl3 imgui_display_win32_dx11 imgui_display_glfw_vulkan imgui_fonts_stb imgui_demo)
    if(TARGET ${_module})
        get_target_property(_type ${_module} TYPE)
        if(_type STREQUAL "SHARED_LIBRARY")
            install(FILES $<TARGET_FILE:${_module}> DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")
        endif()
    endif()
endforeach()
