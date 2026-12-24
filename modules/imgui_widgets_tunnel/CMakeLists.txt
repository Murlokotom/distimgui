# imgui_widgets_tunnel: the Dear ImGui table of the widget tunnel (ADR 0012).
#
# The adapters are generated from imgui.h at build time, so they cannot drift away from the header
# the modules were compiled against. The table lives in the application's image; it calls the
# widgets module like any other caller, which is why imgui_widgets stays a normal module.
find_package(Python3 COMPONENTS Interpreter REQUIRED)

set(DISTIMGUI_TUNNEL_DIR "${CMAKE_BINARY_DIR}/tunnel")
set(_tunnel_source "${DISTIMGUI_TUNNEL_DIR}/distimgui_tunnel_imgui.cpp")
set(DISTIMGUI_TUNNEL_COVERAGE "${DISTIMGUI_TUNNEL_DIR}/tunnel_coverage.txt")

add_custom_command(
    OUTPUT "${_tunnel_source}" "${DISTIMGUI_TUNNEL_COVERAGE}"
    COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/gen_tunnel.py"
            --clang-lib "${DISTIMGUI_LIBCLANG}"
            --out "${DISTIMGUI_TUNNEL_DIR}"
            --vendor "${DISTIMGUI_VENDOR_DIR}"
    DEPENDS "${PROJECT_SOURCE_DIR}/tools/gen_tunnel.py" "${DISTIMGUI_VENDOR_DIR}/imgui.h"
    COMMENT "distimgui: generating the widget tunnel table"
    VERBATIM)
add_custom_target(distimgui_tunnel_table DEPENDS "${_tunnel_source}")

add_library(imgui_widgets_tunnel STATIC "${_tunnel_source}")

target_include_directories(imgui_widgets_tunnel
    PUBLIC "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
           "$<INSTALL_INTERFACE:include>")
target_include_directories(imgui_widgets_tunnel SYSTEM PRIVATE "${DISTIMGUI_VENDOR_DIR}")
target_compile_features(imgui_widgets_tunnel PUBLIC cxx_std_20)
target_compile_options(imgui_widgets_tunnel PRIVATE -Wall -Wextra)
add_dependencies(imgui_widgets_tunnel distimgui_tunnel_table)

if(TARGET imgui_widgets)
    target_link_libraries(imgui_widgets_tunnel PUBLIC imgui_widgets dist_imgui_widget_tunnel)
else()
    # Monolithic compositions: the bundle already contains the widgets.
    target_link_libraries(imgui_widgets_tunnel PUBLIC dist_imgui dist_imgui_widget_tunnel)
endif()

# The table is generated from imgui.h at build time and is not packaged yet: a packaged consumer
# links dist_imgui_widget_tunnel and registers its own table (ADR 0012). Exporting this target
# would drag a module target into every composition's export set, including the interface aliases
# the monolithic bundle creates.
