# dist_imgui_loader: one place that knows how to open a module, verify its ABI hash and resolve its
# entry points, so applications never call LoadLibrary/GetProcAddress by hand (ADR 0009).
add_library(dist_imgui_loader STATIC loader.cpp)

target_include_directories(dist_imgui_loader
    PUBLIC "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
           "$<INSTALL_INTERFACE:include>")
target_compile_features(dist_imgui_loader PUBLIC cxx_std_20)
target_compile_options(dist_imgui_loader PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(dist_imgui_loader PRIVATE dist_imgui_abi)

if(WIN32)
    target_link_libraries(dist_imgui_loader PRIVATE kernel32)
endif()

if(DISTIMGUI_ENABLE_INSTALL)
    set_property(GLOBAL APPEND PROPERTY DISTIMGUI_INSTALL_TARGETS dist_imgui_loader)
endif()
