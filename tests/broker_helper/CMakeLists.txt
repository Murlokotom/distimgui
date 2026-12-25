# Host side of the optional C++ broker helper (include/sdk/distimgui_broker_client.hpp).
add_executable(broker_helper_test main.cpp)
target_compile_options(broker_helper_test PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(broker_helper_test PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${DISTIMGUI_IMGUI_DIR}")
target_link_libraries(broker_helper_test PRIVATE
    imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_null
    dist_imgui_host_services dist_imgui_broker_client dist_imgui_widget_tunnel dist_imgui_abi)
add_dependencies(broker_helper_test distimgui_broker isolated_gauge_plugin)
distimgui_copy_runtime_dlls(broker_helper_test
    imgui_runtime imgui_widgets imgui_fonts_stb imgui_renderer_null dist_imgui_abi)
if(TARGET dist_imgui)
    add_custom_command(TARGET broker_helper_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:broker_helper_test>
        VERBATIM)
endif()
add_test(NAME broker_helper
    COMMAND broker_helper_test $<TARGET_FILE:distimgui_broker> $<TARGET_FILE:isolated_gauge_plugin>)

# The helper is C++17-clean as well: compile the same header at the lower standard.
add_library(broker_helper_cxx17_check OBJECT compile_check.cpp)
set_target_properties(broker_helper_cxx17_check PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON)
target_compile_options(broker_helper_cxx17_check PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(broker_helper_cxx17_check PRIVATE "${PROJECT_SOURCE_DIR}/include")
