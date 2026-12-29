#pragma once
#ifdef __ANDROID__
#include <android/log.h>
#define NFS_RUNTIME_LOG __android_log_print
#else
#include <cstdio>
#include <cstdarg>
constexpr int ANDROID_LOG_INFO = 4, ANDROID_LOG_WARN = 5, ANDROID_LOG_ERROR = 6;
inline int runtimeLog(int prio, const char* tag, const char* format, ...) {
#ifdef __SWITCH__
    if (prio <= ANDROID_LOG_INFO) return 0;
#else
    (void)prio;
#endif
    std::fprintf(stdout,"[%s] ",tag);
    va_list args; va_start(args,format);
    int result=std::vfprintf(stdout,format,args); va_end(args);
    std::fputc('\n',stdout); return result;
}
#define NFS_RUNTIME_LOG runtimeLog
#endif
