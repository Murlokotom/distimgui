# Direct3D 11 + Win32 demo application. Built for the variants that provide the Win32 platform and
# DX11 renderer modules; installed into exec/<variant>-dx11/.

add_executable(demo_app_dx11 main.cpp)
target_compile_options(demo_app_dx11 PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(demo_app_dx11 PRIVATE DISTIMGUI_DEMO_VARIANT="${DISTIMGUI_VARIANT_NAME}-dx11")
target_link_libraries(demo_app_dx11 PRIVATE
    imgui_core imgui_widgets imgui_demo imgui_fonts_stb
    imgui_platform_win32 imgui_renderer_dx11
    imgui_ext_implot imgui_ext_implot3d
    d3d11 dxgi d3dcompiler)

# V4: shared modules need their DLLs next to the executable.
distimgui_copy_runtime_dlls(demo_app_dx11
    imgui_runtime imgui_demo imgui_fonts_stb imgui_platform_win32 imgui_renderer_dx11
    imgui_ext_implot imgui_ext_implot3d dist_imgui_abi)

set(DISTIMGUI_EXEC_DESTINATION "exec/${DISTIMGUI_VARIANT_NAME}-dx11")

install(TARGETS demo_app_dx11 RUNTIME DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")

foreach(_module imgui_runtime imgui_demo imgui_fonts_stb imgui_platform_win32 imgui_renderer_dx11
        imgui_ext_implot imgui_ext_implot3d)
    if(TARGET ${_module})
        get_target_property(_type ${_module} TYPE)
        if(_type STREQUAL "SHARED_LIBRARY")
            install(FILES $<TARGET_FILE:${_module}> DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")
        endif()
    endif()
endforeach()

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/README.txt"
    "distributed_imgui demo - variant: ${DISTIMGUI_VARIANT_NAME} (Win32 + Direct3D 11)\n"
    "\n"
    "Run demo_app_dx11.exe from this directory.\n"
    "Every DLL shipped here must stay next to the executable.\n"
    "MSYS2 runtime (libstdc++-6.dll, libgcc_s_seh-1.dll) must be on PATH.\n")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/README.txt" DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")
