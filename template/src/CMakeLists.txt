set(DISTIMGUI_TEMPLATE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/gadget.cpp")

function(_template_configure_direct target)
    target_include_directories(${target} PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:include>")
    target_include_directories(${target} PRIVATE
        "${_distimgui_root}/include"
        "${DISTIMGUI_IMGUI_DIR}")
    target_compile_definitions(${target} PRIVATE IMGUI_DEFINE_MATH_OPERATORS)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    set_target_properties(${target} PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
        POSITION_INDEPENDENT_CODE ON)
endfunction()

set(_template_install_targets "")

if(TEMPLATE_STATIC)
    add_library(distimgui_template_static STATIC ${DISTIMGUI_TEMPLATE_SOURCES})
    _template_configure_direct(distimgui_template_static)
    target_compile_definitions(distimgui_template_static PRIVATE
        DISTIMGUI_TEMPLATE_STATIC=1 DISTIMGUI_TEMPLATE_DIRECT=1)
    target_compile_definitions(distimgui_template_static INTERFACE DISTIMGUI_TEMPLATE_STATIC=1)
    target_link_libraries(distimgui_template_static PUBLIC DistImgui::runtime)
    set_target_properties(distimgui_template_static PROPERTIES
        CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
        CXX_STANDARD_REQUIRED ON
        OUTPUT_NAME distimgui_template_static)
    list(APPEND _template_install_targets distimgui_template_static)
endif()

if(TEMPLATE_SHARED)
    add_library(distimgui_template_shared SHARED ${DISTIMGUI_TEMPLATE_SOURCES})
    _template_configure_direct(distimgui_template_shared)
    target_compile_definitions(distimgui_template_shared PRIVATE
        DISTIMGUI_TEMPLATE_SHARED=1 DISTIMGUI_TEMPLATE_DIRECT=1)
    target_compile_definitions(distimgui_template_shared INTERFACE DISTIMGUI_TEMPLATE_SHARED=1)
    target_link_libraries(distimgui_template_shared PUBLIC DistImgui::runtime)
    if(WIN32)
        target_link_options(distimgui_template_shared PRIVATE
            -Wl,--export-all-symbols -Wl,--enable-runtime-pseudo-reloc)
    else()
        target_link_options(distimgui_template_shared PRIVATE -Wl,-z,defs)
    endif()
    set_target_properties(distimgui_template_shared PROPERTIES
        CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
        CXX_STANDARD_REQUIRED ON
        OUTPUT_NAME distimgui_template_shared)
    list(APPEND _template_install_targets distimgui_template_shared)
endif()

if(TEMPLATE_IPLUGIN)
    add_library(distimgui_template_iplugin SHARED
        ${DISTIMGUI_TEMPLATE_SOURCES}
        "${CMAKE_CURRENT_SOURCE_DIR}/imgui_tunnel_shim.cpp")
    target_include_directories(distimgui_template_iplugin PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
        "${_distimgui_root}/include"
        "${DISTIMGUI_IMGUI_DIR}")
    target_compile_definitions(distimgui_template_iplugin PRIVATE
        DISTIMGUI_TEMPLATE_IPLUGIN=1)
    target_link_libraries(distimgui_template_iplugin PRIVATE DistImgui::imgui_config)
    target_compile_definitions(distimgui_template_iplugin INTERFACE DISTIMGUI_TEMPLATE_IPLUGIN=1)
    target_compile_options(distimgui_template_iplugin PRIVATE -Wall -Wextra -Wpedantic)
    if(WIN32)
        # Isolated plugin: own static CRT, no host imports.
        target_link_options(distimgui_template_iplugin PRIVATE
            -static -Wl,--no-undefined -Wl,--exclude-libs,ALL -Wl,--enable-runtime-pseudo-reloc)
    else()
        target_link_options(distimgui_template_iplugin PRIVATE
            -static-libgcc -static-libstdc++ -Wl,-z,defs -Wl,--exclude-libs,ALL)
    endif()
    set_target_properties(distimgui_template_iplugin PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
        POSITION_INDEPENDENT_CODE ON
        OUTPUT_NAME distimgui_template_iplugin)
    list(APPEND _template_install_targets distimgui_template_iplugin)
endif()

install(TARGETS ${_template_install_targets}
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib)
install(DIRECTORY "${PROJECT_SOURCE_DIR}/include/" DESTINATION include)
