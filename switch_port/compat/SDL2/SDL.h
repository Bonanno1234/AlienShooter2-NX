#pragma once
#include <stdint.h>
#include <stddef.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint8_t  Uint8;
typedef uint16_t Uint16;
typedef uint32_t Uint32;
typedef uint64_t Uint64;
typedef int8_t   Sint8;
typedef int16_t  Sint16;
typedef int32_t  Sint32;
typedef int64_t  Sint64;
typedef uint32_t SDL_AudioDeviceID;
typedef uint32_t SDL_AudioFormat;

typedef struct SDL_Window SDL_Window;
typedef void* SDL_GLContext;

#define AUDIO_F32SYS 0x8120
#define SDL_AUDIO_ALLOW_ANY_CHANGE 0x0F

typedef void (*SDL_AudioCallback)(void* userdata, Uint8* stream, int len);

typedef struct SDL_AudioSpec {
    int freq;
    SDL_AudioFormat format;
    Uint8 channels;
    Uint8 silence;
    Uint16 samples;
    Uint16 padding;
    Uint32 size;
    SDL_AudioCallback callback;
    void* userdata;
} SDL_AudioSpec;

static inline Uint32 SDL_GetTicks(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (Uint32)((uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u);
}
static inline void SDL_Delay(Uint32 ms) {
    struct timespec ts = { (time_t)(ms / 1000u), (long)((ms % 1000u) * 1000000u) };
    nanosleep(&ts, NULL);
}
static inline SDL_AudioDeviceID SDL_OpenAudioDevice(const char*, int, const SDL_AudioSpec*, SDL_AudioSpec*, int) { return 0; }
static inline void SDL_PauseAudioDevice(SDL_AudioDeviceID, int) {}
static inline void SDL_CloseAudioDevice(SDL_AudioDeviceID) {}
static inline const char* SDL_GetError(void) { return ""; }

#ifdef __cplusplus
}
#endif
