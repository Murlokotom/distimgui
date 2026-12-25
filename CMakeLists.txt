cmake_minimum_required(VERSION 3.20)

project(distributed_imgui
    VERSION 0.2
    DESCRIPTION "Dear ImGui as independently buildable functional modules"
    LANGUAGES CXX)

# DISTIMGUI_ABI_VERSION is read from include/dist/distimgui_module.h (cmake/DistImguiModule.cmake).

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Installed artefacts land in <repo>/exec/<variant>/ by default, next to the sources, so a manual
# tester does not have to hunt through build trees.
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${PROJECT_SOURCE_DIR}" CACHE PATH "Install prefix" FORCE)
endif()

option(DISTIMGUI_BUILD_TESTS "Build the golden demo test host" ON)
option(DISTIMGUI_BUILD_EXAMPLES "Build the interactive demo application" ON)
option(DISTIMGUI_BUILD_PLATFORM_GLFW "Build the GLFW platform module" ON)
option(DISTIMGUI_BUILD_RENDERER_GL3 "Build the OpenGL3 renderer module" ON)
option(DISTIMGUI_BUILD_PLATFORM_WIN32 "Build the Win32 platform module (Windows only)" ON)
option(DISTIMGUI_BUILD_RENDERER_DX11 "Build the Direct3D 11 renderer module (Windows only)" ON)
option(DISTIMGUI_BUILD_DEMO_DX11 "Build the Win32 + Direct3D 11 demo application" ON)
option(DISTIMGUI_BUILD_RENDERER_VULKAN "Build the Vulkan renderer and display modules (ADR 0016)" OFF)
option(DISTIMGUI_SHARED_RUNTIME
    "S3 spike: build imgui_core + imgui_widgets as one shared runtime library" OFF)
option(DISTIMGUI_SHARED_MODULES
    "V4: build the peripheral modules as shared libraries too" OFF)
option(DISTIMGUI_V5
    "V5: runtime static in the executable, peripheral modules loaded as plugins" OFF)
option(DISTIMGUI_V5_PLUGINS
    "V5: build the plugin DLLs (needs the executable's import library; use tools/build_v5.cmake)" ON)
option(DISTIMGUI_V6
    "V6: static runtime and periphery, renderers loaded as plugins" OFF)
option(DISTIMGUI_V6_PLUGINS
    "V6: build the renderer plugin DLLs (needs the executable's import library)" ON)
option(DISTIMGUI_MONOLITHIC
    "V1: build one dist_imgui shared library containing every module" OFF)
option(DISTIMGUI_V2
    "V2: build the generated dynamic facade and load the DLL at runtime" OFF)
set(DISTIMGUI_LIBCLANG "C:/msys64/ucrt64/bin" CACHE PATH "Directory containing libclang")
set(DISTIMGUI_PROFILE "full" CACHE STRING "Compile-time profile: full | minimal (no demo, no obsolete API)")
option(DISTIMGUI_ENABLE_INSTALL "Install a CMake package (targets, headers) and enable CPack" ON)
option(DISTIMGUI_EXT_PLUGINS "S8-3: static composition with external modules as DLLs" OFF)
option(DISTIMGUI_BUILD_EXT "Build the external library modules (ImPlot, ImPlot3D)" ON)
option(DISTIMGUI_EXT_PLUGINS_DLLS "S8-3: build the external plugin DLLs (second pass)" ON)

# V4 needs the runtime as a DLL, so the two options go together.
if(DISTIMGUI_SHARED_MODULES)
    set(DISTIMGUI_SHARED_RUNTIME ON)
endif()

# Peripheral modules are shared in V4 (module DLLs) and V5 (runtime in the executable);
# every other variant links them as static archives.
if(DISTIMGUI_SHARED_MODULES OR DISTIMGUI_V5)
    set(DISTIMGUI_PERIPHERAL_TYPE SHARED)
else()
    set(DISTIMGUI_PERIPHERAL_TYPE STATIC)
endif()

# Human-readable variant name, used for the demo layout exec/<variant>/.
if(DISTIMGUI_V2)
    set(DISTIMGUI_VARIANT_NAME "v2-dynamic-facade")
