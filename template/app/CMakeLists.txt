function(_template_copy_if_shared target dependency)
    if(NOT TARGET ${dependency})
        return()
    endif()
    get_target_property(_dep_type ${dependency} TYPE)
    if(_dep_type STREQUAL "SHARED_LIBRARY")
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${dependency}>" "$<TARGET_FILE_DIR:${target}>"
            VERBATIM)
    endif()
endfunction()

function(_template_add_app mode_definition target_name)
    add_executable(${target_name} main.cpp)
    target_include_directories(${target_name} PRIVATE "${PROJECT_SOURCE_DIR}/include")
    target_compile_definitions(${target_name} PRIVATE ${mode_definition})
    target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(${target_name} PRIVATE
        DistImgui::runtime
        DistImgui::imgui_fonts_stb
        DistImgui::imgui_fonts_freetype
        DistImgui::dist_imgui_loader
        DistImgui::dist_imgui_host_services
        DistImgui::dist_imgui_widget_tunnel
        DistImgui::dist_imgui_abi)
    _template_copy_if_shared(${target_name} DistImgui::runtime)
    if(UNIX)
        set_target_properties(${target_name} PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
    endif()
    install(TARGETS ${target_name} RUNTIME DESTINATION bin)
endfunction()

if(TEMPLATE_STATIC)
    _template_add_app(DISTIMGUI_TEMPLATE_STATIC template_app_static)
    target_link_libraries(template_app_static PRIVATE distimgui_template_static)
    add_dependencies(template_app_static distimgui_template_static)
endif()

if(TEMPLATE_SHARED)
    _template_add_app(DISTIMGUI_TEMPLATE_SHARED template_app_shared)
    target_link_libraries(template_app_shared PRIVATE distimgui_template_shared)
    _template_copy_if_shared(template_app_shared distimgui_template_shared)
endif()

if(TEMPLATE_IPLUGIN)
    _template_add_app(DISTIMGUI_TEMPLATE_IPLUGIN template_app_iplugin)
    add_dependencies(template_app_iplugin distimgui_template_iplugin)
    _template_copy_if_shared(template_app_iplugin distimgui_template_iplugin)
endif()
