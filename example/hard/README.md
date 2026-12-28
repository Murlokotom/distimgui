# Hard example (`usertest`)

Интерактивный тест distimgui `SEPARATED_SHARED` + четыре изолированных плагина
(`DistImGuiLua`, `DistImGuiColorTextEdit`, `DistVisualNodeSystem`, `DistImGuiRichMd`) в режиме
`IPLUGIN`: весь UI трёх виджет-плагинов создаётся и отрисовывается Lua-скриптом `usertest.lua`
через `DistImGuiLua`, а окно отладчика скрипта рисуется хостом через C++ IPLUGIN-обёртку
`DistImGuiColorTextEdit`.

## Внешние проекты и FetchContent

Все внешние проекты подключаются через `FetchContent`:

- `DistImgui` — `SEPARATED_SHARED=ON`, `BACKEND_PLUGIN=ON`, бэкенды
  `OPENGL3_GLFW;DX11_WIN32`, `IPLUGIN_SUPPORT=ON`;
- `DistImGuiLua` — только `IPLUGIN=ON` (плагин загружается через `distimgui::Runner`, скрипт
  `usertest.lua` подключается через `DistImGuiLua::LoadFile`);
- `DistImGuiColorTextEdit`, `DistVisualNodeSystem`, `DistImGuiRichMd` — только `IPLUGIN=ON`.

Репозитории по умолчанию берутся с GitHub (`*_GIT_REPOSITORY`, `*_GIT_TAG` — cache-переменные).
Если проект конфигурируется внутри checkout-а `distributed_imgui`, сам `distimgui` берётся из
родительского дерева автоматически; соседние checkout-ы плагинов (`../../../DistImGuiLua` и т.д.)
подхватываются, если они существуют. Для явного указания локальных путей используются стандартные
override-переменные `FetchContent`:

```powershell
cmake -S example/hard -B build/hard -G Ninja -DCMAKE_BUILD_TYPE=Debug `
  -DFETCHCONTENT_SOURCE_DIR_DISTIMGUI=E:/Projects/newimgui/distributed_imgui `
  -DFETCHCONTENT_SOURCE_DIR_DISTIMGUILUA=E:/Projects/newimgui/DistImGuiLua `
  -DFETCHCONTENT_SOURCE_DIR_DISTIMGUICOLORTEXTEDIT=E:/Projects/newimgui/DistImGuiColorTextEdit `
  -DFETCHCONTENT_SOURCE_DIR_DISTVISUALNODESYSTEM=E:/Projects/newimgui/DistVisualNodeSystem `
  -DFETCHCONTENT_SOURCE_DIR_DISTIMGUIRICHMD=E:/Projects/newimgui/DistImGuiRichMd
```

Хост-код `main.cpp` не вызывает API виджет-плагинов для Lua-окон напрямую: он загружает
`DistImGuiLua`, разрешает скрипту `usertest` нативные модули и загружает плагины через
`DistImGuiLua::LoadNativeModule`; в каждом кадре выполняется `DistImGuiLua::ExecScript("usertest")`.
Для окна отладчика хост использует публичную C++-обёртку `DistImGuiColorTextEdit` (`IPLUGIN`) и
функции отладки `DistImGuiLua` (`ScriptReloadFileDebug`, `ScriptSetDebug`,
`ScriptGetDebugSnapshot`).
Lua-скрипт находит модули в `distimgui.modules` по `module_id` (`colortextedit`,
`visualnodesystem`, `richmd`), создаёт объекты (редактор, область графа, контекст Markdown),
рисует окна через `imgui.*` и вызывает функции плагинов.

## Сборка, установка, запуск

Префикс установки по умолчанию — `<repo>/exec/<Debug|Release>` (два уровня выше `example/hard`).
`cmake --install` кладёт в `exec/<Debug|Release>/bin` исполняемый файл, `usertest.lua`, все
runtime- и plugin-DLL, а также недостающие системные библиотеки MinGW/GLFW/FreeType (скрипт
`cmake/DistImguiRuntimeDeps.cmake` сканирует установленные бинарники и копирует зависимости).
После установки приложение запускается без добавления `C:\msys64\ucrt64\bin` в `PATH`.

```powershell
cmake --build build/hard
cmake --install build/hard
.\exec\Debug\bin\usertest.exe
```

Автоматическая скрытая проверка (старт с бэкенда по умолчанию для платформы: `DX11_WIN32` в
Windows, `OPENGL3_GLFW` в Linux; переключение OpenGL ↔ DX11, переключение шрифтов,
выгрузка/загрузка Lua-модуля, ресайз окна, скриншоты `usertest_smoke_dx11.bmp` и
`usertest_smoke_opengl3.bmp`, а также захват отладочного снимка скрипта и сохранение окружения):

```powershell
.\exec\Debug\bin\usertest.exe --smoke
```

Бэкенд по умолчанию выбирается по платформе (`DX11_WIN32` в Windows, `OPENGL3_GLFW` в Linux);
его можно переопределить: `--backend DX11_WIN32` или `--backend OPENGL3_GLFW`.

## Что в окне

- **Visual driver** — выбор активного бэкенда (`OPENGL3_GLFW` / `DX11_WIN32`); переключение
  происходит в рантайме: окно и рендерер пересоздаются, контекст Dear ImGui и плагины сохраняются.
- **Font driver** — выбор растрового драйвера шрифтов (`stb_truetype` / `freetype`) в рантайме.
- **Plugins via DistImGuiLua** — статус трёх плагинов, загруженных через
  `DistImGuiLua::LoadNativeModule`:
  - `Loaded` — загрузить/выгрузить нативный модуль для скрипта (`LoadNativeModule` /
    `UnloadNativeModule`); при выгрузке Lua-скрипт сбрасывает состояние плагина, при загрузке —
    пересоздаёт;
  - кнопки `Load all` / `Unload all`.
- **Fullscreen (F11)** — переключение оконный/полноэкранный режим; перед входом запоминаются
  позиция и размер окна, при выходе восстанавливаются.
- **Screenshot** — сохраняет кадр в BMP (`usertest_screenshot_N.bmp` рядом с exe) через
  `distimgui_display_screenshot`; поддерживается обоими бэкендами.
- **Show Dear ImGui demo** — стандартное демо Dear ImGui.
- **Open script debugger** — открывает окно `usertest script debugger`: редактор
  `usertest.lua` на базе `DistImGuiColorTextEdit`, выбор отлаживаемой строки (вручную или
  `Use cursor line`), список наблюдаемых переменных, `Save`, `Apply & reload` (перекомпиляция в
  том же Lua-окружении с сохранением нативных модулей), `Disable debug`, `Reload file`,
  подсветка отлаживаемой строки маркером ColorTextEdit и таблица захваченных значений.
- Окна плагинов (создаются и рисуются скриптом `usertest.lua`):
  - `ImGuiColorTextEdit plugin (Lua)` — редактор с Undo/Redo, Read-only, Line numbers, Word wrap,
    MiniMap, Whitespaces, выбором языка, палитрой, Tab 2/4, маркерами, Squiggles, Copy/Cut/Paste,
    Select all, Focus, ScrollToLine и сбросом текста;
  - `DistImGuiRichMd plugin (Lua)` — документ Markdown с таблицей, кодом и LaTeX-формулами;
    режимы Document/Inline/Raw/Folding, Foldable headings, Selectable text, ScrollToHeading;
  - `VisualNodeSystem plugin (Lua)` — граф из двух узлов с соединением, Zoom +/-,
    CenterViewOnAllElements, UnselectAll, Clear/Rebuild, стили узлов, JSON-сериализация и
    контекстное меню, добавляющее узел.
