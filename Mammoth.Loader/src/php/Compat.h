// php's windows headers expect msvc; the c abi is the same for mingw on x64
// gcc ignores __declspec(thread): php's thread cache is a plain global, fine while php stays on the window thread

#pragma once

#include <_mingw.h>
#include <intrin.h>
#include <sys/types.h>

// mingw's __forceinline carries extern, php writes __forceinline static
#undef __forceinline
#define __forceinline inline __attribute__((__always_inline__))

#define __assume(condition)                                                                                            \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            __builtin_unreachable();                                                                                   \
        }                                                                                                              \
    } while (0)

// php declares an int pid_t, mingw already has a 64 bit one
#define pid_t php_pid_t

// msvc intrinsics missing from mingw's intrin.h
static inline char _InterlockedExchange8(volatile char* target, char value) {
    return __atomic_exchange_n(target, value, __ATOMIC_SEQ_CST);
}

static inline char _InterlockedCompareExchange8(volatile char* target, char value, char expected) {
    __atomic_compare_exchange_n(target, &expected, value, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;
}
