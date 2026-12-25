# An isolated plugin (ADR 0018): built with no Dear ImGui header and no link dependency on the host.
# The test host loads it through dist_imgui_loader and draws its widgets through the tunnel.
distimgui_add_isolated_plugin(isolated_gauge_plugin
    SOURCES plugin.cpp)
