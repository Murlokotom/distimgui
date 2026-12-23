# Golden demo host. One binary per font module in modular builds (both font modules cannot be
# linked into the same static image); in the monolithic build, one binary per bundle flavor.

set(DISTIMGUI_GOLDEN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../golden")

function(distimgui_configure_host host_name font_module expected_loader)
    target_compile_options(${host_name} PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(${host_name}
        PRIVATE
            DISTIMGUI_TEST_FONT_PATH="${PROJECT_SOURCE_DIR}/third_party/fonts/Hack-Regular.ttf"
            DISTIMGUI_HOST_EXPECT_LOADER="${expected_loader}")

    if(font_module STREQUAL "stb")
        target_compile_definitions(${host_name} PRIVATE DISTIMGUI_HOST_FONT_STB)
    else()
        target_compile_definitions(${host_name} PRIVATE DISTIMGUI_HOST_FONT_FREETYPE)
    endif()

    if(DISTIMGUI_MONOLITHIC)
        target_compile_definitions(${host_name} PRIVATE DISTIMGUI_HOST_SINGLE_RUNTIME)
        if(DISTIMGUI_V2)
            # V2: no Dear ImGui import library at all - only the generated facade and the loader.
            target_compile_definitions(${host_name} PRIVATE DISTIMGUI_HOST_DYNAMIC DISTIMGUI_HOST_NO_MODULE_INFO)
            target_include_directories(${host_name} BEFORE PRIVATE
                "${DISTIMGUI_FACADE_DIR}/include"
                "${DISTIMGUI_FACADE_DIR}")
            # imconfig.h and friends still come from the vendored tree; only imgui.h is shadowed.
            target_include_directories(${host_name} PRIVATE "${DISTIMGUI_VENDOR_DIR}")
            target_link_libraries(${host_name} PRIVATE dist_imgui_dyn)
            add_dependencies(${host_name} distimgui_facade)
        else()
            target_link_libraries(${host_name} PRIVATE dist_imgui)
        endif()
        add_custom_command(TARGET ${host_name} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:${host_name}>
            VERBATIM)
    elseif(DISTIMGUI_SHARED_RUNTIME)
        target_compile_definitions(${host_name} PRIVATE DISTIMGUI_HOST_SINGLE_RUNTIME)
        target_link_libraries(${host_name} PRIVATE imgui_core imgui_widgets imgui_demo imgui_fonts_${font_module}
                                                    imgui_renderer_null dist_imgui_abi)
        add_custom_command(TARGET ${host_name} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:imgui_runtime> $<TARGET_FILE_DIR:${host_name}>
            VERBATIM)
    else()
        target_link_libraries(${host_name} PRIVATE imgui_core imgui_widgets imgui_demo imgui_fonts_${font_module}
                                                    imgui_renderer_null dist_imgui_abi)
    endif()
endfunction()

if(DISTIMGUI_MONOLITHIC)
    set(_fonts ${DISTIMGUI_BUNDLE_FONT})
else()
    set(_fonts stb freetype)
endif()

foreach(_font IN LISTS _fonts)
    if(_font STREQUAL "stb")
        set(_expected "stb_truetype")
    else()
        set(_expected "FreeType")
    endif()

    set(_host "dist_imgui_test_host_${_font}")
    add_executable(${_host} main.cpp sha256.cpp)
    distimgui_configure_host(${_host} ${_font} ${_expected})

    add_test(NAME abi_${_font} COMMAND ${_host} --check-abi)
    add_test(NAME golden_${_font}
        COMMAND ${_host} --golden "${DISTIMGUI_GOLDEN_DIR}/${_font}/frames.sha256")

    if(DISTIMGUI_V2)
        add_dependencies(${_host} distimgui_facade)
        add_test(NAME negative_abi_${_font} COMMAND ${_host} --negative-abi)
    endif()
endforeach()
