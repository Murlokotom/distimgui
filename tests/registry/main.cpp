// Backend and font registries: at least one backend and one rasterizer are registered, backends
// can be selected by name, and the selected rasterizer installs a working font loader.

#include "imgui.h"

#include "dist/distimgui_backend.h"
#include "dist/distimgui_fonts.h"

#include <cstdio>
#include <cstring>

namespace
{
int g_failures = 0;

#define CHECK(condition, what)                                                   \
    do                                                                           \
    {                                                                            \
        if (!(condition))                                                        \
        {                                                                        \
            std::fprintf(stderr, "FAIL %s (%s:%d)\n", what, __FILE__, __LINE__); \
            g_failures++;                                                        \
        }                                                                        \
    } while (0)
}  // namespace

int main()
{
    const int backend_count = distimgui_backend_count();
    CHECK(backend_count >= 1, "at least one backend is registered");
    const char* first = distimgui_backend_current();
    CHECK(first != nullptr && first[0] != '\0', "a backend is selected automatically");
    std::printf("backends: %d (current %s)\n", backend_count, first != nullptr ? first : "(none)");

    for (int i = 0; i < backend_count; i++)
    {
        const char* name = distimgui_backend_name(i);
        CHECK(name != nullptr && name[0] != '\0', "backend name is not empty");
        CHECK(distimgui_backend_select(name) == 0, "backend can be selected by name");
        CHECK(std::strcmp(distimgui_backend_current(), name) == 0, "selected backend is current");
    }
    CHECK(distimgui_backend_select("definitely_missing_backend") != 0, "unknown backend is rejected");
    if (first != nullptr)
    {
        CHECK(distimgui_backend_select(first) == 0, "restore first backend");
    }

    const int font_count = distimgui_fonts_count();
    CHECK(font_count >= 1, "at least one font rasterizer is registered");
    std::printf("fonts: %d (selected %s)\n", font_count, distimgui_fonts_selected());
    for (int i = 0; i < font_count; i++)
    {
        const char* name = distimgui_fonts_name(i);
        CHECK(name != nullptr && name[0] != '\0', "font rasterizer name is not empty");
    }
    CHECK(distimgui_fonts_select("definitely_missing_rasterizer") != 0, "unknown rasterizer is rejected");

    ImGui::CreateContext();
    CHECK(distimgui_fonts_select(distimgui_fonts_name(0)) == 0, "select first rasterizer");
    CHECK(distimgui_fonts_apply() == 0, "selected rasterizer installs");
    ImGui::GetIO().Fonts->AddFontDefault();
    ImGui::DestroyContext();

    if (g_failures != 0)
    {
        std::fprintf(stderr, "registry test: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("registry test: ok\n");
    return 0;
}
