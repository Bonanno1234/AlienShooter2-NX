#pragma once
#define SYS_gettid 178
static inline long syscall(long, ...) { return 0; }
