// the only code that includes php's headers, see Compat.h

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MammothPhpArgument {
    bool is_float;
    int64_t integer;
    double number;
} MammothPhpArgument;

typedef struct MammothPhpHost {
    void (*write)(const char* text, size_t length);
    void (*log)(const char* message);
    // mammoth\native\* functions
    void (*plugin_log)(int level, const char* text, size_t length);
    void (*listen)(int event, bool listening);
    void (*send_message)(const char* text, size_t length);
    bool (*in_world)(void);
    bool (*grab_cursor)(void);
    bool (*release_cursor)(void);
    void (*uninject)(void);
    // php.ini lines, key=value
    const char* ini;
} MammothPhpHost;

// also opens the request every script runs in
bool mammoth_php_start(const MammothPhpHost* host);

// false on a fatal error, an uncaught exception or a failing exit()
bool mammoth_php_execute(const char* path);

// calls the dispatcher the framework registered; true when the event was cancelled
bool mammoth_php_dispatch(int event, const MammothPhpArgument* arguments, size_t count);

void mammoth_php_stop(void);

#ifdef __cplusplus
}
#endif
