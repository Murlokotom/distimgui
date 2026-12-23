# Shared ABI hash implementation, linked into every module.
add_library(dist_imgui_abi STATIC ${DISTIMGUI_ABI_HASH_SOURCE})

target_include_directories(dist_imgui_abi PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_compile_features(dist_imgui_abi PUBLIC cxx_std_20)
target_compile_options(dist_imgui_abi PRIVATE -Wall -Wextra -Wpedantic)
