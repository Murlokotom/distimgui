# CMake helpers for distributed_imgui modules.
# See doc/02-abi-contract.md, doc/12-module-identity-and-compatibility.md and doc/05-build-system.md.

include_guard(GLOBAL)

# The ABI contract revision lives in the public header; a duplicate CMake variable would drift.
file(STRINGS "${PROJECT_SOURCE_DIR}/include/dist/distimgui_module.h" _distimgui_abi_define
     REGEX "^#define DISTIMGUI_ABI_VERSION[ \t]+[0-9]+")
string(REGEX MATCH "[0-9]+" DISTIMGUI_ABI_VERSION "${_distimgui_abi_define}")
if(NOT DISTIMGUI_ABI_VERSION)
    message(FATAL_ERROR "distimgui: cannot read DISTIMGUI_ABI_VERSION from include/dist/distimgui_module.h")
endif()

# --- third-party sources ---------------------------------------------------------------------
# Three independent roots (ADR 0014): a project may point them at its own checkouts instead of the
# vendored trees. `DISTIMGUI_VENDOR_MODE` decides how they are obtained.
set(DISTIMGUI_IMGUI_DIR "${PROJECT_SOURCE_DIR}/third_party/imgui" CACHE PATH "Dear ImGui tree")
set(DISTIMGUI_IMPLOT_DIR "${PROJECT_SOURCE_DIR}/third_party/implot" CACHE PATH "ImPlot tree")
set(DISTIMGUI_IMPLOT3D_DIR "${PROJECT_SOURCE_DIR}/third_party/implot3d" CACHE PATH "ImPlot3D tree")
# Sources are not committed (ADR 0017): the default fetches the pinned archives at configure time.
# `external` points the roots at an existing checkout, `vendored` reads third_party/ when a source
# archive of this project is shipped with the trees in place.
set(_distimgui_vendor_cache_default "$ENV{DISTIMGUI_VENDOR_CACHE}")
if(NOT _distimgui_vendor_cache_default)
    set(_distimgui_vendor_cache_default "${CMAKE_BINARY_DIR}/_vendor")
endif()
set(DISTIMGUI_VENDOR_CACHE "${_distimgui_vendor_cache_default}" CACHE PATH
    "Where downloaded third-party archives are cached")
set(DISTIMGUI_VENDOR_MODE "download" CACHE STRING "download | external | vendored")

# Compatibility this project declares for the versions of Dear ImGui it is tested against.
# The matrix in tools/verify_compat.cmake proves the range; do not widen it without running it.
set(DISTIMGUI_IMGUI_MIN 19210 CACHE STRING "Minimum IMGUI_VERSION_NUM the sources support")
set(DISTIMGUI_IMGUI_MAX 19399 CACHE STRING "Maximum IMGUI_VERSION_NUM the sources support")

# Build standard (ADR 0015). The public contract only requires C++11; the default is 20.
set(DISTIMGUI_CXX_STANDARD 20 CACHE STRING "C++ standard used to build the modules (11, 14, 17, 20)")

# --- vendor acquisition (ADR 0014) ------------------------------------------------------------
# vendored : third_party/**, byte-identical to the pinned tag, verified by vendor_integrity
# external : the caller points the three roots at its own checkouts
# download : the pinned archives are fetched at configure time into <build>/_vendor
function(distimgui_fetch_vendor lib out_dir)
    string(TOUPPER "${lib}" _upper)
    set(_url "${DISTIMGUI_VENDOR_${_upper}_URL}")
    set(_hash "${DISTIMGUI_VENDOR_${_upper}_SHA256}")
    if(NOT _url OR NOT _hash)
        message(FATAL_ERROR "distimgui: no pin for ${lib} in cmake/vendor_pins.cmake")
    endif()

    set(_cache "${DISTIMGUI_VENDOR_CACHE}/${lib}")
    set(_zip "${_cache}/${lib}.zip")
    file(MAKE_DIRECTORY "${_cache}")

    set(_download TRUE)
    if(EXISTS "${_zip}")
        file(SHA256 "${_zip}" _existing)
        if(_existing STREQUAL _hash)
            set(_download FALSE)
        endif()
    endif()
    if(_download)
        message(STATUS "distimgui: downloading ${lib}: ${_url}")
        file(DOWNLOAD "${_url}" "${_zip}" EXPECTED_HASH "SHA256=${_hash}" STATUS _status TLS_VERIFY ON)
        list(GET _status 0 _code)
        list(GET _status 1 _message)
        if(NOT _code EQUAL 0)
            message(FATAL_ERROR "distimgui: cannot download ${lib}: ${_message}")
        endif()
    endif()

    set(_src "${_cache}/src")
    if(NOT EXISTS "${_src}/.extracted")
        file(MAKE_DIRECTORY "${_src}")
        file(ARCHIVE_EXTRACT INPUT "${_zip}" DESTINATION "${_src}")
        file(WRITE "${_src}/.extracted" "1\n")
    endif()

    file(GLOB _candidates LIST_DIRECTORIES true "${_src}/*")
    set(_root "")
    foreach(_candidate IN LISTS _candidates)
        if(IS_DIRECTORY "${_candidate}")
            set(_root "${_candidate}")
        endif()
    endforeach()
    if(NOT _root)
        message(FATAL_ERROR "distimgui: the ${lib} archive has no root directory")
    endif()
    set(${out_dir} "${_root}" PARENT_SCOPE)
