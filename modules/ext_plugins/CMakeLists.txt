# S8-3 packaging: external libraries as DLLs inside an otherwise static composition.
#
# The plugin imports the runtime from the executable (which exports it) and is linked against the
# executable's import library. Built in the second pass, after the executable exists.
if(DISTIMGUI_EXT_PLUGINS_DLLS)
    add_custom_command(OUTPUT "${DISTIMGUI_EXT_IMPORT_LIB}"
        COMMAND ${CMAKE_COMMAND} -E touch "${DISTIMGUI_EXT_IMPORT_LIB}"
        DEPENDS dist_imgui_ext_plugin_test
        COMMENT "distimgui: external plugin import library"
        VERBATIM)

    # The plugin cannot re-export the runtime hash (it imports it); it reports its own.
    set(_plugin_hash "${CMAKE_CURRENT_BINARY_DIR}/plugin_abi_hash.cpp")
    file(WRITE "${_plugin_hash}"
        "// GENERATED - do not edit.\n"
        "extern \"C\" const char* distimgui_plugin_abi(void) { return \"${DISTIMGUI_ABI_HASH}\"; }\n")

    function(distimgui_ext_plugin target)
        cmake_parse_arguments(P "" "" "SOURCES;INCLUDE_DIRS" ${ARGN})
        add_library(${target} SHARED ${P_SOURCES} "${CMAKE_CURRENT_BINARY_DIR}/plugin_abi_hash.cpp")
        add_dependencies(${target} dist_imgui_ext_plugin_test)
        target_include_directories(${target}
            PUBLIC "${PROJECT_SOURCE_DIR}/include"
            SYSTEM PUBLIC "${DISTIMGUI_VENDOR_DIR}")
        if(P_INCLUDE_DIRS)
            target_include_directories(${target} SYSTEM PUBLIC ${P_INCLUDE_DIRS})
        endif()
        target_compile_features(${target} PUBLIC cxx_std_11)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        target_compile_definitions(${target} PRIVATE IMGUI_DEFINE_MATH_OPERATORS)
        target_link_libraries(${target} PRIVATE dist_imgui_abi "${DISTIMGUI_EXT_IMPORT_LIB}")
        target_link_options(${target} PRIVATE -Wl,--export-all-symbols -Wl,--enable-runtime-pseudo-reloc)
        distimgui_generate_plugin_identity(${target})
        foreach(_source IN LISTS P_SOURCES)
            if(_source MATCHES "third_party")
                set_source_files_properties("${_source}" PROPERTIES COMPILE_OPTIONS "-w")
            endif()
        endforeach()
    endfunction()

    distimgui_ext_plugin(imgui_ext_implot
        SOURCES
            ${PROJECT_SOURCE_DIR}/modules/imgui_ext_implot/ext_implot.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot/implot.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot/implot_items.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot/implot_demo.cpp
        INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/third_party/implot)

    distimgui_ext_plugin(imgui_ext_implot3d
        SOURCES
            ${PROJECT_SOURCE_DIR}/modules/imgui_ext_implot3d/ext_implot3d.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d_items.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d_meshes.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d_demo.cpp
        INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/third_party/implot3d)

    # Ship the plugin next to the test executable.
    foreach(_plugin imgui_ext_implot imgui_ext_implot3d)
        add_custom_command(TARGET ${_plugin} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:${_plugin}> $<TARGET_FILE_DIR:dist_imgui_ext_plugin_test>
            VERBATIM)
    endforeach()
endif()
