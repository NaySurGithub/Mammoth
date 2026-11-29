# official php for windows: thread safe x64 runtime, and the devel pack for headers and php8ts.lib
# windows.php.net moves a release to archives/ once the next one is out
include(FetchContent)

set(MAMMOTH_PHP_VERSION "8.4.28")
set(php_releases "https://windows.php.net/downloads/releases")

FetchContent_Declare(php_runtime
    URL
        "${php_releases}/php-${MAMMOTH_PHP_VERSION}-Win32-vs17-x64.zip"
        "${php_releases}/archives/php-${MAMMOTH_PHP_VERSION}-Win32-vs17-x64.zip"
    URL_HASH SHA256=59ccaa095d0f0c3fbb9f7e2bfd86713ebac032d5783cc22bc8934e2285629999
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR no-cmake
)
FetchContent_Declare(php_devel
    URL
        "${php_releases}/php-devel-pack-${MAMMOTH_PHP_VERSION}-Win32-vs17-x64.zip"
        "${php_releases}/archives/php-devel-pack-${MAMMOTH_PHP_VERSION}-Win32-vs17-x64.zip"
    URL_HASH SHA256=bf98a790bf9d79e4f35cb8dd466c1fa45499a6d7efe01bca73fdae712f7bb57e
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR no-cmake
)
FetchContent_MakeAvailable(php_runtime php_devel)

add_library(php INTERFACE)
target_include_directories(php SYSTEM INTERFACE
    "${php_devel_SOURCE_DIR}/include"
    "${php_devel_SOURCE_DIR}/include/main"
    "${php_devel_SOURCE_DIR}/include/Zend"
    "${php_devel_SOURCE_DIR}/include/TSRM"
    "${php_devel_SOURCE_DIR}/include/ext"
)
target_compile_definitions(php INTERFACE ZEND_WIN32 PHP_WIN32 WIN32 _WINDOWS ZTS=1 ZEND_DEBUG=0)
target_link_libraries(php INTERFACE "${php_devel_SOURCE_DIR}/lib/php8ts.lib")

set(MAMMOTH_PHP_RUNTIME_FILES
    "${php_runtime_SOURCE_DIR}/php8ts.dll"
    "${php_runtime_SOURCE_DIR}/license.txt"
)
