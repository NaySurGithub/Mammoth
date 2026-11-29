#include "php/Sapi.h"

#include <php.h>
#include <SAPI.h>
#include <php_main.h>

#include <windows.h>

ZEND_TSRMLS_CACHE_DEFINE()

static MammothPhpHost host;
static bool started = false;

static size_t write_output(const char* text, size_t length) {
    host.write(text, length);
    return length;
}

static void flush_output(void* context) {
    (void)context;
}

static void send_header(sapi_header_struct* header, void* context) {
    (void)header;
    (void)context;
}

static void log_message(const char* message, int syslog_type) {
    (void)syslog_type;
    host.log(message);
}

static int startup(sapi_module_struct* module) {
    return php_module_startup(module, NULL);
}

static sapi_module_struct module = {
    .name = "mammoth",
    .pretty_name = "Mammoth",
    .startup = startup,
    .shutdown = php_module_shutdown_wrapper,
    .ub_write = write_output,
    .flush = flush_output,
    .sapi_error = php_error,
    .send_header = send_header,
    .log_message = log_message,
};

// php refuses a vcruntime140 whose pe header names an older linker than its own
// wine's builtin one carries winebuild's 2.x there: raised under wine only
static void accept_wine_crt(void) {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    HMODULE crt = GetModuleHandleW(L"vcruntime140.dll");
    if (ntdll == NULL || crt == NULL || GetProcAddress(ntdll, "wine_get_version") == NULL) {
        return;
    }
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)crt;
    IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)((char*)crt + dos->e_lfanew);
    IMAGE_OPTIONAL_HEADER64* header = &nt->OptionalHeader;
    if (header->MajorLinkerVersion >= PHP_LINKER_MAJOR) {
        return;
    }
    DWORD protection = 0;
    if (!VirtualProtect(header, sizeof(*header), PAGE_READWRITE, &protection)) {
        return;
    }
    header->MajorLinkerVersion = PHP_LINKER_MAJOR;
    header->MinorLinkerVersion = PHP_LINKER_MINOR;
    VirtualProtect(header, sizeof(*header), protection, &protection);
}

bool mammoth_php_start(const MammothPhpHost* new_host) {
    if (started) {
        return true;
    }
    host = *new_host;
    accept_wine_crt();

    php_tsrm_startup();
    ZEND_TSRMLS_CACHE_UPDATE();
    sapi_startup(&module);
    module.ini_entries = host.ini;
    module.php_ini_ignore = 1;
    module.phpinfo_as_text = 1;

    if (module.startup(&module) == FAILURE) {
        sapi_shutdown();
        tsrm_shutdown();
        return false;
    }
    SG(options) |= SAPI_OPTION_NO_CHDIR;
    if (php_request_startup() == FAILURE) {
        php_module_shutdown();
        sapi_shutdown();
        tsrm_shutdown();
        return false;
    }
    SG(headers_sent) = 1;
    SG(request_info).no_headers = 1;
    started = true;
    return true;
}

bool mammoth_php_execute(const char* path) {
    if (!started) {
        return false;
    }
    // fatal errors longjmp: zend_try here keeps them away from c++ frames
    volatile bool completed = true;
    zend_file_handle file;
    zend_stream_init_filename(&file, path);
    zend_try {
        if (!php_execute_script(&file)) {
            completed = false;
        }
    }
    zend_catch {
        completed = false;
    }
    zend_end_try();
    zend_destroy_file_handle(&file);
    return completed && EG(exit_status) == 0;
}

void mammoth_php_stop(void) {
    if (!started) {
        return;
    }
    started = false;
    php_request_shutdown(NULL);
    php_module_shutdown();
    sapi_shutdown();
    tsrm_shutdown();
}
