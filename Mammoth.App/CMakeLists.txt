include(FetchContent)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
)
FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(glfw json)

set(libraries "${CMAKE_SOURCE_DIR}/Mammoth.Libraries")
include(cmake/Embed.cmake)
embed_files("${CMAKE_BINARY_DIR}/generated/app/Assets.hpp"
    InterRegular "${libraries}/fonts/Inter-Regular.ttf"
    InterMedium "${libraries}/fonts/Inter-Medium.ttf"
    InterSemiBold "${libraries}/fonts/Inter-SemiBold.ttf"
    InterBold "${libraries}/fonts/Inter-Bold.ttf"
    Logo "${CMAKE_SOURCE_DIR}/.github/logo.png"
    LogoWhite "${CMAKE_SOURCE_DIR}/.github/logo-white.png"
)

file(GLOB_RECURSE app_sources CONFIGURE_DEPENDS src/*.cpp)
list(FILTER app_sources EXCLUDE REGEX "/(macos|windows)/")
if(APPLE)
    file(GLOB platform_sources CONFIGURE_DEPENDS src/platform/macos/*.cpp)
else()
    file(GLOB platform_sources CONFIGURE_DEPENDS src/platform/windows/*.cpp)
endif()
set(imgui_sources
    "${libraries}/imgui/imgui.cpp"
    "${libraries}/imgui/imgui_draw.cpp"
    "${libraries}/imgui/imgui_tables.cpp"
    "${libraries}/imgui/imgui_widgets.cpp"
    "${libraries}/imgui/backends/imgui_impl_glfw.cpp"
    "${libraries}/imgui/backends/imgui_impl_opengl3.cpp"
)

add_executable(app WIN32 MACOSX_BUNDLE ${app_sources} ${platform_sources} ${imgui_sources})
target_include_directories(app PRIVATE src "${CMAKE_BINARY_DIR}/generated")
target_include_directories(app SYSTEM PRIVATE "${libraries}/imgui" "${libraries}/imgui/backends" "${libraries}/stb")
target_link_libraries(app PRIVATE glfw nlohmann_json::nlohmann_json)
target_compile_definitions(app PRIVATE MAMMOTH_VERSION="${PROJECT_VERSION}")
set_source_files_properties(${app_sources} ${platform_sources} PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Wpedantic")

if(APPLE)
    target_compile_definitions(app PRIVATE GL_SILENCE_DEPRECATION)
    target_link_libraries(app PRIVATE "-framework OpenGL")
    set_target_properties(app PROPERTIES
        OUTPUT_NAME Mammoth
        MACOSX_BUNDLE_BUNDLE_NAME Mammoth
        MACOSX_BUNDLE_GUI_IDENTIFIER dev.mammoth.app
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    )
    target_link_libraries(app PRIVATE "-framework CoreFoundation")
    # the mingw build's dist, shipped in the bundle and copied to the data directory on launch
    set(MAMMOTH_RUNTIME "" CACHE PATH "the dist folder of the Windows build")
    if(MAMMOTH_RUNTIME)
        add_custom_command(TARGET app POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_BUNDLE_CONTENT_DIR:app>/Resources/runtime"
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${MAMMOTH_RUNTIME}" "$<TARGET_BUNDLE_CONTENT_DIR:app>/Resources/runtime"
            COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_BUNDLE_CONTENT_DIR:app>/Resources/runtime/plugins"
                "$<TARGET_BUNDLE_CONTENT_DIR:app>/Resources/runtime/plugin_data" "$<TARGET_BUNDLE_CONTENT_DIR:app>/Resources/runtime/logs"
                "$<TARGET_BUNDLE_CONTENT_DIR:app>/Resources/runtime/Mammoth.exe"
            VERBATIM
        )
    endif()
else()
    target_compile_definitions(app PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
    target_link_libraries(app PRIVATE opengl32 ws2_32 shell32 advapi32)
    # wWinMain
    target_link_options(app PRIVATE -municode -static -s)
    set_target_properties(app PROPERTIES OUTPUT_NAME Mammoth)
endif()
