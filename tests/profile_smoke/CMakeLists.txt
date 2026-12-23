# V7 profile smoke test. The golden demo needs the demo module, which the minimal profile drops, so
# this test proves the profile differently: real geometry is produced and the obsolete API is gone.
add_executable(dist_imgui_profile_smoke main.cpp)
target_compile_options(dist_imgui_profile_smoke PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(dist_imgui_profile_smoke PRIVATE
    "DISTIMGUI_PROFILE_NAME=\"${DISTIMGUI_PROFILE}\""
    DISTIMGUI_EXPECT_OBSOLETE_DISABLED)
target_link_libraries(dist_imgui_profile_smoke PRIVATE
    imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_null dist_imgui_abi)

add_test(NAME profile_smoke COMMAND dist_imgui_profile_smoke)
