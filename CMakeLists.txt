cmake_minimum_required(VERSION 3.24)
project(Mammoth VERSION 0.1.0 LANGUAGES C CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Mammoth builds for Windows x64, configure with -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-x64.cmake")
endif()

set(MAMMOTH_GAME_VERSION "26.63" CACHE STRING "Minecraft version whose offsets are compiled in, a file in offsets/")

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# dist/ is laid out the way players install it
set(MAMMOTH_DIST_DIR "${CMAKE_BINARY_DIR}/dist")

include(cmake/Php.cmake)
include(cmake/Offsets.cmake)
include(cmake/SafetyHook.cmake)

add_subdirectory(loader)
add_subdirectory(launcher)

add_custom_target(dist ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${MAMMOTH_DIST_DIR}/php" "${MAMMOTH_DIST_DIR}/plugins"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:loader> $<TARGET_FILE:launcher> "${MAMMOTH_DIST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${MAMMOTH_PHP_RUNTIME_FILES} "${MAMMOTH_DIST_DIR}/php"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/framework" "${MAMMOTH_DIST_DIR}/framework"
    DEPENDS loader launcher
    COMMENT "Assembling ${MAMMOTH_DIST_DIR}"
    VERBATIM
)
