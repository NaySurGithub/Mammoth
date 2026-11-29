// the only code that includes php's headers, see Compat.h

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum MammothPhpType {
    MAMMOTH_PHP_INTEGER,
    MAMMOTH_PHP_FLOAT,
    // binary safe, copied into php
    MAMMOTH_PHP_STRING,
} MammothPhpType;

typedef struct MammothPhpArgument {
    MammothPhpType type;
    int64_t integer;
    double number;
    const char* text;
    size_t length;
} MammothPhpArgument;

typedef struct MammothPhpHost {
    void (*write)(const char* text, size_t length);
    void (*log)(const char* message);
    // mammoth\native\* functions
    void (*plugin_log)(int level, const char* text, size_t length);
    void (*listen)(int event, bool listening);
    bool (*available)(int event);
    void (*send_message)(const char* text, size_t length);
    bool (*in_world)(void);
    bool (*grab_cursor)(void);
    bool (*release_cursor)(void);
    void (*uninject)(void);
    void (*replace_buffer)(const char* buffer, size_t length);
    bool (*send_packet)(const char* buffer, size_t length);
    int (*session)(void);
    bool (*playing)(void);
    const char* (*game_version)(void);
    // mammoth\unsafe
    uint64_t (*game_base)(void);
    bool (*memory_read)(uint64_t address, char* out, size_t length);
    bool (*memory_write)(uint64_t address, const char* bytes, size_t length);
    uint64_t (*call)(uint64_t address, const uint64_t* arguments, size_t count);
    int (*hook_add)(uint64_t address);
    void (*hook_remove)(int id);
    // php.ini lines, key=value, applied over the php.ini file
    const char* ini;
    const char* ini_path;
} MammothPhpHost;

// also opens the request every script runs in
bool mammoth_php_start(const MammothPhpHost* host);

// false on a fatal error, an uncaught exception or a failing exit()
bool mammoth_php_execute(const char* path);

// calls the dispatcher the framework registered; true when the event was cancelled
bool mammoth_php_dispatch(int event, const MammothPhpArgument* arguments, size_t count);

// calls the hook dispatcher with the hook's registers, and reads back what it changed
void mammoth_php_hook(int id, int64_t* registers, size_t count);

void mammoth_php_stop(void);

#ifdef __cplusplus
}
#endif
