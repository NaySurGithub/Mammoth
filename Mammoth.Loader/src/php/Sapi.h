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

typedef enum MammothValueType {
    MAMMOTH_VALUE_NULL,
    MAMMOTH_VALUE_BOOL,
    MAMMOTH_VALUE_INT,
    MAMMOTH_VALUE_FLOAT,
    MAMMOTH_VALUE_STRING,
} MammothValueType;

// a php scalar both ways; strings point into memory the sender keeps alive for the call
typedef struct MammothValue {
    MammothValueType type;
    int64_t integer;
    double number;
    const char* text;
    size_t length;
} MammothValue;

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
    // mammoth\imgui: null on success, otherwise the error to throw
    const char* (*imgui)(int op, const MammothValue* arguments, size_t count, const MammothValue** results,
                         size_t* result_count);
    // mammoth\player: the local player's state and actions, same calling convention as imgui
    const char* (*player)(int op, const MammothValue* arguments, size_t count, const MammothValue** results,
                          size_t* result_count);
    // mammoth\scene: drawing in the world with depth, same calling convention as imgui
    const char* (*scene)(int op, const MammothValue* arguments, size_t count, const MammothValue** results,
                         size_t* result_count);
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

bool mammoth_php_restart_request(void);
void mammoth_php_stop(void);

#ifdef __cplusplus
}
#endif
