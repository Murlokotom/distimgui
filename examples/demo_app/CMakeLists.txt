# Interactive demo application. The same source is built for every composition variant and
# installed into exec/<variant>/ so it can be launched by hand.

add_executable(demo_app main.cpp)
target_compile_options(demo_app PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(demo_app PRIVATE DISTIMGUI_DEMO_VARIANT="${DISTIMGUI_VARIANT_NAME}")
target_link_libraries(demo_app PRIVATE glfw OpenGL::GL)

if(DISTIMGUI_V2)
    # Dynamic facade: no Dear ImGui import library, the DLL is loaded at run time.
    target_compile_definitions(demo_app PRIVATE DISTIMGUI_DEMO_DYNAMIC)
    target_include_directories(demo_app BEFORE PRIVATE "${DISTIMGUI_FACADE_DIR}/include" "${DISTIMGUI_FACADE_DIR}")
    target_include_directories(demo_app PRIVATE "${DISTIMGUI_VENDOR_DIR}")
    target_link_libraries(demo_app PRIVATE dist_imgui_dyn)
    add_dependencies(demo_app distimgui_facade)
elseif(DISTIMGUI_MONOLITHIC)
    # V1: one DLL, consumed through its import library.
    target_link_libraries(demo_app PRIVATE dist_imgui)
elseif(DISTIMGUI_SHARED_RUNTIME)
    target_link_libraries(demo_app PRIVATE
        imgui_core imgui_widgets imgui_demo imgui_fonts_stb imgui_platform_glfw imgui_renderer_gl3)
else()
    # V3: static archives.
    target_link_libraries(demo_app PRIVATE
        imgui_core imgui_widgets imgui_demo imgui_fonts_stb imgui_platform_glfw imgui_renderer_gl3)
endif()

# --- installation layout: exec/<variant>/ -----------------------------------
set(DISTIMGUI_EXEC_DESTINATION "exec/${DISTIMGUI_VARIANT_NAME}")

install(TARGETS demo_app RUNTIME DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")

if(DISTIMGUI_MONOLITHIC)
    install(FILES $<TARGET_FILE:dist_imgui> DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")
elseif(DISTIMGUI_SHARED_RUNTIME)
    install(FILES $<TARGET_FILE:imgui_runtime> DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")
endif()

# A short note next to the binaries so a manual tester knows what to look at.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/README.txt"
    "distributed_imgui demo - variant: ${DISTIMGUI_VARIANT_NAME}\n"
    "\n"
    "Run demo_app.exe from this directory.\n"
    "The library must stay next to the executable (if this variant ships one).\n"
    "MSYS2 runtime (libstdc++-6.dll, libgcc_s_seh-1.dll, glfw3.dll) must be on PATH.\n")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/README.txt" DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")