elseif(DISTIMGUI_V5)
    set(DISTIMGUI_VARIANT_NAME "v5-static-runtime-plugins")
elseif(DISTIMGUI_V6)
    set(DISTIMGUI_VARIANT_NAME "v6-hybrid-renderer-plugins")
elseif(DISTIMGUI_EXT_PLUGINS)
    set(DISTIMGUI_VARIANT_NAME "v3-ext-plugins")
elseif(DISTIMGUI_PROFILE STREQUAL "minimal")
    set(DISTIMGUI_VARIANT_NAME "v7-profile-minimal")
elseif(DISTIMGUI_MONOLITHIC)
    set(DISTIMGUI_VARIANT_NAME "v1-monolithic-dll")
elseif(DISTIMGUI_SHARED_MODULES)
    set(DISTIMGUI_VARIANT_NAME "v4-modules-dll")
elseif(DISTIMGUI_SHARED_RUNTIME)
    set(DISTIMGUI_VARIANT_NAME "v4-shared-runtime")
else()
    set(DISTIMGUI_VARIANT_NAME "v3-static")
endif()
set(DISTIMGUI_BUNDLE_FONT "stb" CACHE STRING "Font rasterizer inside the monolithic bundle (stb|freetype)")

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(DistImguiModule)

# The build standard is a choice (ADR 0015); the interface requirement stays C++11.
set(CMAKE_CXX_STANDARD ${DISTIMGUI_CXX_STANDARD})
set(CMAKE_CXX_STANDARD_REQUIRED ON)

distimgui_compute_abi_hash()

