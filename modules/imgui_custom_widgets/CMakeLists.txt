# imgui_custom_widgets: an example widget that Dear ImGui does not have (ADR 0012, S8-5).
#
# It is a plain static library, not a packaged module: the point is to show how a widget library
# publishes a tunnel table, not to add another product artifact. It publishes a direct C entry point
# and a tunnel table, and both share one implementation.
add_library(imgui_custom_widgets STATIC custom_widgets.cpp)

target_include_directories(imgui_custom_widgets
    PUBLIC "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>")
target_include_directories(imgui_custom_widgets SYSTEM PRIVATE "${DISTIMGUI_VENDOR_DIR}")
target_compile_features(imgui_custom_widgets PUBLIC cxx_std_11)
target_compile_options(imgui_custom_widgets PRIVATE -Wall -Wextra -Wpedantic)

if(TARGET imgui_widgets)
    target_link_libraries(imgui_custom_widgets PUBLIC imgui_widgets dist_imgui_widget_tunnel)
else()
    target_link_libraries(imgui_custom_widgets PUBLIC dist_imgui dist_imgui_widget_tunnel)
endif()
