# Host side of the broker display test (ADR 0018, stage E-2). The host links no GLFW and no OpenGL.
add_executable(broker_display_test main.cpp)
target_compile_options(broker_display_test PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(broker_display_test PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${DISTIMGUI_IMGUI_DIR}")
target_link_libraries(broker_display_test PRIVATE
    imgui_core imgui_widgets imgui_fonts_stb
    dist_imgui_host_services dist_imgui_broker_client dist_imgui_widget_tunnel dist_imgui_abi)
add_dependencies(broker_display_test distimgui_broker isolated_display_glfw_gl3)
distimgui_copy_runtime_dlls(broker_display_test imgui_runtime imgui_widgets imgui_fonts_stb dist_imgui_abi)
if(TARGET dist_imgui)
    add_custom_command(TARGET broker_display_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:broker_display_test>
        VERBATIM)
endif()
add_test(NAME broker_display
    COMMAND broker_display_test $<TARGET_FILE:distimgui_broker> $<TARGET_FILE:isolated_display_glfw_gl3>)
