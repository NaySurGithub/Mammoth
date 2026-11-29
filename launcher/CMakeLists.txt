file(GLOB_RECURSE launcher_sources CONFIGURE_DEPENDS src/*.cpp)
add_executable(launcher ${launcher_sources})

target_include_directories(launcher PRIVATE src)
target_compile_definitions(launcher PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_compile_options(launcher PRIVATE -Wall -Wextra -Wpedantic)
target_link_options(launcher PRIVATE -static -s -municode)

set_target_properties(launcher PROPERTIES OUTPUT_NAME MammothLauncher)
