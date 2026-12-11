#include "php/Sapi.h"

#include <php.h>
#include <SAPI.h>
#include <php_main.h>
#include <zend_exceptions.h>

#include <windows.h>

ZEND_TSRMLS_CACHE_DEFINE()

static MammothPhpHost host;
static bool started = false;
static bool request_ready = false;
static bool request_restart_failed = false;
// a bailout leaves the engine unusable: nothing runs after one
static bool broken = false;
static zval dispatcher;
static zval hook_dispatcher;
// a plugin can't read more than this in one call
#define MAMMOTH_MAX_READ (16 * 1024 * 1024)
#define MAMMOTH_MAX_CALL_ARGUMENTS 8

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_log, 0, 2, IS_VOID, 0)
ZEND_ARG_TYPE_INFO(0, level, IS_LONG, 0)
ZEND_ARG_TYPE_INFO(0, message, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_listen, 0, 2, IS_VOID, 0)
ZEND_ARG_TYPE_INFO(0, event, IS_LONG, 0)
ZEND_ARG_TYPE_INFO(0, listening, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_available, 0, 1, _IS_BOOL, 0)
ZEND_ARG_TYPE_INFO(0, event, IS_LONG, 0)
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

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_long, 0, 0, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_string, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_memory_read, 0, 2, MAY_BE_STRING | MAY_BE_FALSE)
ZEND_ARG_TYPE_INFO(0, address, IS_LONG, 0)
ZEND_ARG_TYPE_INFO(0, length, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_memory_write, 0, 2, _IS_BOOL, 0)
ZEND_ARG_TYPE_INFO(0, address, IS_LONG, 0)
ZEND_ARG_TYPE_INFO(0, bytes, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_call, 0, 1, IS_LONG, 0)
ZEND_ARG_TYPE_INFO(0, address, IS_LONG, 0)
ZEND_ARG_VARIADIC_TYPE_INFO(0, arguments, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_hook_add, 0, 1, IS_LONG, 0)
ZEND_ARG_TYPE_INFO(0, address, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_hook_remove, 0, 1, IS_VOID, 0)
ZEND_ARG_TYPE_INFO(0, id, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_imgui, 0, 2, IS_ARRAY, 0)
ZEND_ARG_TYPE_INFO(0, op, IS_LONG, 0)
ZEND_ARG_TYPE_INFO(0, arguments, IS_ARRAY, 0)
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

