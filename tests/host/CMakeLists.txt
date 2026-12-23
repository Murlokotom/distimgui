# Golden demo host: one binary per font module (ADR 0003), because both font modules cannot be
# linked into the same static image.

add_executable(dist_imgui_test_host_stb main.cpp sha256.cpp)
target_link_libraries(dist_imgui_test_host_stb
    PRIVATE imgui_core imgui_widgets imgui_demo imgui_fonts_stb imgui_renderer_null dist_imgui_abi)
target_compile_definitions(dist_imgui_test_host_stb
    PRIVATE
        DISTIMGUI_HOST_FONT_STB
        DISTIMGUI_HOST_EXPECT_LOADER="stb_truetype"
        DISTIMGUI_TEST_FONT_PATH="${PROJECT_SOURCE_DIR}/third_party/fonts/Hack-Regular.ttf")
target_compile_options(dist_imgui_test_host_stb PRIVATE -Wall -Wextra -Wpedantic)

add_executable(dist_imgui_test_host_freetype main.cpp sha256.cpp)
target_link_libraries(dist_imgui_test_host_freetype
    PRIVATE imgui_core imgui_widgets imgui_demo imgui_fonts_freetype imgui_renderer_null dist_imgui_abi)
target_compile_definitions(dist_imgui_test_host_freetype
    PRIVATE
        DISTIMGUI_HOST_FONT_FREETYPE
        DISTIMGUI_HOST_EXPECT_LOADER="FreeType"
        DISTIMGUI_TEST_FONT_PATH="${PROJECT_SOURCE_DIR}/third_party/fonts/Hack-Regular.ttf")
target_compile_options(dist_imgui_test_host_freetype PRIVATE -Wall -Wextra -Wpedantic)

set(DISTIMGUI_GOLDEN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../golden")

add_test(NAME abi_stb
    COMMAND dist_imgui_test_host_stb --check-abi)
add_test(NAME abi_freetype
    COMMAND dist_imgui_test_host_freetype --check-abi)

add_test(NAME golden_stb
    COMMAND dist_imgui_test_host_stb --golden "${DISTIMGUI_GOLDEN_DIR}/stb/frames.sha256")
add_test(NAME golden_freetype
    COMMAND dist_imgui_test_host_freetype --golden "${DISTIMGUI_GOLDEN_DIR}/freetype/frames.sha256")

# S3 spike: the shared runtime boundary needs its DLL next to the executables at run time.
if(DISTIMGUI_SHARED_RUNTIME)
    foreach(_host dist_imgui_test_host_stb dist_imgui_test_host_freetype)
        target_compile_definitions(${_host} PRIVATE DISTIMGUI_HOST_SINGLE_RUNTIME)
        add_custom_command(TARGET ${_host} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:imgui_runtime> $<TARGET_FILE_DIR:${_host}>
            VERBATIM)
    endforeach()
endif()