# V2/V5 facade: headers with forwarders + the typed API table, generated from the real headers.
if(DISTIMGUI_V2 OR DISTIMGUI_V5)
    if(DISTIMGUI_V2 AND NOT DISTIMGUI_MONOLITHIC)
        message(FATAL_ERROR "distimgui: DISTIMGUI_V2 requires DISTIMGUI_MONOLITHIC (the bundle is what gets loaded)")
    endif()
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    set(DISTIMGUI_FACADE_DIR "${CMAKE_BINARY_DIR}/facade")
    file(GLOB DISTIMGUI_DIST_HEADERS CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/include/dist/*.h")

    # Ninja does not rebuild an output when only the command line changed, and the header list is part
    # of that command line. A removed or added dist header therefore has to invalidate the generated
    # facade explicitly; otherwise the stale table keeps including a header that no longer exists.
    set(_facade_signature "")
    foreach(_header IN LISTS DISTIMGUI_DIST_HEADERS)
        string(APPEND _facade_signature "${_header}\n")
    endforeach()
    set(_facade_stamp "${DISTIMGUI_FACADE_DIR}/inputs.txt")
    set(_facade_previous "")
    if(EXISTS "${_facade_stamp}")
        file(READ "${_facade_stamp}" _facade_previous)
    endif()
    if(NOT _facade_previous STREQUAL _facade_signature)
        file(REMOVE_RECURSE "${DISTIMGUI_FACADE_DIR}")
        file(MAKE_DIRECTORY "${DISTIMGUI_FACADE_DIR}")
        file(WRITE "${_facade_stamp}" "${_facade_signature}")
    endif()

    set(_facade_outputs
        "${DISTIMGUI_FACADE_DIR}/distimgui_api_table.h"
        "${DISTIMGUI_FACADE_DIR}/distimgui_api_table.cpp"
        "${DISTIMGUI_FACADE_DIR}/distimgui_api_bindings.cpp"
        "${DISTIMGUI_FACADE_DIR}/include/imgui.h")
    foreach(_header IN LISTS DISTIMGUI_DIST_HEADERS)
        get_filename_component(_name "${_header}" NAME)
        list(APPEND _facade_outputs "${DISTIMGUI_FACADE_DIR}/include/dist/${_name}")
    endforeach()

    add_custom_command(
        OUTPUT ${_facade_outputs}
        COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/gen_facade.py"
                --clang-lib "${DISTIMGUI_LIBCLANG}"
                --out "${DISTIMGUI_FACADE_DIR}"
                --vendor "${DISTIMGUI_VENDOR_DIR}"
                --dist "${PROJECT_SOURCE_DIR}/include/dist"
                --abi-hash "${DISTIMGUI_ABI_HASH}"
        DEPENDS "${PROJECT_SOURCE_DIR}/tools/gen_facade.py" "${DISTIMGUI_VENDOR_DIR}/imgui.h" ${DISTIMGUI_DIST_HEADERS}
        COMMENT "distimgui: generating the dynamic facade"
        VERBATIM)
    add_custom_target(distimgui_facade DEPENDS ${_facade_outputs})
endif()

# Dependencies are resolved once, at top level, so imported targets are visible everywhere
# (imported targets are directory-scoped).
find_package(Freetype REQUIRED)
if(DISTIMGUI_BUILD_PLATFORM_GLFW)
    find_package(glfw3 REQUIRED)
endif()
if(DISTIMGUI_BUILD_RENDERER_GL3)
    find_package(OpenGL REQUIRED)
endif()

add_subdirectory(modules/dist_imgui_abi)

# Host-side helpers (ADR 0009, ADR 0012): module loading and the widget tunnel client. They belong
# to every composition, so they are added once, before packaging collects installable targets.
add_subdirectory(src/loader)
add_subdirectory(src/widget_tunnel)

# --- V7: compile-time profile ----------------------------------------------------------------
if(DISTIMGUI_PROFILE STREQUAL "minimal")
    add_subdirectory(modules/imgui_core)
    add_subdirectory(modules/imgui_widgets)
    add_subdirectory(modules/imgui_fonts_stb)
    add_subdirectory(modules/imgui_renderer_null)
    distimgui_add_manifest()
    enable_testing()
    add_subdirectory(tests/profile_smoke)
    add_subdirectory(tests/module_identities)
    distimgui_add_vendor_integrity_test()
    distimgui_add_shared_crt_test(shared_crt dist_imgui_profile_smoke)
    return()
endif()

# --- S8-3: static composition with external modules as DLLs -----------------------------------
if(DISTIMGUI_EXT_PLUGINS)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ext/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ext/bin")
    set(DISTIMGUI_EXT_IMPORT_LIB "${CMAKE_BINARY_DIR}/tests/external_plugin/libdist_imgui_ext_plugin_test.dll.a")
    set(DISTIMGUI_EXT_PLUGIN_NAME "libimgui_ext_implot.dll")

    add_subdirectory(modules/imgui_core)
    add_subdirectory(modules/imgui_widgets)
    add_subdirectory(modules/imgui_demo)
    add_subdirectory(modules/imgui_fonts_stb)
    add_subdirectory(modules/imgui_renderer_null)

    enable_testing()
    add_subdirectory(tests/external_plugin)
    if(DISTIMGUI_EXT_PLUGINS_DLLS)
        add_subdirectory(modules/ext_plugins)
    endif()
    distimgui_add_shared_crt_test(shared_crt
        dist_imgui_ext_plugin_test imgui_ext_implot imgui_ext_implot3d)
    return()
endif()

# --- V6: static runtime and periphery, renderers as plugins ------------------------------------
if(DISTIMGUI_V6)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/v6/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/v6/bin")
    set(DISTIMGUI_V6_IMPORT_LIB "${CMAKE_BINARY_DIR}/examples/backend_switch_demo/libdist_imgui_switch_demo.dll.a")
    set(DISTIMGUI_V6_PLUGIN_RENDERER_GL3 "libimgui_renderer_gl3.dll")
    set(DISTIMGUI_V6_PLUGIN_RENDERER_DX11 "libimgui_renderer_dx11.dll")
    set(DISTIMGUI_V6_PLUGIN_IMPLOT "libimgui_ext_implot.dll")
    set(DISTIMGUI_V6_PLUGIN_IMPLOT3D "libimgui_ext_implot3d.dll")

    add_subdirectory(modules/imgui_runtime_static)
    add_subdirectory(modules/imgui_demo)
    add_subdirectory(modules/imgui_fonts_stb)
    add_subdirectory(modules/imgui_renderer_null)
    if(DISTIMGUI_BUILD_PLATFORM_GLFW)
        add_subdirectory(modules/imgui_platform_glfw)
    endif()
    enable_testing()
    add_subdirectory(examples/backend_switch_demo)
    if(DISTIMGUI_V6_PLUGINS)
        add_subdirectory(modules/v6_plugins)
    endif()
    distimgui_add_shared_crt_test(shared_crt
        dist_imgui_switch_demo imgui_renderer_gl3 imgui_renderer_dx11 imgui_ext_implot imgui_ext_implot3d)
    return()
endif()

# --- V5: runtime static in the executable, peripheral modules as plugins ------------------------
if(DISTIMGUI_V5)
    # Everything (executable and plugins) lands in one directory, so LoadLibrary finds the modules
    # and CTest can run from the build tree.
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/v5/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/v5/bin")

    set(DISTIMGUI_V5_IMPORT_DIR "${CMAKE_BINARY_DIR}/v5")
    set(DISTIMGUI_V5_IMPORT_LIB "${CMAKE_BINARY_DIR}/tests/host/libdist_imgui_test_host_stb.dll.a")
    add_library(distimgui_runtime_imports UNKNOWN IMPORTED GLOBAL)
    set_target_properties(distimgui_runtime_imports PROPERTIES IMPORTED_LOCATION "${DISTIMGUI_V5_IMPORT_LIB}")

    add_subdirectory(modules/imgui_runtime_static)

    set(DISTIMGUI_V5_MODULES "libimgui_fonts_stb.dll,libimgui_demo.dll,libimgui_renderer_null.dll,libimgui_ext_implot.dll,libimgui_ext_implot3d.dll,libimgui_platform_glfw.dll,libimgui_renderer_gl3.dll,libimgui_platform_win32.dll,libimgui_renderer_dx11.dll,libimgui_display_glfw_gl3.dll")
    add_subdirectory(src/v5)

    enable_testing()
    if(DISTIMGUI_BUILD_TESTS)
        add_subdirectory(tests/host)
    endif()

    if(DISTIMGUI_V5_PLUGINS)
        add_subdirectory(modules/v5_plugins)
    endif()

    distimgui_add_shared_crt_test(shared_crt
        dist_imgui_test_host_stb
        imgui_demo imgui_fonts_stb imgui_fonts_freetype imgui_renderer_null
        imgui_platform_glfw imgui_renderer_gl3 imgui_platform_win32 imgui_renderer_dx11
        imgui_ext_implot imgui_ext_implot3d)

    return()
endif()

if(DISTIMGUI_MONOLITHIC AND (NOT DISTIMGUI_BUILD_PLATFORM_GLFW OR NOT DISTIMGUI_BUILD_RENDERER_GL3))
    message(FATAL_ERROR "distimgui: DISTIMGUI_MONOLITHIC bundles the GLFW platform and GL3 renderer; "
                        "DISTIMGUI_BUILD_PLATFORM_GLFW and DISTIMGUI_BUILD_RENDERER_GL3 must be ON")
endif()

if(DISTIMGUI_MONOLITHIC)
    add_subdirectory(modules/dist_imgui_bundle)
    if(DISTIMGUI_V2)
        add_subdirectory(src/dyn)
    endif()
elseif(DISTIMGUI_SHARED_RUNTIME)
    add_subdirectory(modules/imgui_runtime)
else()
    add_subdirectory(modules/imgui_core)
    add_subdirectory(modules/imgui_widgets)
endif()

if(NOT DISTIMGUI_MONOLITHIC)
    add_subdirectory(modules/imgui_demo)
    if(DISTIMGUI_BUILD_PLATFORM_GLFW AND DISTIMGUI_BUILD_RENDERER_GL3)
        add_subdirectory(modules/imgui_display_glfw_gl3)
    endif()
    if(WIN32 AND DISTIMGUI_BUILD_PLATFORM_WIN32 AND DISTIMGUI_BUILD_RENDERER_DX11)
        add_subdirectory(modules/imgui_display_win32_dx11)
    endif()
    add_subdirectory(modules/imgui_fonts_stb)
    add_subdirectory(modules/imgui_fonts_freetype)
    add_subdirectory(modules/imgui_renderer_null)
    if(DISTIMGUI_BUILD_RENDERER_VULKAN)
        add_subdirectory(modules/imgui_renderer_vulkan)
        if(DISTIMGUI_BUILD_PLATFORM_GLFW)
            add_subdirectory(modules/imgui_display_glfw_vulkan)
        endif()
    endif()
    if(DISTIMGUI_BUILD_EXT)
        add_subdirectory(modules/imgui_ext_implot)
        add_subdirectory(modules/imgui_ext_implot3d)
    endif()
endif()

if(DISTIMGUI_BUILD_PLATFORM_GLFW AND NOT DISTIMGUI_MONOLITHIC)
    add_subdirectory(modules/imgui_platform_glfw)
endif()

if(DISTIMGUI_BUILD_RENDERER_GL3 AND NOT DISTIMGUI_MONOLITHIC)
    add_subdirectory(modules/imgui_renderer_gl3)
endif()

if(WIN32 AND NOT DISTIMGUI_MONOLITHIC)
    if(DISTIMGUI_BUILD_PLATFORM_WIN32)
        add_subdirectory(modules/imgui_platform_win32)
    endif()
    if(DISTIMGUI_BUILD_RENDERER_DX11)
        add_subdirectory(modules/imgui_renderer_dx11)
    endif()
endif()

add_subdirectory(modules/imgui_widgets_tunnel)
add_subdirectory(modules/imgui_custom_widgets)
add_subdirectory(src/host_services)
if(WIN32)
    add_subdirectory(src/broker)
    add_subdirectory(src/broker_client)
endif()
add_subdirectory(examples/plugin_isolated_gauge)
add_subdirectory(examples/plugin_isolated_renderer_record)
if(WIN32 AND DISTIMGUI_BUILD_RENDERER_GL3)
    add_subdirectory(examples/plugin_isolated_renderer_gl3)
    if(DISTIMGUI_BUILD_PLATFORM_GLFW)
        add_subdirectory(examples/plugin_isolated_display_glfw_gl3)
    endif()
endif()

distimgui_add_manifest()

enable_testing()

if(DISTIMGUI_BUILD_EXAMPLES AND DISTIMGUI_BUILD_PLATFORM_GLFW AND DISTIMGUI_BUILD_RENDERER_GL3)
    add_subdirectory(examples/demo_app)
    if(NOT DISTIMGUI_MONOLITHIC)
        add_subdirectory(examples/demo_display)
    endif()
endif()

if(WIN32 AND DISTIMGUI_BUILD_EXAMPLES AND DISTIMGUI_BUILD_DEMO_DX11
   AND DISTIMGUI_BUILD_PLATFORM_WIN32 AND DISTIMGUI_BUILD_RENDERER_DX11 AND NOT DISTIMGUI_MONOLITHIC)
    add_subdirectory(examples/demo_app_dx11)
endif()

# --- packaging: CMake package + CPack ---------------------------------------------------------
# V5/V6 link against imported plugin import libraries and the minimal profile drops a module, so
# those compositions are not packaged yet; see doc/04-variants and doc/08-risks.md.
set(DISTIMGUI_INSTALLABLE ON)
if(DISTIMGUI_V5 OR DISTIMGUI_V6 OR DISTIMGUI_PROFILE STREQUAL "minimal")
    set(DISTIMGUI_INSTALLABLE OFF)
endif()

if(DISTIMGUI_ENABLE_INSTALL AND DISTIMGUI_INSTALLABLE)
    get_property(DISTIMGUI_INSTALL_TARGETS GLOBAL PROPERTY DISTIMGUI_INSTALL_TARGETS)
    if(DISTIMGUI_INSTALL_TARGETS)
        install(TARGETS ${DISTIMGUI_INSTALL_TARGETS}
            EXPORT DistImguiTargets
            ARCHIVE DESTINATION lib
            RUNTIME DESTINATION bin
            LIBRARY DESTINATION lib)
        install(EXPORT DistImguiTargets
            NAMESPACE DistImgui::
            DESTINATION lib/cmake/DistImgui)

        include(CMakePackageConfigHelpers)
        set(DISTIMGUI_PACKAGE_NEEDS_GLFW ${DISTIMGUI_BUILD_PLATFORM_GLFW})
        set(DISTIMGUI_PACKAGE_NEEDS_OPENGL ${DISTIMGUI_BUILD_RENDERER_GL3})
        set(DISTIMGUI_PACKAGE_NEEDS_FREETYPE ON)
        configure_package_config_file(
            "${PROJECT_SOURCE_DIR}/cmake/DistImguiConfig.cmake.in"
            "${CMAKE_BINARY_DIR}/DistImguiConfig.cmake"
            INSTALL_DESTINATION lib/cmake/DistImgui)
        write_basic_package_version_file(
            "${CMAKE_BINARY_DIR}/DistImguiConfigVersion.cmake"
            VERSION ${PROJECT_VERSION}
            COMPATIBILITY SameMajorVersion
            ARCH_INDEPENDENT)
        install(FILES
            "${CMAKE_BINARY_DIR}/DistImguiConfig.cmake"
            "${CMAKE_BINARY_DIR}/DistImguiConfigVersion.cmake"
            DESTINATION lib/cmake/DistImgui)

        install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION .)
        install(DIRECTORY include/ DESTINATION include)
        install(DIRECTORY "${DISTIMGUI_IMGUI_DIR}/" DESTINATION include/third_party/imgui
            FILES_MATCHING PATTERN "*.h")
        install(DIRECTORY "${DISTIMGUI_IMPLOT_DIR}/" DESTINATION include/third_party/implot
            FILES_MATCHING PATTERN "*.h")
        install(DIRECTORY "${DISTIMGUI_IMPLOT3D_DIR}/" DESTINATION include/third_party/implot3d
            FILES_MATCHING PATTERN "*.h")

        set(CPACK_PACKAGE_NAME "distimgui-${DISTIMGUI_VARIANT_NAME}")
        set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
        set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Dear ImGui as independent functional modules")
        set(CPACK_GENERATOR "ZIP")
        set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
        include(CPack)
    endif()
endif()

# Convenience target: build and install the demo for every variant into exec/<variant>/.
add_custom_target(variants
    COMMAND ${CMAKE_COMMAND}
            -DSOURCE_DIR=${PROJECT_SOURCE_DIR}
            -DCURRENT_BINARY_DIR=${CMAKE_BINARY_DIR}
            -P ${PROJECT_SOURCE_DIR}/tools/build_variants.cmake
    COMMENT "distimgui: building demo variants into exec/"
    USES_TERMINAL
    VERBATIM)

enable_testing()

if(DISTIMGUI_BUILD_TESTS)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    add_subdirectory(tests/host)
    add_subdirectory(tests/tunnel_parity)
    add_subdirectory(tests/tunnel_custom)
    add_subdirectory(tests/module_identities)
    add_subdirectory(tests/header_contract)
    add_subdirectory(tests/isolated_plugin)
    add_subdirectory(tests/host_services_v5)
    add_subdirectory(tests/isolated_renderer)
    if(WIN32)
        add_subdirectory(tests/broker_gauge)
        add_subdirectory(tests/broker_crash)
        add_subdirectory(tests/broker_helper)
    endif()
    if(WIN32 AND DISTIMGUI_BUILD_RENDERER_GL3)
        add_subdirectory(tests/isolated_renderer_gl3)
        if(DISTIMGUI_BUILD_PLATFORM_GLFW)
            add_subdirectory(tests/isolated_display_glfw_gl3)
            add_subdirectory(tests/broker_display)
        endif()
    endif()
    distimgui_add_vendor_integrity_test()

    # Nothing that looks like a credential leaves this repository (agents/secrets.md).
    add_test(NAME no_secrets
        COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/scan_secrets.py"
                --root "${PROJECT_SOURCE_DIR}")

    # Documentation links must resolve and must not leave the project directory (agents/docs.md).
    add_test(NAME doc_links
        COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/check_links.py"
                --root "${PROJECT_SOURCE_DIR}")

    # Every binary of this composition must use the shared C runtime (doc/02-abi-contract.md 5).
    distimgui_add_shared_crt_test(shared_crt
        dist_imgui_test_host_stb dist_imgui_test_host_freetype
        dist_imgui imgui_runtime imgui_demo imgui_fonts_stb imgui_fonts_freetype
        imgui_renderer_null imgui_platform_glfw imgui_renderer_gl3
        imgui_platform_win32 imgui_renderer_dx11 imgui_ext_implot imgui_ext_implot3d)
endif()
