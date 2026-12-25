# dist_imgui_broker_client: host side of the broker protocol (ADR 0018, stage E-1).
add_library(dist_imgui_broker_client STATIC broker_client.cpp ui_dispatch.cpp)
target_include_directories(dist_imgui_broker_client
    PUBLIC "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
           "$<INSTALL_INTERFACE:include>")
target_compile_features(dist_imgui_broker_client PUBLIC cxx_std_11)
set_target_properties(dist_imgui_broker_client PROPERTIES
    CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
    CXX_STANDARD_REQUIRED ON)
target_compile_options(dist_imgui_broker_client PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(dist_imgui_broker_client PUBLIC dist_imgui_host_services dist_imgui_widget_tunnel dist_imgui_abi)
if(DISTIMGUI_ENABLE_INSTALL)
    set_property(GLOBAL APPEND PROPERTY DISTIMGUI_INSTALL_TARGETS dist_imgui_broker_client)
endif()
