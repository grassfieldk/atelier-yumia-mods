cmake_minimum_required(VERSION 3.25)
project(atelier-yumia-mods LANGUAGES C CXX)

# 依存ライブラリも含めて静的ランタイムでビルドし、VC++ ランタイムなしで動作させる
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(safetyhook
    GIT_REPOSITORY https://github.com/cursey/safetyhook.git
    GIT_TAG v0.7.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(safetyhook)

add_subdirectory(yumia-camera)
