# Tests for the new build system (doc/05-build-system.md, doc/07-testing.md).
#
# Targets link only public product targets; in SINGLE_* modes the familiar module names are
# interface aliases to the single runtime library.

# Test executables and the isolated fixture DLL live in the build root next to the runtime/font/
# backend/plot libraries, so no per-target POST_BUILD DLL copies are needed (and parallel test
# builds cannot race on copying the same DLL into one shared tests/ directory).
# Python is used for test helpers only (allowed by the project CMake rules).
find_package(Python3 COMPONENTS Interpreter REQUIRED)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
function(distimgui_test_copy_dlls target)
endfunction()

# --------------------------------------------------------------------------------------------------
# Registry test (always built)
# --------------------------------------------------------------------------------------------------
add_executable(distimgui_registry_test registry/main.cpp)
target_compile_options(distimgui_registry_test PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(distimgui_registry_test PRIVATE
    ${DISTIMGUI_RUNTIME_TARGET} imgui_fonts_stb imgui_fonts_freetype ${DISTIMGUI_BACKEND_TARGETS})
distimgui_test_copy_dlls(distimgui_registry_test)
add_test(NAME registry COMMAND distimgui_registry_test)

# --------------------------------------------------------------------------------------------------
# Dear ImGui compile-time configuration contract (generated helper imconfig)
# --------------------------------------------------------------------------------------------------
add_executable(distimgui_imconfig_test imconfig_contract/main.cpp)
target_compile_options(distimgui_imconfig_test PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(distimgui_imconfig_test PRIVATE ${DISTIMGUI_RUNTIME_TARGET})
distimgui_test_copy_dlls(distimgui_imconfig_test)
add_test(NAME imconfig_contract COMMAND distimgui_imconfig_test)

# --------------------------------------------------------------------------------------------------
# Golden demo hosts: one per font rasterizer
# --------------------------------------------------------------------------------------------------
set(DISTIMGUI_GOLDEN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/golden")

function(distimgui_add_golden_host name rasterizer loader)
    add_executable(${name} host/main.cpp host/sha256.cpp)
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(${name} PRIVATE
        DISTIMGUI_HOST_RASTERIZER="${rasterizer}"
        DISTIMGUI_HOST_EXPECT_LOADER="${loader}"
        DISTIMGUI_TEST_FONT_PATH="${PROJECT_SOURCE_DIR}/third_party/fonts/Hack-Regular.ttf")
    if(rasterizer STREQUAL "stb_truetype")
        set(_font_target imgui_fonts_stb)
        set(_golden_dir stb)
    else()
        set(_font_target imgui_fonts_freetype)
        set(_golden_dir freetype)
    endif()
    target_link_libraries(${name} PRIVATE ${DISTIMGUI_RUNTIME_TARGET} ${_font_target} imgui_renderer_null)
    distimgui_test_copy_dlls(${name})
    add_test(NAME abi_${_golden_dir} COMMAND ${name} --check-abi)
    add_test(NAME golden_${_golden_dir}
        COMMAND ${name} --golden "${DISTIMGUI_GOLDEN_DIR}/${_golden_dir}/frames.sha256")
endfunction()

distimgui_add_golden_host(dist_imgui_test_host_stb stb_truetype stb_truetype)
distimgui_add_golden_host(dist_imgui_test_host_freetype freetype FreeType)

# --------------------------------------------------------------------------------------------------
# Isolated-plugin host support tests
# --------------------------------------------------------------------------------------------------
if(IPLUGIN_SUPPORT)
    # Custom widget library used by tunnel_custom (plain static test library).
    add_library(imgui_custom_widgets STATIC "${PROJECT_SOURCE_DIR}/modules/imgui_custom_widgets/custom_widgets.cpp")
    distimgui_apply_common_props(imgui_custom_widgets)
    target_include_directories(imgui_custom_widgets PUBLIC "${PROJECT_SOURCE_DIR}/include")
    target_link_libraries(imgui_custom_widgets PUBLIC imgui_widgets dist_imgui_widget_tunnel)

    # Isolated plugin used by the loader and broker tests (no ImGui headers, no host link).
    add_library(isolated_gauge_plugin SHARED "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/isolated_gauge.cpp")
    target_include_directories(isolated_gauge_plugin PRIVATE "${PROJECT_SOURCE_DIR}/include")
    set_target_properties(isolated_gauge_plugin PROPERTIES
        CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
        CXX_STANDARD_REQUIRED ON
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
    target_compile_options(isolated_gauge_plugin PRIVATE -Wall -Wextra -Wpedantic)
    if(WIN32)
        target_link_options(isolated_gauge_plugin PRIVATE
            -Wl,--no-undefined -Wl,--export-all-symbols -Wl,--enable-runtime-pseudo-reloc)
    else()
        target_link_options(isolated_gauge_plugin PRIVATE -Wl,-z,defs)
    endif()
    target_link_options(isolated_gauge_plugin PRIVATE -static-libgcc -static-libstdc++)

    # Trusted Dear ImGui plugin fixture (ADR 0023): exact ImGui headers + generated forwarders,
    # no Dear ImGui or distimgui link dependency.
    set(_trusted_plugin_sources
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/trusted_probe_plugin.cpp"
        "${DISTIMGUI_TRUSTED_GEN_DIR}/distimgui_imgui_plugin_forwarders.cpp"
        "${DISTIMGUI_TRUSTED_GEN_DIR}/distimgui_imgui_abi_probe.cpp")
    add_library(trusted_probe_plugin SHARED ${_trusted_plugin_sources})
    target_include_directories(trusted_probe_plugin PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
        "${DISTIMGUI_GENERATED_DIR}"
        "${DISTIMGUI_GENERATED_SOURCE_DIR}"
        "${DISTIMGUI_IMGUI_DIR}")
    target_compile_definitions(trusted_probe_plugin PRIVATE
        IMGUI_DEFINE_MATH_OPERATORS
        "IMGUI_USER_CONFIG=\"distimgui_imconfig.h\"")
    set_target_properties(trusted_probe_plugin PROPERTIES
        CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
        CXX_STANDARD_REQUIRED ON
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
    target_compile_options(trusted_probe_plugin PRIVATE -Wall -Wextra -Wpedantic)
    if(WIN32)
        target_link_options(trusted_probe_plugin PRIVATE -Wl,--no-undefined -Wl,--enable-runtime-pseudo-reloc)
    else()
        target_link_options(trusted_probe_plugin PRIVATE -Wl,-z,defs)
    endif()

    add_executable(trusted_plugin_test trusted_plugin/main.cpp)
    target_compile_options(trusted_plugin_test PRIVATE -Wall -Wextra -Wpedantic)
    target_include_directories(trusted_plugin_test PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
        "${DISTIMGUI_IMGUI_DIR}")
    target_link_libraries(trusted_plugin_test PRIVATE
        ${DISTIMGUI_RUNTIME_TARGET} imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_null
        dist_imgui_loader dist_imgui_host_services dist_imgui_abi)
    add_dependencies(trusted_plugin_test trusted_probe_plugin)
    distimgui_test_copy_dlls(trusted_plugin_test)

    # Optional cross-compiler check: the GCC host must accept a Clang-built trusted plugin.
    find_program(DISTIMGUI_CLANGXX NAMES clang++ clang++.exe)
    set(_trusted_clang_plugin "")
    if(DISTIMGUI_CLANGXX)
        set(_trusted_clang_plugin "${CMAKE_BINARY_DIR}/trusted_probe_plugin_clang${CMAKE_SHARED_LIBRARY_SUFFIX}")
        add_custom_command(
            OUTPUT "${_trusted_clang_plugin}"
            COMMAND "${DISTIMGUI_CLANGXX}" -std=c++${DISTIMGUI_CXX_STANDARD} -shared -O2
                    -DIMGUI_DEFINE_MATH_OPERATORS "-DIMGUI_USER_CONFIG=\"distimgui_imconfig.h\""
                    "-I${PROJECT_SOURCE_DIR}/include"
                    "-I${DISTIMGUI_GENERATED_DIR}"
                    "-I${DISTIMGUI_GENERATED_SOURCE_DIR}"
                    "-I${DISTIMGUI_IMGUI_DIR}"
                    ${_trusted_plugin_sources}
                    -o "${_trusted_clang_plugin}"
            DEPENDS ${_trusted_plugin_sources}
            COMMENT "Building the Clang trusted plugin fixture"
            VERBATIM)
        add_custom_target(trusted_probe_plugin_clang ALL DEPENDS "${_trusted_clang_plugin}")
        add_dependencies(trusted_plugin_test trusted_probe_plugin_clang)
    endif()
    distimgui_test_copy_dlls(trusted_plugin_test)
    if(_trusted_clang_plugin)
        add_test(NAME trusted_plugin
            COMMAND trusted_plugin_test $<TARGET_FILE:trusted_probe_plugin> "${_trusted_clang_plugin}")
    else()
        add_test(NAME trusted_plugin
            COMMAND trusted_plugin_test $<TARGET_FILE:trusted_probe_plugin>)
    endif()
    add_test(NAME trusted_plugin_no_host_imports
        COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/check_isolated.py"
                --binary $<TARGET_FILE:trusted_probe_plugin>
                --objdump ${CMAKE_OBJDUMP}
                --forbid imgui dist_imgui trusted_plugin_test)

    # Header contract compiled at the C++11 floor.
    add_executable(dist_imgui_header_contract header_contract/main.cpp)
    set_target_properties(dist_imgui_header_contract PROPERTIES
        CXX_STANDARD 11
        CXX_STANDARD_REQUIRED ON)
    target_compile_options(dist_imgui_header_contract PRIVATE -Wall -Wextra -Wpedantic)
    target_include_directories(dist_imgui_header_contract PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
        "${DISTIMGUI_IMGUI_DIR}")
    target_link_libraries(dist_imgui_header_contract PRIVATE
        ${DISTIMGUI_RUNTIME_TARGET} dist_imgui_abi dist_imgui_widget_tunnel dist_imgui_loader)
    distimgui_test_copy_dlls(dist_imgui_header_contract)
    add_test(NAME header_contract COMMAND dist_imgui_header_contract)

    # Host services v5.
    add_executable(host_services_v5_test host_services_v5/main.cpp)
    target_compile_options(host_services_v5_test PRIVATE -Wall -Wextra -Wpedantic)
    target_include_directories(host_services_v5_test PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
        "${DISTIMGUI_IMGUI_DIR}")
    target_link_libraries(host_services_v5_test PRIVATE
        ${DISTIMGUI_RUNTIME_TARGET} imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_null
        dist_imgui_widget_tunnel dist_imgui_host_services dist_imgui_abi)
    distimgui_test_copy_dlls(host_services_v5_test)
    add_test(NAME host_services_v5 COMMAND host_services_v5_test)

    # Isolated plugin loader and tunnel.
    add_executable(isolated_plugin_test isolated_plugin/main.cpp)
    target_compile_options(isolated_plugin_test PRIVATE -Wall -Wextra -Wpedantic)
    target_include_directories(isolated_plugin_test PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
        "${DISTIMGUI_IMGUI_DIR}")
    target_link_libraries(isolated_plugin_test PRIVATE
        ${DISTIMGUI_RUNTIME_TARGET} imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_null
        dist_imgui_widget_tunnel dist_imgui_loader dist_imgui_host_services dist_imgui_abi)
    add_dependencies(isolated_plugin_test isolated_gauge_plugin)
    distimgui_test_copy_dlls(isolated_plugin_test)
    add_test(NAME isolated_plugin
        COMMAND isolated_plugin_test $<TARGET_FILE:isolated_gauge_plugin>)
    add_test(NAME isolated_plugin_no_host_imports
        COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/check_isolated.py"
                --binary $<TARGET_FILE:isolated_gauge_plugin>
                --objdump ${CMAKE_OBJDUMP}
                --forbid imgui dist_imgui isolated_plugin_test)

    # Broker client/tests (the broker transport is Windows only).
    if(WIN32)
    function(distimgui_add_broker_test name source)
        add_executable(${name} ${source})
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
        target_include_directories(${name} PRIVATE
            "${PROJECT_SOURCE_DIR}/include"
            "${DISTIMGUI_IMGUI_DIR}")
        target_link_libraries(${name} PRIVATE
            ${DISTIMGUI_RUNTIME_TARGET} imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_null
            dist_imgui_host_services dist_imgui_broker_client dist_imgui_widget_tunnel dist_imgui_abi)
        add_dependencies(${name} distimgui_broker isolated_gauge_plugin)
        distimgui_test_copy_dlls(${name})
        add_test(NAME ${name}
            COMMAND ${name} $<TARGET_FILE:distimgui_broker> $<TARGET_FILE:isolated_gauge_plugin>)
    endfunction()

    distimgui_add_broker_test(broker_gauge_test broker_gauge/main.cpp)
    distimgui_add_broker_test(broker_crash_test broker_crash/main.cpp)
    distimgui_add_broker_test(broker_helper_test broker_helper/main.cpp)

    add_library(broker_helper_cxx17_check OBJECT broker_helper/compile_check.cpp)
    set_target_properties(broker_helper_cxx17_check PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON)
    target_compile_options(broker_helper_cxx17_check PRIVATE -Wall -Wextra -Wpedantic)
    target_include_directories(broker_helper_cxx17_check PRIVATE "${PROJECT_SOURCE_DIR}/include")
    endif()

    # Tunnel parity and custom widget tunnel.
    add_executable(dist_imgui_tunnel_parity tunnel_parity/main.cpp host/sha256.cpp)
    target_compile_options(dist_imgui_tunnel_parity PRIVATE -Wall -Wextra -Wpedantic)
    target_include_directories(dist_imgui_tunnel_parity PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
        "${DISTIMGUI_IMGUI_DIR}")
    target_link_libraries(dist_imgui_tunnel_parity PRIVATE
        imgui_widgets_tunnel dist_imgui_widget_tunnel dist_imgui_abi imgui_renderer_null)
    distimgui_test_copy_dlls(dist_imgui_tunnel_parity)
    add_test(NAME tunnel_parity COMMAND dist_imgui_tunnel_parity)

    add_executable(dist_imgui_tunnel_custom tunnel_custom/main.cpp host/sha256.cpp)
    target_compile_options(dist_imgui_tunnel_custom PRIVATE -Wall -Wextra -Wpedantic)
    target_include_directories(dist_imgui_tunnel_custom PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
        "${DISTIMGUI_IMGUI_DIR}")
    target_link_libraries(dist_imgui_tunnel_custom PRIVATE
        imgui_custom_widgets dist_imgui_widget_tunnel dist_imgui_abi imgui_renderer_null)
    distimgui_test_copy_dlls(dist_imgui_tunnel_custom)
    add_test(NAME tunnel_custom COMMAND dist_imgui_tunnel_custom)
endif()

