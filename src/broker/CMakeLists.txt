# distimgui_broker: the plugin broker process (ADR 0018, doc/16 section 9, stage E-1).
add_executable(distimgui_broker main.cpp ui_shim.cpp)
target_include_directories(distimgui_broker PRIVATE "${PROJECT_SOURCE_DIR}/include")
target_compile_features(distimgui_broker PRIVATE cxx_std_11)
set_target_properties(distimgui_broker PROPERTIES
    CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
    CXX_STANDARD_REQUIRED ON)
target_compile_options(distimgui_broker PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(distimgui_broker PRIVATE dist_imgui_loader dist_imgui_widget_tunnel dist_imgui_abi)
if(DISTIMGUI_ENABLE_INSTALL)
    install(TARGETS distimgui_broker RUNTIME DESTINATION bin)
endif()
