#include "php/Sapi.h"

#include <php.h>
#include <SAPI.h>
#include <php_main.h>
#include <zend_exceptions.h>

#include <windows.h>

ZEND_TSRMLS_CACHE_DEFINE()

static MammothPhpHost host;
static bool started = false;
// a bailout leaves the engine unusable: nothing runs after one
static bool broken = false;
static zval dispatcher;

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_log, 0, 2, IS_VOID, 0)
ZEND_ARG_TYPE_INFO(0, level, IS_LONG, 0)
ZEND_ARG_TYPE_INFO(0, message, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_listen, 0, 2, IS_VOID, 0)
ZEND_ARG_TYPE_INFO(0, event, IS_LONG, 0)
ZEND_ARG_TYPE_INFO(0, listening, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_send_message, 0, 1, IS_VOID, 0)
ZEND_ARG_TYPE_INFO(0, message, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_in_world, 0, 0, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_cursor, 0, 0, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_uninject, 0, 0, IS_VOID, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_replace_buffer, 0, 1, IS_VOID, 0)
ZEND_ARG_TYPE_INFO(0, buffer, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_send_packet, 0, 1, _IS_BOOL, 0)
ZEND_ARG_TYPE_INFO(0, buffer, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_set_dispatcher, 0, 1, IS_VOID, 0)
ZEND_ARG_TYPE_INFO(0, dispatcher, IS_CALLABLE, 0)
ZEND_END_ARG_INFO()

static ZEND_FUNCTION(mammoth_log) {
    zend_long level = 0;
    char* message = NULL;
    size_t length = 0;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_LONG(level)
    Z_PARAM_STRING(message, length)
    ZEND_PARSE_PARAMETERS_END();
    host.plugin_log((int)level, message, length);
}

static ZEND_FUNCTION(mammoth_listen) {
    zend_long event = 0;
    bool listening = false;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_LONG(event)
    Z_PARAM_BOOL(listening)
    ZEND_PARSE_PARAMETERS_END();
    host.listen((int)event, listening);
}

static ZEND_FUNCTION(mammoth_send_message) {
    char* message = NULL;
    size_t length = 0;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(message, length)
    ZEND_PARSE_PARAMETERS_END();
    host.send_message(message, length);
}

static ZEND_FUNCTION(mammoth_in_world) {
    ZEND_PARSE_PARAMETERS_NONE();
    RETURN_BOOL(host.in_world());
}

static ZEND_FUNCTION(mammoth_grab_cursor) {
    ZEND_PARSE_PARAMETERS_NONE();
    RETURN_BOOL(host.grab_cursor());
}

static ZEND_FUNCTION(mammoth_release_cursor) {
    ZEND_PARSE_PARAMETERS_NONE();
    RETURN_BOOL(host.release_cursor());
}

static ZEND_FUNCTION(mammoth_uninject) {
    ZEND_PARSE_PARAMETERS_NONE();
    host.uninject();
}

static ZEND_FUNCTION(mammoth_replace_buffer) {
    char* buffer = NULL;
    size_t length = 0;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(buffer, length)
    ZEND_PARSE_PARAMETERS_END();
    host.replace_buffer(buffer, length);
}

static ZEND_FUNCTION(mammoth_send_packet) {
    char* buffer = NULL;
    size_t length = 0;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(buffer, length)
    ZEND_PARSE_PARAMETERS_END();
    RETURN_BOOL(host.send_packet(buffer, length));
}

static ZEND_FUNCTION(mammoth_set_dispatcher) {
    zend_fcall_info call;
    zend_fcall_info_cache cache;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_FUNC(call, cache)
    ZEND_PARSE_PARAMETERS_END();
    zval_ptr_dtor(&dispatcher);
    ZVAL_COPY(&dispatcher, &call.function_name);
}

static const zend_function_entry native_functions[] = {
    ZEND_NS_NAMED_FE("mammoth\\native", log, ZEND_FN(mammoth_log),
                     arginfo_log) ZEND_NS_NAMED_FE("mammoth\\native", listen, ZEND_FN(mammoth_listen), arginfo_listen)
        ZEND_NS_NAMED_FE("mammoth\\native", send_message, ZEND_FN(mammoth_send_message), arginfo_send_message)
            ZEND_NS_NAMED_FE("mammoth\\native", in_world, ZEND_FN(mammoth_in_world), arginfo_in_world)
                ZEND_NS_NAMED_FE("mammoth\\native", grab_cursor, ZEND_FN(mammoth_grab_cursor), arginfo_cursor)
                    ZEND_NS_NAMED_FE("mammoth\\native", release_cursor, ZEND_FN(mammoth_release_cursor), arginfo_cursor)
                        ZEND_NS_NAMED_FE("mammoth\\native", uninject, ZEND_FN(mammoth_uninject), arginfo_uninject)
                            ZEND_NS_NAMED_FE("mammoth\\native", replace_buffer, ZEND_FN(mammoth_replace_buffer),
                                             arginfo_replace_buffer)
                                ZEND_NS_NAMED_FE("mammoth\\native", send_packet, ZEND_FN(mammoth_send_packet),
                                                 arginfo_send_packet)
                                    ZEND_NS_NAMED_FE("mammoth\\native", set_dispatcher, ZEND_FN(mammoth_set_dispatcher),
                                                     arginfo_set_dispatcher) ZEND_FE_END};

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
    module.additional_functions = native_functions;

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
    ZVAL_UNDEF(&dispatcher);
    started = true;
    return true;
}

bool mammoth_php_execute(const char* path) {
    if (!started || broken) {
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
        broken = true;
    }
    zend_end_try();
    zend_destroy_file_handle(&file);
    return completed && EG(exit_status) == 0;
}

bool mammoth_php_dispatch(int event, const MammothPhpArgument* arguments, size_t count) {
    if (!started || broken || Z_TYPE(dispatcher) == IS_UNDEF) {
        return false;
    }
    volatile bool cancelled = false;
    zend_try {
        zval parameters[2];
        zval result;
        ZVAL_LONG(&parameters[0], event);
        array_init_size(&parameters[1], (uint32_t)count);
        for (size_t index = 0; index < count; ++index) {
            const MammothPhpArgument* argument = &arguments[index];
            if (argument->type == MAMMOTH_PHP_STRING) {
                add_next_index_stringl(&parameters[1], argument->text, argument->length);
            } else if (argument->type == MAMMOTH_PHP_FLOAT) {
                add_next_index_double(&parameters[1], argument->number);
            } else {
                add_next_index_long(&parameters[1], argument->integer);
            }
        }
        ZVAL_UNDEF(&result);
        if (call_user_function(NULL, NULL, &dispatcher, &result, 2, parameters) == SUCCESS) {
            cancelled = zend_is_true(&result);
        }
        // the framework catches everything, this is only a safety net
        if (EG(exception) != NULL) {
            host.log("an exception escaped the event dispatcher");
            zend_clear_exception();
        }
        zval_ptr_dtor(&result);
        zval_ptr_dtor(&parameters[1]);
    }
    zend_catch {
        broken = true;
        host.log("a fatal error stopped php, events are no longer dispatched");
    }
    zend_end_try();
    return cancelled;
}

void mammoth_php_stop(void) {
    if (!started) {
        return;
    }
    started = false;
    zval_ptr_dtor(&dispatcher);
    ZVAL_UNDEF(&dispatcher);
    php_request_shutdown(NULL);
    php_module_shutdown();
    sapi_shutdown();
    tsrm_shutdown();
}
