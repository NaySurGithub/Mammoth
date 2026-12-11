# php's headers only build with Compat.h: the c side of the sapi stays apart
file(GLOB_RECURSE bridge_sources CONFIGURE_DEPENDS src/*.c)
add_library(php_bridge OBJECT ${bridge_sources})
target_include_directories(php_bridge PRIVATE src)
target_link_libraries(php_bridge PUBLIC php)
target_compile_options(php_bridge PRIVATE
    -include "${CMAKE_CURRENT_SOURCE_DIR}/src/php/Compat.h"
    # __declspec(thread) is ignored, see Compat.h
    -Wno-attributes
)

file(GLOB_RECURSE loader_sources CONFIGURE_DEPENDS src/*.cpp)
file(GLOB imgui_sources CONFIGURE_DEPENDS ../Mammoth.Libraries/imgui/*.cpp)
list(APPEND imgui_sources ../Mammoth.Libraries/imgui/backends/imgui_impl_dx12.cpp
    ../Mammoth.Libraries/imgui/backends/imgui_impl_win32.cpp)
add_library(loader SHARED ${loader_sources} ${imgui_sources} $<TARGET_OBJECTS:php_bridge>)
add_dependencies(loader offsets)

target_include_directories(loader PRIVATE src "${MAMMOTH_GENERATED_DIR}")
target_include_directories(loader SYSTEM PRIVATE ../Mammoth.Libraries/imgui ../Mammoth.Libraries/imgui/backends
    ../Mammoth.Libraries/stb)
target_compile_definitions(loader PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE
    # a plugin's ImGui mistake is recovered from at the end of the frame, never an abort inside the game
    "IM_ASSERT(_EXPR)=((void)(_EXPR))")
set_source_files_properties(${loader_sources} PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Wpedantic")
target_link_libraries(loader PRIVATE php safetyhook::safetyhook d3d12 dxgi d3dcompiler dwmapi ws2_32)
# no libstdc++ or libgcc dlls to ship
target_link_options(loader PRIVATE -static -s)

set_target_properties(loader PROPERTIES
    OUTPUT_NAME Mammoth
    PREFIX ""
)
