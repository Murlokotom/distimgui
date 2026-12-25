# An isolated renderer test double (ADR 0018): digests the C mirror of the frame, no Dear ImGui header.
distimgui_add_isolated_plugin(isolated_renderer_record
    SOURCES plugin.cpp)
