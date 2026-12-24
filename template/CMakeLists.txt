cmake_minimum_required(VERSION 3.20)
project(distimgui_template LANGUAGES CXX)

# A template module and application built against an installed distimgui.
#
#   cmake --install <distimgui build> --prefix <prefix>
#   cmake -S . -B build -DDistImgui_DIR=<prefix>/lib/cmake/DistImgui
#
# Nothing here reaches into the distimgui source tree.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(DistImgui CONFIG REQUIRED)

# Which display module the application links. Any display module of the installed composition works:
# glfw_gl3, win32_dx11, glfw_vulkan.
set(DISTIMGUI_TEMPLATE_DISPLAY "glfw_gl3" CACHE STRING "Display module used by the template app")

add_subdirectory(module)
add_subdirectory(app)
add_subdirectory(smoke)

enable_testing()
add_test(NAME template_smoke COMMAND example_smoke)
