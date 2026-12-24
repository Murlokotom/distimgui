# Shared ABI hash and compatibility evaluation, linked into every module.
add_library(dist_imgui_abi STATIC ${DISTIMGUI_ABI_HASH_SOURCE} compat.cpp)

target_include_directories(dist_imgui_abi PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_include_directories(dist_imgui_abi SYSTEM PRIVATE "${DISTIMGUI_IMGUI_DIR}")
target_compile_features(dist_imgui_abi PUBLIC cxx_std_11)
set_target_properties(dist_imgui_abi PROPERTIES
    CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
    CXX_STANDARD_REQUIRED ON)
target_compile_options(dist_imgui_abi PRIVATE -Wall -Wextra -Wpedantic)

if(DISTIMGUI_ENABLE_INSTALL)
    set_property(GLOBAL APPEND PROPERTY DISTIMGUI_INSTALL_TARGETS dist_imgui_abi)
endif()