endfunction()

if(DISTIMGUI_VENDOR_MODE STREQUAL "download")
    include("${PROJECT_SOURCE_DIR}/cmake/vendor_pins.cmake")
    distimgui_fetch_vendor(imgui _imgui_root)
    distimgui_fetch_vendor(implot _implot_root)
    distimgui_fetch_vendor(implot3d _implot3d_root)
    set(DISTIMGUI_IMGUI_DIR "${_imgui_root}" CACHE PATH "Dear ImGui tree" FORCE)
    set(DISTIMGUI_IMPLOT_DIR "${_implot_root}" CACHE PATH "ImPlot tree" FORCE)
    set(DISTIMGUI_IMPLOT3D_DIR "${_implot3d_root}" CACHE PATH "ImPlot3D tree" FORCE)
elseif(DISTIMGUI_VENDOR_MODE STREQUAL "external")
    foreach(_pair "IMGUI;imgui.h" "IMPLOT;implot.h" "IMPLOT3D;implot3d.h")
        list(GET _pair 0 _key)
        list(GET _pair 1 _header)
        if(NOT EXISTS "${DISTIMGUI_${_key}_DIR}/${_header}")
            message(FATAL_ERROR "distimgui: DISTIMGUI_VENDOR_MODE=external but "
                                "DISTIMGUI_${_key}_DIR does not contain ${_header}")
        endif()
    endforeach()
elseif(DISTIMGUI_VENDOR_MODE STREQUAL "vendored")
    if(NOT EXISTS "${DISTIMGUI_IMGUI_DIR}/imgui.h")
        # A build tree configured before ADR 0017 caches `vendored`; the trees are gone since.
        message(STATUS "distimgui: vendored trees are absent, falling back to download (ADR 0017)")
        set(DISTIMGUI_VENDOR_MODE "download" CACHE STRING "download | external | vendored" FORCE)
        include("${PROJECT_SOURCE_DIR}/cmake/vendor_pins.cmake")
        distimgui_fetch_vendor(imgui _imgui_root)
        distimgui_fetch_vendor(implot _implot_root)
        distimgui_fetch_vendor(implot3d _implot3d_root)
        set(DISTIMGUI_IMGUI_DIR "${_imgui_root}" CACHE PATH "Dear ImGui tree" FORCE)
        set(DISTIMGUI_IMPLOT_DIR "${_implot_root}" CACHE PATH "ImPlot tree" FORCE)
        set(DISTIMGUI_IMPLOT3D_DIR "${_implot3d_root}" CACHE PATH "ImPlot3D tree" FORCE)
    endif()
else()
    message(FATAL_ERROR "distimgui: DISTIMGUI_VENDOR_MODE must be download, external or vendored")
endif()

# The former single root, kept as an alias so old command lines keep working.
if(DEFINED DISTIMGUI_VENDOR_DIR AND NOT DISTIMGUI_VENDOR_DIR STREQUAL "${PROJECT_SOURCE_DIR}/third_party/imgui")
    set(DISTIMGUI_IMGUI_DIR "${DISTIMGUI_VENDOR_DIR}" CACHE PATH "Dear ImGui tree" FORCE)
endif()
set(DISTIMGUI_VENDOR_DIR "${DISTIMGUI_IMGUI_DIR}")

# Reads IMGUI_VERSION_NUM from the header, so the declared range and the build cannot drift.
function(distimgui_read_imgui_version out_value)
    file(STRINGS "${DISTIMGUI_IMGUI_DIR}/imgui.h" _line REGEX "^#define IMGUI_VERSION_NUM[ \t]+[0-9]+")
    string(REGEX MATCH "[0-9]+" _version "${_line}")
    if(NOT _version)
        message(FATAL_ERROR "distimgui: cannot read IMGUI_VERSION_NUM from ${DISTIMGUI_IMGUI_DIR}/imgui.h")
    endif()
    set(${out_value} "${_version}" PARENT_SCOPE)
endfunction()

