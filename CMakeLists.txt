cmake_minimum_required(VERSION 3.20)
project(overlay CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(overlay WIN32 src/main.cpp src/app.manifest)
target_compile_definitions(overlay PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0601)
target_compile_options(overlay PRIVATE /utf-8 /W3)
target_link_libraries(overlay PRIVATE gdiplus comctl32 comdlg32 shell32)
