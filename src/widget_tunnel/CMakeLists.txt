# dist_imgui_widget_tunnel: the client half of the widget tunnel (ADR 0012). It owns the call object
# and the backend pointer; the registry for module-side dispatch lives next to it. Nothing here
# includes imgui.h, so the tunnel can be used from an application that never links Dear ImGui
# directly.
add_library(dist_imgui_widget_tunnel STATIC tunnel.cpp registry.cpp)

target_include_directories(dist_imgui_widget_tunnel
    PUBLIC "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
           "$<INSTALL_INTERFACE:include>")
target_compile_features(dist_imgui_widget_tunnel PUBLIC cxx_std_20)
target_compile_options(dist_imgui_widget_tunnel PRIVATE -Wall -Wextra -Wpedantic)

if(DISTIMGUI_ENABLE_INSTALL)
    set_property(GLOBAL APPEND PROPERTY DISTIMGUI_INSTALL_TARGETS dist_imgui_widget_tunnel)
endif()
