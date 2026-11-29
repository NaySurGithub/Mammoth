// the only code that includes php's headers, see Compat.h

#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MammothPhpHost {
    void (*write)(const char* text, size_t length);
    void (*log)(const char* message);
    // php.ini lines, key=value
    const char* ini;
} MammothPhpHost;

// also opens the request every script runs in
bool mammoth_php_start(const MammothPhpHost* host);

// false on a fatal error, an uncaught exception or a failing exit()
bool mammoth_php_execute(const char* path);

void mammoth_php_stop(void);

#ifdef __cplusplus
}
#endif
