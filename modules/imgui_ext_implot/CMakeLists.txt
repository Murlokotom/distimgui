# imgui_ext_implot: ImPlot 1.1 as its own module.
# ImPlot uses Dear ImGui's internal API (one-way), which ADR 0005 allows for separate binaries.
distimgui_add_module(imgui_ext_implot
    NAME imgui_ext_implot
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        ext_implot.cpp
        ${PROJECT_SOURCE_DIR}/third_party/implot/implot.cpp
        ${PROJECT_SOURCE_DIR}/third_party/implot/implot_items.cpp
        ${PROJECT_SOURCE_DIR}/third_party/implot/implot_demo.cpp
    PUBLIC_LIBS
        imgui_core
        imgui_demo
    DEFINES
        IMGUI_DEFINE_MATH_OPERATORS
    CAPABILITIES "plot.library=implot")

target_include_directories(imgui_ext_implot SYSTEM PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/third_party/implot>
    $<INSTALL_INTERFACE:include/third_party/implot>)
