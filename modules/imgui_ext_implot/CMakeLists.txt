# imgui_ext_implot: ImPlot 1.1 as its own module.
# ImPlot uses Dear ImGui's internal API (one-way), which ADR 0005 allows for separate binaries.
distimgui_add_module(imgui_ext_implot
    NAME imgui_ext_implot
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        ext_implot.cpp
        ${DISTIMGUI_IMPLOT_DIR}/implot.cpp
        ${DISTIMGUI_IMPLOT_DIR}/implot_items.cpp
        ${DISTIMGUI_IMPLOT_DIR}/implot_demo.cpp
    PUBLIC_LIBS
        imgui_core
        imgui_demo
    DEFINES
        IMGUI_DEFINE_MATH_OPERATORS
    CAPABILITIES "plot.library=implot")

target_include_directories(imgui_ext_implot SYSTEM PUBLIC
    $<BUILD_INTERFACE:${DISTIMGUI_IMPLOT_DIR}>
    $<INSTALL_INTERFACE:include/third_party/implot>)