# --- ABI hash ---------------------------------------------------------------------------------
# Computes the ABI hash from header bytes plus the build profile and generates the implementation of
# distimgui_abi_hash(), distimgui_imgui_version() and distimgui_host_features().
# Inputs are fixed by doc/02-abi-contract.md section 7.
function(distimgui_compute_abi_hash)
    distimgui_read_imgui_version(_imgui_version)

    set(_inputs
        "${DISTIMGUI_IMGUI_DIR}/imgui.h"
        "${DISTIMGUI_IMGUI_DIR}/imconfig.h"
        "${DISTIMGUI_IMGUI_DIR}/imgui_internal.h"
    )

    set(_dir "${CMAKE_BINARY_DIR}/generated")
    file(MAKE_DIRECTORY "${_dir}")
    set(_blob "${_dir}/abi_input.bin")
    file(REMOVE "${_blob}")

    string(CONCAT _profile
        "DISTIMGUI_ABI_VERSION=${DISTIMGUI_ABI_VERSION}"
        ";IMGUI_BRANCH=docking"
        ";IMGUI_VERSION_NUM=${_imgui_version}"
        ";CXX_STANDARD=${DISTIMGUI_CXX_STANDARD}"
        ";POINTER_SIZE=${CMAKE_SIZEOF_VOID_P}"
        ";CXX_ABI=itanium")

    foreach(_input IN LISTS _inputs)
        if(NOT EXISTS "${_input}")
            message(FATAL_ERROR "distimgui: ABI hash input missing: ${_input}")
        endif()
        file(READ "${_input}" _content)
        file(APPEND "${_blob}" "${_content}")
    endforeach()
    file(APPEND "${_blob}" "\n${_profile}\n")

    file(SHA256 "${_blob}" _hash)

    set(_source "${_dir}/distimgui_abi_hash.cpp")
    file(WRITE "${_source}"
        "// GENERATED by cmake/DistImguiModule.cmake - do not edit.\n"
        "#include \"imgui.h\"\n"
        "#include \"dist/distimgui_module.h\"\n"
        "namespace\n"
        "{\n"
        "const char* const kAbiHash = \"${_hash}\";\n"
        "const char* const kBuildProfile = \"${_profile}\";\n"
        "} // namespace\n"
        "extern \"C\" const char* distimgui_abi_hash(void) { return kAbiHash; }\n"
        "extern \"C\" uint32_t distimgui_abi_version(void) { return DISTIMGUI_ABI_VERSION; }\n"
        "extern \"C\" const char* distimgui_build_profile(void) { return kBuildProfile; }\n"
        "extern \"C\" uint32_t distimgui_imgui_version(void) { return IMGUI_VERSION_NUM; }\n"
        "extern \"C\" uint32_t distimgui_host_features(void)\n"
        "{\n"
        "    uint32_t features = 0;\n"
        "#if defined(IMGUI_HAS_DOCK)\n"
        "    features |= DISTIMGUI_FEATURE_DOCKING;\n"
        "#endif\n"
        "#if defined(IMGUI_HAS_VIEWPORT)\n"
        "    features |= DISTIMGUI_FEATURE_VIEWPORTS;\n"
        "#endif\n"
        "#if !defined(IMGUI_DISABLE_OBSOLETE_FUNCTIONS)\n"
        "    features |= DISTIMGUI_FEATURE_OBSOLETE_API;\n"
        "#endif\n"
        "#if !defined(IMGUI_DISABLE_DEMO_WINDOWS)\n"
        "    features |= DISTIMGUI_FEATURE_DEMO;\n"
        "#endif\n"
        "#if defined(IMGUI_ENABLE_FREETYPE)\n"
        "    features |= DISTIMGUI_FEATURE_FREETYPE;\n"
        "#endif\n"
        "    return features;\n"
        "}\n")

    set(DISTIMGUI_ABI_HASH "${_hash}" PARENT_SCOPE)
    set(DISTIMGUI_ABI_HASH_SOURCE "${_source}" PARENT_SCOPE)
    set(DISTIMGUI_IMGUI_VERSION "${_imgui_version}" PARENT_SCOPE)
    message(STATUS "distimgui: ABI hash ${_hash} (Dear ImGui ${_imgui_version})")
endfunction()

# --- feature bits -----------------------------------------------------------------------------
function(_distimgui_feature_bits out_bits spec)
    set(_bits 0)
    if(spec)
        string(REPLACE "+" ";" _names "${spec}")
        foreach(_name IN LISTS _names)
            if(_name STREQUAL "docking")
                math(EXPR _bits "${_bits} | 1")
            elseif(_name STREQUAL "viewports")
                math(EXPR _bits "${_bits} | 2")
            elseif(_name STREQUAL "obsolete_api")
                math(EXPR _bits "${_bits} | 4")
            elseif(_name STREQUAL "demo")
                math(EXPR _bits "${_bits} | 8")
            elseif(_name STREQUAL "freetype")
                math(EXPR _bits "${_bits} | 16")
            elseif(_name STREQUAL "-" OR _name STREQUAL "")
                # no requirement
            else()
                message(FATAL_ERROR "distimgui: unknown compatibility feature '${_name}'")
            endif()
        endforeach()
    endif()
    set(${out_bits} ${_bits} PARENT_SCOPE)
endfunction()