static ZEND_FUNCTION(mammoth_available) {
    zend_long event = 0;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_LONG(event)
    ZEND_PARSE_PARAMETERS_END();
    RETURN_BOOL(host.available((int)event));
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

static ZEND_FUNCTION(mammoth_session) {
    ZEND_PARSE_PARAMETERS_NONE();
    RETURN_LONG(host.session());
}

static ZEND_FUNCTION(mammoth_playing) {
    ZEND_PARSE_PARAMETERS_NONE();
    RETURN_BOOL(host.playing());
}

static ZEND_FUNCTION(mammoth_game_version) {
    ZEND_PARSE_PARAMETERS_NONE();
    RETURN_STRING(host.game_version());
}

static ZEND_FUNCTION(mammoth_game_base) {
    ZEND_PARSE_PARAMETERS_NONE();
    RETURN_LONG((zend_long)host.game_base());
}

static ZEND_FUNCTION(mammoth_memory_read) {
    zend_long address = 0;
    zend_long length = 0;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_LONG(address)
    Z_PARAM_LONG(length)
    ZEND_PARSE_PARAMETERS_END();
    if (length < 0 || length > MAMMOTH_MAX_READ) {
        RETURN_FALSE;
    }
    zend_string* bytes = zend_string_alloc((size_t)length, 0);
    if (!host.memory_read((uint64_t)address, ZSTR_VAL(bytes), (size_t)length)) {
        zend_string_efree(bytes);
        RETURN_FALSE;
    }
    ZSTR_VAL(bytes)[length] = '\0';
    RETURN_NEW_STR(bytes);
}

static ZEND_FUNCTION(mammoth_memory_write) {
    zend_long address = 0;
    char* bytes = NULL;
    size_t length = 0;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_LONG(address)
    Z_PARAM_STRING(bytes, length)
    ZEND_PARSE_PARAMETERS_END();
    RETURN_BOOL(host.memory_write((uint64_t)address, bytes, length));
}

static ZEND_FUNCTION(mammoth_call) {
    zend_long address = 0;
    zval* arguments = NULL;
    uint32_t count = 0;
    ZEND_PARSE_PARAMETERS_START(1, -1)
    Z_PARAM_LONG(address)
    Z_PARAM_VARIADIC('*', arguments, count)
    ZEND_PARSE_PARAMETERS_END();
    uint64_t values[MAMMOTH_MAX_CALL_ARGUMENTS] = {0};
    if (count > MAMMOTH_MAX_CALL_ARGUMENTS) {
        zend_argument_count_error("at most %d arguments can be passed", MAMMOTH_MAX_CALL_ARGUMENTS);
        RETURN_THROWS();
    }
    for (uint32_t index = 0; index < count; ++index) {
        if (Z_TYPE(arguments[index]) != IS_LONG) {
            zend_argument_type_error(index + 2, "must be of type int");
            RETURN_THROWS();
        }
        values[index] = (uint64_t)Z_LVAL(arguments[index]);
    }
    RETURN_LONG((zend_long)host.call((uint64_t)address, values, count));
}

static ZEND_FUNCTION(mammoth_hook_add) {
    zend_long address = 0;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_LONG(address)
    ZEND_PARSE_PARAMETERS_END();
    RETURN_LONG(host.hook_add((uint64_t)address));
}

static ZEND_FUNCTION(mammoth_hook_remove) {
    zend_long id = 0;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_LONG(id)
    ZEND_PARSE_PARAMETERS_END();
    host.hook_remove((int)id);
}

typedef const char* (*ValueCall)(int op, const MammothValue* arguments, size_t count, const MammothValue** results,
                                 size_t* result_count);

// an (op, list of scalars) call to the host, returning its list of scalars; a host error becomes an Error
static void call_with_values(ValueCall call, INTERNAL_FUNCTION_PARAMETERS) {
    zend_long op = 0;
    HashTable* arguments = NULL;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_LONG(op)
    Z_PARAM_ARRAY_HT(arguments)
    ZEND_PARSE_PARAMETERS_END();

    const uint32_t count = zend_hash_num_elements(arguments);
    MammothValue* values = count > 0 ? emalloc(sizeof(MammothValue) * count) : NULL;
    uint32_t index = 0;
    zval* argument = NULL;
    ZEND_HASH_FOREACH_VAL(arguments, argument) {
        MammothValue* value = &values[index++];
        memset(value, 0, sizeof(*value));
        ZVAL_DEREF(argument);
        switch (Z_TYPE_P(argument)) {
        case IS_TRUE:
        case IS_FALSE:
            value->type = MAMMOTH_VALUE_BOOL;
            value->integer = Z_TYPE_P(argument) == IS_TRUE;
            break;
        case IS_LONG:
            value->type = MAMMOTH_VALUE_INT;
            value->integer = Z_LVAL_P(argument);
            break;
        case IS_DOUBLE:
            value->type = MAMMOTH_VALUE_FLOAT;
            value->number = Z_DVAL_P(argument);
            break;
        case IS_STRING:
            value->type = MAMMOTH_VALUE_STRING;
            value->text = Z_STRVAL_P(argument);
            value->length = Z_STRLEN_P(argument);
            break;
        default:
            value->type = MAMMOTH_VALUE_NULL;
            break;
        }
    }
    ZEND_HASH_FOREACH_END();

    const MammothValue* results = NULL;
    size_t result_count = 0;
    const char* error = call((int)op, values, count, &results, &result_count);
    if (values != NULL) {
        efree(values);
    }
    if (error != NULL) {
        zend_throw_error(NULL, "%s", error);
        RETURN_THROWS();
    }
    array_init_size(return_value, (uint32_t)result_count);
    for (size_t result = 0; result < result_count; ++result) {
        const MammothValue* value = &results[result];
        switch (value->type) {
        case MAMMOTH_VALUE_BOOL:
            add_next_index_bool(return_value, value->integer != 0);
            break;
        case MAMMOTH_VALUE_INT:
            add_next_index_long(return_value, value->integer);
            break;
        case MAMMOTH_VALUE_FLOAT:
            add_next_index_double(return_value, value->number);
            break;
        case MAMMOTH_VALUE_STRING:
            add_next_index_stringl(return_value, value->text, value->length);
            break;
        default:
            add_next_index_null(return_value);
            break;
        }
    }
}

static ZEND_FUNCTION(mammoth_imgui) {
    call_with_values(host.imgui, INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

static ZEND_FUNCTION(mammoth_player) {
    call_with_values(host.player, INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

static ZEND_FUNCTION(mammoth_scene) {
    call_with_values(host.scene, INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

static ZEND_FUNCTION(mammoth_set_hook_dispatcher) {
    zend_fcall_info call;
    zend_fcall_info_cache cache;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_FUNC(call, cache)
    ZEND_PARSE_PARAMETERS_END();
    zval_ptr_dtor(&hook_dispatcher);
    ZVAL_COPY(&hook_dispatcher, &call.function_name);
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

#define NATIVE(name, arginfo) ZEND_NS_NAMED_FE("mammoth\\native", name, ZEND_FN(mammoth_##name), arginfo)

// the entries carry their own commas, which clang-format can't see
// clang-format off
static const zend_function_entry native_functions[] = {
    NATIVE(log, arginfo_log)
    NATIVE(listen, arginfo_listen)
    NATIVE(available, arginfo_available)
    NATIVE(send_message, arginfo_send_message)
    NATIVE(in_world, arginfo_in_world)
    NATIVE(grab_cursor, arginfo_cursor)
    NATIVE(release_cursor, arginfo_cursor)
    NATIVE(uninject, arginfo_uninject)
    NATIVE(replace_buffer, arginfo_replace_buffer)
    NATIVE(send_packet, arginfo_send_packet)
    NATIVE(session, arginfo_long)
    NATIVE(playing, arginfo_in_world)
    NATIVE(game_version, arginfo_string)
    NATIVE(game_base, arginfo_long)
    NATIVE(memory_read, arginfo_memory_read)
    NATIVE(memory_write, arginfo_memory_write)
    NATIVE(call, arginfo_call)
    NATIVE(hook_add, arginfo_hook_add)
    NATIVE(hook_remove, arginfo_hook_remove)
    NATIVE(imgui, arginfo_imgui)
    NATIVE(player, arginfo_imgui)
    NATIVE(scene, arginfo_imgui)
    NATIVE(set_hook_dispatcher, arginfo_set_dispatcher)
    NATIVE(set_dispatcher, arginfo_set_dispatcher)
    ZEND_FE_END
};
// clang-format on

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

// opcache only caches for the sapis it knows, and "cli" with opcache.enable_cli is the one that fits a long running
// process; plugins see it as PHP_SAPI
static sapi_module_struct module = {
    .name = "cli",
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

static bool start_request(void) {
    volatile bool ready = false;
    SG(options) |= SAPI_OPTION_NO_CHDIR;
    zend_try {
        ready = php_request_startup() == SUCCESS;
    }
    zend_catch {
        host.log("PHP request startup aborted");
    }
    zend_end_try();
    if (!ready) {
        return false;
    }
    SG(headers_sent) = 1;
    SG(request_info).no_headers = 1;
    ZVAL_UNDEF(&dispatcher);
    ZVAL_UNDEF(&hook_dispatcher);
    request_ready = true;
    broken = false;
    return true;
}

static void release_dispatcher(zval* dispatcher_slot) {
    zval value;
    ZVAL_COPY_VALUE(&value, dispatcher_slot);
    ZVAL_UNDEF(dispatcher_slot);
    zend_try {
        zval_ptr_dtor(&value);
    }
    zend_catch {
        host.log("PHP dispatcher destruction aborted");
    }
    zend_end_try();
}

static bool stop_request(void) {
    if (!request_ready) {
        return true;
    }
    request_ready = false;
    release_dispatcher(&dispatcher);
    release_dispatcher(&hook_dispatcher);
    volatile bool stopped = false;
    zend_try {
        php_request_shutdown(NULL);
        stopped = true;
    }
    zend_catch {
        host.log("PHP request shutdown aborted");
    }
    zend_end_try();
    return stopped;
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
    module.php_ini_path_override = (char*)host.ini_path;
    module.phpinfo_as_text = 1;
    module.additional_functions = native_functions;

    if (module.startup(&module) == FAILURE) {
        sapi_shutdown();
        tsrm_shutdown();
        return false;
    }
    if (!start_request()) {
        php_module_shutdown();
        sapi_shutdown();
        tsrm_shutdown();
        return false;
    }
    request_restart_failed = false;
    started = true;
    return true;
}

bool mammoth_php_execute(const char* path) {
    if (!request_ready || broken) {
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
    if (!request_ready || broken || Z_TYPE(dispatcher) == IS_UNDEF) {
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

void mammoth_php_hook(int id, int64_t* registers, size_t count) {
    if (!request_ready || broken || Z_TYPE(hook_dispatcher) == IS_UNDEF) {
        return;
    }
    zend_try {
        zval parameters[2];
        zval result;
        ZVAL_LONG(&parameters[0], id);
        array_init_size(&parameters[1], (uint32_t)count);
        for (size_t index = 0; index < count; ++index) {
            add_next_index_long(&parameters[1], registers[index]);
        }
        ZVAL_UNDEF(&result);
        // the dispatcher returns the registers it changed, or null
        if (call_user_function(NULL, NULL, &hook_dispatcher, &result, 2, parameters) == SUCCESS &&
            Z_TYPE(result) == IS_ARRAY) {
            for (size_t index = 0; index < count; ++index) {
                zval* value = zend_hash_index_find(Z_ARRVAL(result), index);
                if (value != NULL && Z_TYPE_P(value) == IS_LONG) {
                    registers[index] = Z_LVAL_P(value);
                }
            }
        }
        if (EG(exception) != NULL) {
            host.log("an exception escaped the hook dispatcher");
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
}

bool mammoth_php_restart_request(void) {
    if (!started || request_restart_failed) {
        return false;
    }
    request_restart_failed = !stop_request() || !start_request();
    return !request_restart_failed;
}

void mammoth_php_stop(void) {
    if (!started) {
        return;
    }
    started = false;
    stop_request();
    php_module_shutdown();
    sapi_shutdown();
    tsrm_shutdown();
}
