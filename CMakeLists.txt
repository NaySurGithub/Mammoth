cmake_minimum_required(VERSION 3.24)
project(Mammoth VERSION 0.1.0 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# on macOS only the app is built, natively: the game, and what goes in it, is Windows
if(APPLE)
    add_subdirectory(Mammoth.App)
    return()
endif()

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Mammoth builds for Windows x64, configure with -DCMAKE_TOOLCHAIN_FILE=Mammoth.Tools/cmake/mingw-x64.cmake, or run build.sh")
endif()

# PHP and SafetyHook include some Windows headers with capitals, mingw names them in lowercase: only a case
# insensitive disk finds them. These forward to mingw's; include_next skips the forwarder itself on any disk
set(MAMMOTH_CASE_DIR "${CMAKE_BINARY_DIR}/case")
foreach(header IN ITEMS Windows.h Winsock2.h Ws2tcpip.h IPHlpApi.h)
    string(TOLOWER "${header}" lowercase)
    file(CONFIGURE OUTPUT "${MAMMOTH_CASE_DIR}/${header}" CONTENT "#include_next <${lowercase}>\n")
endforeach()
include_directories(SYSTEM "${MAMMOTH_CASE_DIR}")

# dist/ is laid out the way players install it
set(MAMMOTH_DIST_DIR "${CMAKE_BINARY_DIR}/dist")

include(Mammoth.Loader/cmake/Php.cmake)
include(Mammoth.Loader/cmake/Offsets.cmake)
include(Mammoth.Loader/cmake/SafetyHook.cmake)

add_subdirectory(Mammoth.Loader)
add_subdirectory(Mammoth.Launcher)
add_subdirectory(Mammoth.App)

add_custom_target(dist ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${MAMMOTH_DIST_DIR}/php" "${MAMMOTH_DIST_DIR}/plugins"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:loader> $<TARGET_FILE:launcher> $<TARGET_FILE:app> "${MAMMOTH_DIST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${MAMMOTH_PHP_RUNTIME_FILES} "${MAMMOTH_DIST_DIR}/php"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${MAMMOTH_PHP_EXTENSIONS_DIR}" "${MAMMOTH_DIST_DIR}/php/ext"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Mammoth.Loader/php.ini" "${MAMMOTH_DIST_DIR}/php"
    # the API without its tests
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/Mammoth.API/src" "${MAMMOTH_DIST_DIR}/api/src"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/Mammoth.API/stubs" "${MAMMOTH_DIST_DIR}/api/stubs"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Mammoth.API/bootstrap.php" "${MAMMOTH_DIST_DIR}/api"
    DEPENDS loader launcher app
    COMMENT "Assembling ${MAMMOTH_DIST_DIR}"
    VERBATIM
)