# --- module registration ----------------------------------------------------------------------
# Registers a module target with the common contract:
#   - identity: module id, display name, version, capabilities (ADR 0013)
#   - compatibility: declared ranges, enforced at compile time by a generated header
#   - warnings for our code, silence for vendored code, vendored imgui headers as SYSTEM
#   - links dist_imgui_abi and generates distimgui_info_<target>()
#
# COMPAT entries are "dependency:min:max:api_min:api_max:requires:forbids" where requires/forbids
# are '+' separated feature names (docking, viewports, obsolete_api, demo, freetype).
function(distimgui_add_module target)
    cmake_parse_arguments(M ""
        "NAME;TYPE;MODULE_ID;DISPLAY_NAME;MODULE_VERSION"
        "SOURCES;PUBLIC_LIBS;PRIVATE_LIBS;DEFINES;COMPAT;CAPABILITIES"
        ${ARGN})

    if(NOT M_NAME)
        set(M_NAME "${target}")
    endif()
    if(NOT M_TYPE)
        set(M_TYPE STATIC)
    endif()
    if(NOT M_MODULE_ID)
        # imgui_renderer_gl3 -> distimgui.renderer.gl3
        string(REGEX REPLACE "^(imgui_|dist_imgui_)" "" _id_suffix "${M_NAME}")
        string(REPLACE "_" "." _id_suffix "${_id_suffix}")
        set(M_MODULE_ID "distimgui.${_id_suffix}")
    endif()
    if(NOT M_DISPLAY_NAME)
        set(M_DISPLAY_NAME "${M_NAME}")
    endif()
    if(NOT M_MODULE_VERSION)
        set(M_MODULE_VERSION "${PROJECT_VERSION}")
    endif()
    if(NOT M_COMPAT)
        set(M_COMPAT
            "imgui:${DISTIMGUI_IMGUI_MIN}:${DISTIMGUI_IMGUI_MAX}:${DISTIMGUI_ABI_VERSION}:${DISTIMGUI_ABI_VERSION}:docking:")
    endif()

    add_library(${target} ${M_TYPE} ${M_SOURCES})

    if(M_TYPE STREQUAL "SHARED")
        # Export everything, import through auto-import (doc/02-abi-contract.md section 4).
        if(WIN32)
            target_link_options(${target} PRIVATE
                -Wl,--export-all-symbols
                -Wl,--enable-runtime-pseudo-reloc)
        endif()
        set_target_properties(${target} PROPERTIES
            CXX_VISIBILITY_PRESET default
            VISIBILITY_INLINES_HIDDEN OFF)
    endif()

    target_include_directories(${target} PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>)
    target_include_directories(${target} SYSTEM PUBLIC
        $<BUILD_INTERFACE:${DISTIMGUI_IMGUI_DIR}>
        $<INSTALL_INTERFACE:include/third_party/imgui>)

    # The interface requires C++11; the build uses the configured standard.
    target_compile_features(${target} PUBLIC cxx_std_11)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
        CXX_STANDARD_REQUIRED ON)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(${target} PRIVATE ${M_DEFINES})
    target_compile_definitions(${target} PRIVATE
        DISTIMGUI_CXX_STANDARD_VALUE=${DISTIMGUI_CXX_STANDARD})
    if(DISTIMGUI_PROFILE STREQUAL "minimal")
        # A compile-time profile: the switch affects the header surface, and the ABI hash covers it
        # through the imgui headers.
        target_compile_definitions(${target} PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
    endif()
    target_link_libraries(${target}
        PUBLIC ${M_PUBLIC_LIBS}
        PRIVATE ${M_PRIVATE_LIBS} dist_imgui_abi)

    # Vendored sources are not ours: compile them without our warning policy.
    foreach(_source IN LISTS M_SOURCES)
        if(_source MATCHES "third_party")
            set_source_files_properties("${_source}" PROPERTIES COMPILE_OPTIONS "-w")
        endif()
    endforeach()

    set(_compat_header "${CMAKE_CURRENT_BINARY_DIR}/${target}_compat.h")
    set(_compat_lines "// GENERATED by cmake/DistImguiModule.cmake - do not edit.\n// Declared compatibility of ${M_MODULE_ID}; a violation is a compile error.\n#pragma once\n")
    set(_compat_entries "")
    set(_needs_imgui FALSE)
    foreach(_spec IN LISTS M_COMPAT)
        string(REPLACE ":" ";" _parts "${_spec}")
        list(GET _parts 0 _dep)
        list(GET _parts 1 _min)
        list(GET _parts 2 _max)
        list(GET _parts 3 _api_min)
        list(GET _parts 4 _api_max)
        list(GET _parts 5 _requires)
        list(GET _parts 6 _forbids)
        _distimgui_feature_bits(_requires_bits "${_requires}")
        _distimgui_feature_bits(_forbids_bits "${_forbids}")
        string(APPEND _compat_entries
            "    {\"${_dep}\", ${_min}u, ${_max}u, ${_api_min}u, ${_api_max}u, ${_requires_bits}u, ${_forbids_bits}u},\n")
        if(_dep STREQUAL "imgui")
            set(_needs_imgui TRUE)
            string(APPEND _compat_lines
                "#if IMGUI_VERSION_NUM < ${_min} || IMGUI_VERSION_NUM > ${_max}\n"
                "#error \"${M_MODULE_ID} supports Dear ImGui IMGUI_VERSION_NUM ${_min}..${_max}; this build uses a different version\"\n"
                "#endif\n")
            if(_requires_bits GREATER 0)
                math(EXPR _docking_bit "${_requires_bits} & 1")
                if(_docking_bit GREATER 0)
                    string(APPEND _compat_lines
                        "#if !defined(IMGUI_HAS_DOCK)\n"
                        "#error \"${M_MODULE_ID} requires the docking branch of Dear ImGui\"\n"
                        "#endif\n")
                endif()
                math(EXPR _obsolete_bit "${_requires_bits} & 4")
                if(_obsolete_bit GREATER 0)
                    string(APPEND _compat_lines
                        "#if defined(IMGUI_DISABLE_OBSOLETE_FUNCTIONS)\n"
                        "#error \"${M_MODULE_ID} requires the obsolete API to be available\"\n"
                        "#endif\n")
                endif()
                math(EXPR _forbids_obsolete "${_forbids_bits} & 4")
                if(_forbids_obsolete GREATER 0)
                    string(APPEND _compat_lines
                        "#if !defined(IMGUI_DISABLE_OBSOLETE_FUNCTIONS)\n"
                        "#error \"${M_MODULE_ID} forbids the obsolete API\"\n"
                        "#endif\n")
                endif()
            endif()
        endif()
        if(_dep STREQUAL "distimgui")
            string(APPEND _compat_lines
                "#if DISTIMGUI_ABI_VERSION < ${_api_min} || DISTIMGUI_ABI_VERSION > ${_api_max}\n"
                "#error \"${M_MODULE_ID} requires ABI contract ${_api_min}..${_api_max}\"\n"
                "#endif\n")
        endif()
    endforeach()
    if(_needs_imgui)
        set(_compat_lines "#include \"imgui.h\"\n${_compat_lines}")
    endif()
    file(WRITE "${_compat_header}" "${_compat_lines}")

    set(_capability_lines "")
    set(_capability_rows "")
    foreach(_capability IN LISTS M_CAPABILITIES)
        string(FIND "${_capability}" "=" _equals)
        if(_equals LESS 0)
            message(FATAL_ERROR "distimgui: capability '${_capability}' must be key=value")
        endif()
        string(SUBSTRING "${_capability}" 0 ${_equals} _key)
        math(EXPR _value_start "${_equals} + 1")
        string(SUBSTRING "${_capability}" ${_value_start} -1 _value)
        string(APPEND _capability_rows "    {\"${_key}\", \"${_value}\"},\n")
    endforeach()

    if(NOT _capability_rows)
        # A zero-size array is not standard C++; the count stays 0 so the row is never read.
        set(_capability_rows "    {nullptr, nullptr},\n")
    endif()

    set(_info "${CMAKE_CURRENT_BINARY_DIR}/${target}_info.cpp")
    # A shared module is found by the loader under a fixed name, so its identity does not depend on
    # the file name either (ADR 0013).
    set(_identity_export "")
    if(M_TYPE STREQUAL "SHARED")
        # One string, not a list: the content is interpolated into a single file(WRITE) argument.
        string(CONCAT _identity_export
            "\nextern \"C\" const distimgui_module_info* distimgui_module_identity(void)\n"
            "{\n"
            "    return distimgui_info_${target}();\n"
            "}\n")
    endif()
    set(_capability_count 0)
    if(M_CAPABILITIES)
        list(LENGTH M_CAPABILITIES _capability_count)
    endif()
    file(WRITE "${_info}"
        "// GENERATED by cmake/DistImguiModule.cmake - do not edit.\n"
        "#include \"${target}_compat.h\"\n"
        "#include \"dist/distimgui_module.h\"\n"
        "\n"
        "namespace\n"
        "{\n"
        "#if defined(__clang__)\n"
        "const char* const kCompiler = \"clang \" __clang_version__;\n"
        "#elif defined(__GNUC__)\n"
        "const char* const kCompiler = \"gcc \" __VERSION__;\n"
        "#else\n"
        "const char* const kCompiler = \"unknown\";\n"
        "#endif\n"
        "const distimgui_compat kCompat[] = {\n${_compat_entries}};\n"
        "const distimgui_capability kCapabilities[] = {\n${_capability_rows}};\n"
        "\n"
        "uint32_t BuildFlags()\n"
        "{\n"
        "    uint32_t flags = 0;\n"
        "#if defined(DISTIMGUI_MODULE_SHARED)\n"
        "    flags |= DISTIMGUI_BUILD_SHARED;\n"
        "#endif\n"
        "#if !defined(NDEBUG)\n"
        "    flags |= DISTIMGUI_BUILD_DEBUG;\n"
        "#endif\n"
        "#if UINTPTR_MAX <= 0xFFFFFFFFu\n"
        "    flags |= DISTIMGUI_BUILD_32BIT;\n"
        "#endif\n"
        "    return flags;\n"
        "}\n"
        "\n"
        "distimgui_module_info BuildInfo()\n"
        "{\n"
        "    distimgui_module_info info = {};\n"
        "    info.struct_size = sizeof(info);\n"
        "    info.module_id = \"${M_MODULE_ID}\";\n"
        "    info.display_name = \"${M_DISPLAY_NAME}\";\n"
        "    info.module_version = \"${M_MODULE_VERSION}\";\n"
        "    info.builder = \"distimgui\";\n"
        "    info.abi_hash = distimgui_abi_hash();\n"
        "    info.abi_version = DISTIMGUI_ABI_VERSION;\n"
        "    info.built_imgui_version = distimgui_imgui_version();\n"
        "    info.build_flags = BuildFlags();\n"
        "    info.cxx_standard = DISTIMGUI_CXX_STANDARD_VALUE;\n"
        "    info.compiler = kCompiler;\n"
        "    info.compat = kCompat;\n"
        "    info.compat_count = static_cast<uint32_t>(sizeof(kCompat) / sizeof(kCompat[0]));\n"
        "    info.capabilities = kCapabilities;\n"
        "    info.capability_count = ${_capability_count}u;\n"
        "    return info;\n"
        "}\n"
        "} // namespace\n"
        "\n"
        "extern \"C\" const distimgui_module_info* distimgui_info_${target}(void)\n"
        "{\n"
        "    static const distimgui_module_info info = BuildInfo();\n"
        "    return &info;\n"
        "}\n"
        "${_identity_export}")
    target_sources(${target} PRIVATE "${_info}")
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    if(M_TYPE STREQUAL "SHARED")
        target_compile_definitions(${target} PRIVATE DISTIMGUI_MODULE_SHARED)
    endif()

    set_property(GLOBAL APPEND PROPERTY DISTIMGUI_MODULE_INFO_SYMBOLS "distimgui_info_${target}")
    set_property(GLOBAL APPEND PROPERTY DISTIMGUI_MODULE_INFO_TARGETS "${target}")

    if(DISTIMGUI_ENABLE_INSTALL)
        set_property(GLOBAL APPEND PROPERTY DISTIMGUI_INSTALL_TARGETS ${target})
    endif()
endfunction()

# Adds an extra module info function to a target that packages several modules
# (used by the monolithic bundle). suffix becomes distimgui_info_<suffix>().
function(distimgui_add_module_info target suffix module_name)
    string(REGEX REPLACE "^(imgui_|dist_imgui_)" "" _id_suffix "${suffix}")
    string(REPLACE "_" "." _id_suffix "${_id_suffix}")
    set(_info "${CMAKE_CURRENT_BINARY_DIR}/${target}_info_${suffix}.cpp")
    file(WRITE "${_info}"
        "// GENERATED by cmake/DistImguiModule.cmake - do not edit.\n"
        "#include \"dist/distimgui_module.h\"\n"
        "namespace\n"
        "{\n"
        "const distimgui_compat kCompat[] = {\n"
        "    {\"imgui\", ${DISTIMGUI_IMGUI_MIN}u, ${DISTIMGUI_IMGUI_MAX}u, ${DISTIMGUI_ABI_VERSION}u, "
        "${DISTIMGUI_ABI_VERSION}u, 1u, 0u},\n"
        "};\n"
        "distimgui_module_info BuildInfo()\n"
        "{\n"
        "    distimgui_module_info info = {};\n"
        "    info.struct_size = sizeof(info);\n"
        "    info.module_id = \"distimgui.${_id_suffix}\";\n"
        "    info.display_name = \"${module_name}\";\n"
        "    info.module_version = \"${PROJECT_VERSION}\";\n"
        "    info.builder = \"distimgui\";\n"
        "    info.abi_hash = distimgui_abi_hash();\n"
        "    info.abi_version = DISTIMGUI_ABI_VERSION;\n"
        "    info.built_imgui_version = distimgui_imgui_version();\n"
        "    info.build_flags = DISTIMGUI_BUILD_SHARED;\n"
        "    info.cxx_standard = ${DISTIMGUI_CXX_STANDARD};\n"
        "    info.compiler = \"bundle\";\n"
        "    info.compat = kCompat;\n"
        "    info.compat_count = 1u;\n"
        "    return info;\n"
        "}\n"
        "} // namespace\n"
        "\n"
        "extern \"C\" const distimgui_module_info* distimgui_info_${suffix}(void)\n"
        "{\n"
        "    static const distimgui_module_info info = BuildInfo();\n"
        "    return &info;\n"
        "}\n")
    target_sources(${target} PRIVATE "${_info}")
    set_property(GLOBAL APPEND PROPERTY DISTIMGUI_MODULE_INFO_SYMBOLS "distimgui_info_${suffix}")
    set_property(GLOBAL APPEND PROPERTY DISTIMGUI_MODULE_INFO_TARGETS "${target}")
endfunction()

# Builds an isolated plugin (ADR 0018): a shared library that must not link or import anything from
# the host. It links no import library, no dist_imgui_abi and no Dear ImGui; on PE every symbol must
# resolve inside the plugin or in system DLLs (--no-undefined), on ELF the same is enforced with
# -z defs and hidden visibility plus one explicitly exported entry point. By default the C++ runtime
# is linked statically so the plugin does not depend on the host's libstdc++/libgcc.
function(distimgui_add_isolated_plugin target)
    cmake_parse_arguments(P "" "STATIC_RUNTIME" "SOURCES;INCLUDE_DIRS;DEFINES" ${ARGN})
    add_library(${target} SHARED ${P_SOURCES})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/include" ${P_INCLUDE_DIRS})
    target_compile_features(${target} PRIVATE cxx_std_11)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
        CXX_STANDARD_REQUIRED ON
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(${target} PRIVATE ${P_DEFINES})
    if(WIN32)
        target_link_options(${target} PRIVATE -Wl,--no-undefined -Wl,--export-all-symbols
            -Wl,--enable-runtime-pseudo-reloc)
    else()
        target_link_options(${target} PRIVATE -Wl,-z,defs)
    endif()
    if(NOT P_STATIC_RUNTIME STREQUAL "OFF")
        target_link_options(${target} PRIVATE -static-libgcc -static-libstdc++)
    endif()
    set_property(GLOBAL APPEND PROPERTY DISTIMGUI_ISOLATED_PLUGIN_TARGETS ${target})
endfunction()

# Identity for a plugin built against the host's runtime (V5/V6/S8-3): the module imports
# distimgui_abi_* from the executable, so it can build a full info structure and the well-known
# identity symbol without a static link to the project.
function(distimgui_generate_plugin_identity target)
    string(REGEX REPLACE "^(imgui_|dist_imgui_)" "" _id "${target}")
    string(REPLACE "_" "." _id "${_id}")

    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/${target}_compat.h"
        "// GENERATED by cmake/DistImguiModule.cmake - do not edit.\n"
        "#pragma once\n"
        "#include \"imgui.h\"\n"
        "#if IMGUI_VERSION_NUM < ${DISTIMGUI_IMGUI_MIN} || IMGUI_VERSION_NUM > ${DISTIMGUI_IMGUI_MAX}\n"
        "#error \"plugin ${target} supports a different Dear ImGui version\"\n"
        "#endif\n")

    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/${target}_info.cpp"
        "// GENERATED by cmake/DistImguiModule.cmake - do not edit.\n"
        "#include \"${target}_compat.h\"\n"
        "#include \"dist/distimgui_module.h\"\n"
        "namespace\n"
        "{\n"
        "const distimgui_compat kCompat[] = {\n"
        "    {\"imgui\", ${DISTIMGUI_IMGUI_MIN}u, ${DISTIMGUI_IMGUI_MAX}u, ${DISTIMGUI_ABI_VERSION}u, "
        "${DISTIMGUI_ABI_VERSION}u, 1u, 0u},\n"
        "};\n"
        "distimgui_module_info BuildInfo()\n"
        "{\n"
        "    distimgui_module_info info = {};\n"
        "    info.struct_size = sizeof(info);\n"
        "    info.module_id = \"distimgui.${_id}\";\n"
        "    info.display_name = \"${target}\";\n"
        "    info.module_version = \"${PROJECT_VERSION}\";\n"
        "    info.builder = \"distimgui\";\n"
        "    info.abi_hash = distimgui_abi_hash();\n"
        "    info.abi_version = DISTIMGUI_ABI_VERSION;\n"
        "    info.built_imgui_version = IMGUI_VERSION_NUM;\n"
        "    info.build_flags = DISTIMGUI_BUILD_SHARED;\n"
        "    info.cxx_standard = ${DISTIMGUI_CXX_STANDARD};\n"
        "    info.compiler = \"plugin\";\n"
        "    info.compat = kCompat;\n"
        "    info.compat_count = 1u;\n"
        "    return info;\n"
        "}\n"
        "} // namespace\n"
        "\n"
        "extern \"C\" const distimgui_module_info* distimgui_info_${target}(void)\n"
        "{\n"
        "    static const distimgui_module_info info = BuildInfo();\n"
        "    return &info;\n"
        "}\n"
        "extern \"C\" const distimgui_module_info* distimgui_module_identity(void)\n"
        "{\n"
        "    return distimgui_info_${target}();\n"
        "}\n")

    target_sources(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/${target}_info.cpp")
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
endfunction()

# Builds dist_imgui_manifest: a table of every module info function in this composition, so an
# application (and the identity test) can enumerate what it actually contains.
function(distimgui_add_manifest)
    get_property(_symbols GLOBAL PROPERTY DISTIMGUI_MODULE_INFO_SYMBOLS)
    get_property(_targets GLOBAL PROPERTY DISTIMGUI_MODULE_INFO_TARGETS)
    if(NOT _symbols)
        message(WARNING "distimgui: no modules registered, the manifest is empty")
    endif()
    list(REMOVE_DUPLICATES _symbols)
    if(_targets)
        list(REMOVE_DUPLICATES _targets)
    endif()

    set(_dir "${CMAKE_BINARY_DIR}/generated/include/dist")
    file(MAKE_DIRECTORY "${_dir}")

    file(WRITE "${_dir}/distimgui_manifest.h"
        "// GENERATED by cmake/DistImguiModule.cmake - do not edit.\n"
        "#pragma once\n"
        "#include \"dist/distimgui_module.h\"\n"
        "#ifdef __cplusplus\nextern \"C\"\n{\n#endif\n"
        "uint32_t distimgui_manifest_count(void);\n"
        "const distimgui_module_info* distimgui_manifest_at(uint32_t index);\n"
        "const distimgui_module_info* distimgui_manifest_by_id(const char* module_id);\n"
        "#ifdef __cplusplus\n}\n#endif\n")

    set(_declarations "")
    set(_entries "")
    foreach(_symbol IN LISTS _symbols)
        string(APPEND _declarations "extern \"C\" const distimgui_module_info* ${_symbol}(void);\n")
        string(APPEND _entries "    ${_symbol}(),\n")
    endforeach()

    file(WRITE "${CMAKE_BINARY_DIR}/generated/distimgui_manifest.cpp"
        "// GENERATED by cmake/DistImguiModule.cmake - do not edit.\n"
        "#include \"dist/distimgui_manifest.h\"\n"
        "#include <cstring>\n"
        "\n"
        "${_declarations}"
        "namespace\n{\n"
        "const distimgui_module_info* const kModules[] = {\n${_entries}};\n"
        "} // namespace\n"
        "\n"
        "extern \"C\" uint32_t distimgui_manifest_count(void)\n"
        "{\n"
        "    return static_cast<uint32_t>(sizeof(kModules) / sizeof(kModules[0]));\n"
        "}\n"
        "\n"
        "extern \"C\" const distimgui_module_info* distimgui_manifest_at(uint32_t index)\n"
        "{\n"
        "    return index < distimgui_manifest_count() ? kModules[index] : nullptr;\n"
        "}\n"
        "\n"
        "extern \"C\" const distimgui_module_info* distimgui_manifest_by_id(const char* module_id)\n"
        "{\n"
        "    if (module_id == nullptr) { return nullptr; }\n"
        "    for (uint32_t i = 0; i < distimgui_manifest_count(); i++)\n"
        "    {\n"
        "        if (std::strcmp(kModules[i]->module_id, module_id) == 0) { return kModules[i]; }\n"
        "    }\n"
        "    return nullptr;\n"
        "}\n")

    add_library(dist_imgui_manifest STATIC "${CMAKE_BINARY_DIR}/generated/distimgui_manifest.cpp")
    target_include_directories(dist_imgui_manifest PUBLIC
        "${CMAKE_BINARY_DIR}/generated/include"
        "${PROJECT_SOURCE_DIR}/include")
    target_compile_features(dist_imgui_manifest PUBLIC cxx_std_11)
    set_target_properties(dist_imgui_manifest PROPERTIES
        CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
        CXX_STANDARD_REQUIRED ON)
    target_compile_options(dist_imgui_manifest PRIVATE -Wall -Wextra -Wpedantic)
    if(_targets)
        target_link_libraries(dist_imgui_manifest INTERFACE ${_targets})
    endif()
    target_link_libraries(dist_imgui_manifest INTERFACE dist_imgui_abi)
endfunction()

# Copies the shared libraries listed in ARGN next to `target` so the Windows loader finds them.
# Static targets are ignored, so the same call works in every variant.
function(distimgui_copy_runtime_dlls target)
    if(NOT WIN32)
        return()
    endif()
    foreach(_dependency IN LISTS ARGN)
        if(TARGET ${_dependency})
            get_target_property(_type ${_dependency} TYPE)
            if(_type STREQUAL "SHARED_LIBRARY")
                add_custom_command(TARGET ${target} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                            $<TARGET_FILE:${_dependency}> $<TARGET_FILE_DIR:${target}>
                    VERBATIM)
            endif()
        endif()
    endforeach()
endfunction()

# Verifies that the vendored trees are byte-identical to vendor.lock (ADR 0014).
function(distimgui_add_vendor_integrity_test)
    if(NOT DISTIMGUI_VENDOR_MODE STREQUAL "vendored")
        return()
    endif()
    add_test(NAME vendor_integrity
        COMMAND ${CMAKE_COMMAND}
            "-DVENDOR_DIR=${PROJECT_SOURCE_DIR}/third_party"
            "-DLOCK=${PROJECT_SOURCE_DIR}/third_party/vendor.lock"
            -P "${PROJECT_SOURCE_DIR}/cmake/check_vendor.cmake")
endfunction()

# Registers a CTest that verifies the shared-CRT rule for the binaries produced by this
# configuration. The script walks the build tree instead of receiving generator expressions, which
# CTest does not expand reliably inside -D arguments.
function(distimgui_add_shared_crt_test name)
    if(CMAKE_OBJDUMP)
        set(_objdump "${CMAKE_OBJDUMP}")
    else()
        set(_objdump objdump)
    endif()

    # Isolated plugins are exempt: they use their own C++ runtime by design (ADR 0018).
    get_property(_isolated GLOBAL PROPERTY DISTIMGUI_ISOLATED_PLUGIN_TARGETS)
    set(_exempt "")
    foreach(_plugin IN LISTS _isolated)
        if(TARGET ${_plugin})
            if(_exempt STREQUAL "")
                set(_exempt "$<TARGET_FILE:${_plugin}>")
            else()
                set(_exempt "${_exempt}|$<TARGET_FILE:${_plugin}>")
            endif()
        endif()
    endforeach()

    add_test(NAME ${name}
        COMMAND ${CMAKE_COMMAND}
            "-DOBJDUMP=${_objdump}"
            "-DBINARY_DIR=${CMAKE_BINARY_DIR}"
            "-DEXEMPT=${_exempt}"
            -P "${PROJECT_SOURCE_DIR}/cmake/check_shared_crt.cmake")
endfunction()
