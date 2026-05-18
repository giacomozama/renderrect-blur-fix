cmake_minimum_required(VERSION 3.27)
project(renderrect-blur-fix
    DESCRIPTION "Hyprland plugin to fix renderRect blur not being rounded."
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(renderrect-blur-fix)
