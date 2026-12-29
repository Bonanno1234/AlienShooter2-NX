#pragma once
#include <EGL/egl.h>
#define RTLD_LAZY 1
#define RTLD_NOW  2
#define RTLD_GLOBAL 0
static inline void* dlopen(const char*, int) { return (void*)1; }
static inline int dlclose(void*) { return 0; }
static inline void* dlsym(void*, const char* name) { return (void*)eglGetProcAddress(name); }
static inline const char* dlerror(void) { return "unsupported on Switch"; }
