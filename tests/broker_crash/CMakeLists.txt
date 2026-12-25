# Host side of the broker crash/restart test (ADR 0018, stage E-3).
add_executable(broker_crash_test main.cpp)
target_compile_options(broker_crash_test PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(broker_crash_test PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${DISTIMGUI_IMGUI_DIR}")
target_link_libraries(broker_crash_test PRIVATE
    imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_null
    dist_imgui_host_services dist_imgui_broker_client dist_imgui_widget_tunnel dist_imgui_abi)
add_dependencies(broker_crash_test distimgui_broker isolated_gauge_plugin)
distimgui_copy_runtime_dlls(broker_crash_test
    imgui_runtime imgui_widgets imgui_fonts_stb imgui_renderer_null dist_imgui_abi)
if(TARGET dist_imgui)
    add_custom_command(TARGET broker_crash_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:broker_crash_test>
        VERBATIM)
endif()
add_test(NAME broker_crash
    COMMAND broker_crash_test $<TARGET_FILE:distimgui_broker> $<TARGET_FILE:isolated_gauge_plugin>)
