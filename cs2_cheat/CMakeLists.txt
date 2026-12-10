cmake_minimum_required(VERSION 3.24)
project(cs2_cheat LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows-only
if(NOT WIN32)
    message(FATAL_ERROR "cs2_cheat is Windows-only.")
endif()

# ---- ImGui via FetchContent ----
include(FetchContent)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.91.5
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

# Build ImGui as a static library (no CMakeLists in the repo, we add sources manually)
add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_compile_definitions(imgui PUBLIC
    IMGUI_IMPL_WIN32_DISABLE_GAMEPAD
)

# ImGui must use the same CRT as cs2_cheat (static MT)
if(MSVC)
    set_target_properties(imgui PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
endif()

# ---- cs2_cheat executable ----
add_executable(cs2_cheat WIN32
    src/main.cpp
    src/process.cpp
    src/overlay.cpp
    src/features/esp.cpp
    src/features/aimbot.cpp
    src/features/skinchanger.cpp
)

target_include_directories(cs2_cheat PRIVATE src)

target_link_libraries(cs2_cheat PRIVATE
    imgui
    d3d11
    dxgi
    dwmapi
)

# MSVC-specific flags
if(MSVC)
    target_compile_options(cs2_cheat PRIVATE /EHsc /W3)
    # Subsystem already set by WIN32 keyword above; link CRT statically for portability
    set_target_properties(cs2_cheat PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
endif()

target_compile_definitions(cs2_cheat PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00  # Windows 10+
)
