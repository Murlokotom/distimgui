# dist_imgui_host_services: implements the host side of the isolated plugin contract (ADR 0018).
# It is linked into the application, not into plugins: it wraps Dear ImGui and the tunnel registry
# behind the C table declared in include/host/distimgui_host.h.
add_library(dist_imgui_host_services STATIC host_services.cpp ui_tunnel.cpp)

target_include_directories(dist_imgui_host_services
    PUBLIC "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
           "$<INSTALL_INTERFACE:include>")
target_compile_features(dist_imgui_host_services PUBLIC cxx_std_11)
set_target_properties(dist_imgui_host_services PROPERTIES
    CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
    CXX_STANDARD_REQUIRED ON)
target_compile_definitions(dist_imgui_host_services PRIVATE IMGUI_DEFINE_MATH_OPERATORS)
target_compile_options(dist_imgui_host_services PRIVATE -Wall -Wextra -Wpedantic)

# Link the runtime target that is part of the export set, so the package stays self-contained.
if(DISTIMGUI_MONOLITHIC)
    target_link_libraries(dist_imgui_host_services PUBLIC dist_imgui)
elseif(TARGET imgui_runtime)
    target_link_libraries(dist_imgui_host_services PUBLIC imgui_runtime)
else()
    target_link_libraries(dist_imgui_host_services PUBLIC imgui_core imgui_widgets)
endif()
target_link_libraries(dist_imgui_host_services PUBLIC dist_imgui_widget_tunnel dist_imgui_abi)

if(DISTIMGUI_ENABLE_INSTALL)
    set_property(GLOBAL APPEND PROPERTY DISTIMGUI_INSTALL_TARGETS dist_imgui_host_services)
endif()
