# imgui_ext_implot3d: ImPlot3D 0.5 as its own module.
distimgui_add_module(imgui_ext_implot3d
    NAME imgui_ext_implot3d
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        ext_implot3d.cpp
        ${DISTIMGUI_IMPLOT3D_DIR}/implot3d.cpp
        ${DISTIMGUI_IMPLOT3D_DIR}/implot3d_items.cpp
        ${DISTIMGUI_IMPLOT3D_DIR}/implot3d_meshes.cpp
        ${DISTIMGUI_IMPLOT3D_DIR}/implot3d_demo.cpp
    PUBLIC_LIBS
        imgui_core
        imgui_demo
    DEFINES
        IMGUI_DEFINE_MATH_OPERATORS
    CAPABILITIES "plot.library=implot3d")

target_include_directories(imgui_ext_implot3d SYSTEM PUBLIC
    $<BUILD_INTERFACE:${DISTIMGUI_IMPLOT3D_DIR}>
    $<INSTALL_INTERFACE:include/third_party/implot3d>)
