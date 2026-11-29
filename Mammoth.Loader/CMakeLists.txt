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
add_library(loader SHARED ${loader_sources} $<TARGET_OBJECTS:php_bridge>)
add_dependencies(loader offsets)

target_include_directories(loader PRIVATE src "${MAMMOTH_GENERATED_DIR}")
target_compile_definitions(loader PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_compile_options(loader PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(loader PRIVATE php safetyhook::safetyhook)
# no libstdc++ or libgcc dlls to ship
target_link_options(loader PRIVATE -static -s)

set_target_properties(loader PROPERTIES
    OUTPUT_NAME Mammoth
    PREFIX ""
)
