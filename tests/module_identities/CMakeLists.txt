# S10: identity and compatibility of every module in this composition (ADR 0013).
add_executable(dist_imgui_module_identities main.cpp)
target_compile_options(dist_imgui_module_identities PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(dist_imgui_module_identities PRIVATE dist_imgui_manifest dist_imgui_abi)

if(DISTIMGUI_SHARED_MODULES)
    # V4 puts the modules in shared libraries, so the loader can be exercised by id.
    target_compile_definitions(dist_imgui_module_identities PRIVATE DISTIMGUI_IDENTITY_USE_LOADER)
    target_link_libraries(dist_imgui_module_identities PRIVATE dist_imgui_loader)
    # The manifest links every module of the composition, so every shared one must travel with it.
    get_property(_module_targets GLOBAL PROPERTY DISTIMGUI_MODULE_INFO_TARGETS)
    distimgui_copy_runtime_dlls(dist_imgui_module_identities ${_module_targets} dist_imgui_abi)
    if(TARGET imgui_runtime)
        set(_dll_target imgui_runtime)
        set(_module_id "distimgui.runtime")
    else()
        set(_dll_target imgui_widgets)
        set(_module_id "distimgui.widgets")
    endif()
    add_test(NAME module_identities
        COMMAND dist_imgui_module_identities $<TARGET_FILE_DIR:${_dll_target}> ${_module_id})
else()
    add_test(NAME module_identities COMMAND dist_imgui_module_identities)
endif()

# Monolithic compositions load the bundle, which sits next to the test executable.
if(TARGET dist_imgui)
    add_custom_command(TARGET dist_imgui_module_identities POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:dist_imgui> $<TARGET_FILE_DIR:dist_imgui_module_identities>
        VERBATIM)
endif()
