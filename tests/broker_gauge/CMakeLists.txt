# Host side of the broker test (ADR 0018, stage E-1): the gauge drawn through the broker process
# hashes identically to the gauge drawn directly.
add_executable(broker_gauge_test main.cpp)
target_compile_options(broker_gauge_test PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(broker_gauge_test PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${DISTIMGUI_IMGUI_DIR}")
target_link_libraries(broker_gauge_test PRIVATE
    imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_null
    dist_imgui_host_services dist_imgui_broker_client dist_imgui_widget_tunnel dist_imgui_abi)
add_dependencies(broker_gauge_test distimgui_broker isolated_gauge_plugin)
distimgui_copy_runtime_dlls(broker_gauge_test
    imgui_runtime imgui_widgets imgui_fonts_stb imgui_renderer_null dist_imgui_abi)
if(TARGET dist_imgui)
    add_custom_command(TARGET broker_gauge_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:broker_gauge_test>
        VERBATIM)
endif()
add_test(NAME broker_gauge
    COMMAND broker_gauge_test $<TARGET_FILE:distimgui_broker> $<TARGET_FILE:isolated_gauge_plugin>)
