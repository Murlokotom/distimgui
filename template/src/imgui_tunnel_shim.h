#pragma once

/**
 * Minimal bridge between ordinary Dear ImGui calls and the distimgui UI tunnel for the template
 * IPLUGIN. Only the subset of ImGui:: functions used by the template widget is implemented here;
 * extend this file with the functions your widget needs.
 */

#include "host/distimgui_host.h"

void ImGuiTunnel_SetHost(const distimgui_host_services* host);
