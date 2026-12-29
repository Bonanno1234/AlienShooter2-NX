// Alien Shooter 2: Reloaded — Native Nintendo Switch Host (libnx + EGL/GLES2 + audout + Twin-Stick + Touch + swkbd)
#include <switch.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <unistd.h>
#include <sys/stat.h>

#include "guest_runtime.h"
#include "guest_boot_worker.h"
#include "d3d9_bridge.h"
#include "d3d9_gles.h"

namespace {

constexpr const char* kBaseDir   = "sdmc:/switch/alienshooter2";
constexpr const char* kGameDir   = "sdmc:/switch/alienshooter2/gamedata";
constexpr const char* kExePath   = "sdmc:/switch/alienshooter2/gamedata/AlienShooter.exe";
constexpr const char* kLogPath   = "sdmc:/switch/alienshooter2/log.txt";

// DirectInput scan codes (matching as2_controls.h)
enum : unsigned {
    DIK_ESC   = 0x01,
    DIK_TAB   = 0x0f,
    DIK_W     = 0x11,
    DIK_R     = 0x13,
    DIK_I     = 0x17,
    DIK_ENTER = 0x1c,
    DIK_A     = 0x1e,
    DIK_S     = 0x1f,
    DIK_D     = 0x20,
    DIK_F     = 0x21,
    DIK_SPACE = 0x39,
};

inline float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

// Fullscreen 16:9 viewport inside 1280x720 (handheld) or 1920x1080 (docked)
// Set AS2_KEEP_ASPECT=1 to restore 4:3 pillarbox mapping.
struct Viewport {
    int x = 0, y = 0, w = 1280, h = 720;
    int screenW = 1280, screenH = 720;
};

static Viewport calcViewport(int sw, int sh) {
    Viewport v;
    v.screenW = sw;
    v.screenH = sh;
    static const bool keepAspect = [] { const char* e = std::getenv("AS2_KEEP_ASPECT"); return e && e[0] == '1'; }();
    if (!keepAspect) {
        v.x = 0;
        v.y = 0;
        v.w = sw;
        v.h = sh;
        return v;
    }
    const float target = 4.f / 3.f;
    if (float(sw) / float(sh) >= target) {
        v.h = sh;
        v.w = int(float(sh) * target + 0.5f);
        v.x = (sw - v.w) / 2;
        v.y = 0;
    } else {
        v.w = sw;
        v.h = int(float(sw) / target + 0.5f);
        v.x = 0;
        v.y = (sh - v.h) / 2;
    }
    return v;
}

static bool initEgl(EGLDisplay& dpy, EGLSurface& surf, EGLContext& ctx, int& outW, int& outH) {
    NWindow* win = nwindowGetDefault();
    const bool docked = (appletGetOperationMode() == AppletOperationMode_Console);
    const u32 targetW = docked ? 1920u : 1280u;
    const u32 targetH = docked ? 1080u : 720u;
    nwindowSetDimensions(win, targetW, targetH);

    dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (dpy == EGL_NO_DISPLAY) return false;
    if (!eglInitialize(dpy, nullptr, nullptr)) return false;

    const EGLint cfgAttr[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
        EGL_RED_SIZE,        8,
        EGL_GREEN_SIZE,      8,
        EGL_BLUE_SIZE,       8,
        EGL_ALPHA_SIZE,      8,
        EGL_DEPTH_SIZE,      24,
        EGL_STENCIL_SIZE,    8,
        EGL_NONE
    };
    EGLConfig cfg = nullptr;
    EGLint numCfg = 0;
    if (!eglChooseConfig(dpy, cfgAttr, &cfg, 1, &numCfg) || numCfg < 1) return false;

    const EGLint ctxAttr2[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctxAttr2);
    if (ctx == EGL_NO_CONTEXT) return false;

    surf = eglCreateWindowSurface(dpy, cfg, win, nullptr);
    if (surf == EGL_NO_SURFACE) return false;

    if (!eglMakeCurrent(dpy, surf, surf, ctx)) return false;
    eglSwapInterval(dpy, 0);

    outW = 0;
    outH = 0;
    eglQuerySurface(dpy, surf, EGL_WIDTH, &outW);
    eglQuerySurface(dpy, surf, EGL_HEIGHT, &outH);
    if (outW <= 0 || outH <= 0) {
        outW = static_cast<int>(targetW);
        outH = static_cast<int>(targetH);
    }
    return true;
}

// Launch Nintendo Switch native software keyboard (for profile name entry)
static void openSwitchKeyboard() {
    SwkbdConfig kbd;
    if (R_FAILED(swkbdCreate(&kbd, 0))) return;
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetHeaderText(&kbd, "Enter Profile Name");
    swkbdConfigSetStringLenMax(&kbd, 20);
    char buf[64] = {};
    if (R_SUCCEEDED(swkbdShow(&kbd, buf, sizeof(buf)))) {
        std::vector<uint32_t> chars;
        for (size_t i = 0; buf[i] != '\0'; ++i) {
            chars.push_back(static_cast<unsigned char>(buf[i]));
        }
        if (!chars.empty()) typeGuestText(chars);
    }
    swkbdClose(&kbd);
}

struct CheatTyper {
    std::string queue;
    float timer = 0.f;

    void enqueue(const char* code) {
        if (!code || !code[0]) return;
        queue += code;
    }

    void tick(float dt) {
        if (queue.empty()) return;
        timer -= dt;
        if (timer <= 0.f) {
            uint32_t ch = static_cast<unsigned char>(queue.front());
            queue.erase(queue.begin());
            typeGuestText({ch});
            timer = 0.045f; // 45 ms per char so GetKey() captures every letter reliably
        }
    }
};

struct SwitchControls {
    bool keyW = false, keyA = false, keyS = false, keyD = false;
    bool leftClick = false, rightClick = false;
    bool touchActive = false;
    float aimVx = 0.f, aimVy = 0.f;
    CheatTyper cheats;

    void setKey(bool& state, unsigned dik, bool down) {
        if (state != down) { state = down; setGuestKey(dik, down); }
    }

    void update(const PadState& pad, const Viewport& vp, float dt) {
        cheats.tick(dt);

        const u64 kHeld = padGetButtons(&pad);
        const u64 kDown = padGetButtonsDown(&pad);
        const u64 kUp   = padGetButtonsUp(&pad);

        // Built-in Cheat Hotkeys: Hold L + R together, then press a button
        const bool cheatMod = ((kHeld & HidNpadButton_L) && (kHeld & HidNpadButton_R));
        if (cheatMod) {
            if (kDown & HidNpadButton_Up)    cheats.enqueue("st2");     // Invincibility
            if (kDown & HidNpadButton_Down)  cheats.enqueue("st1");     // +15,000 HP
            if (kDown & HidNpadButton_Left)  cheats.enqueue("stammo");  // Add Ammo
            if (kDown & HidNpadButton_Right) cheats.enqueue("stm");     // +100,000 Money
            if (kDown & HidNpadButton_A)     cheats.enqueue("stgod");   // Max Skills (100/200) + 50,000 Money
            if (kDown & HidNpadButton_X)     cheats.enqueue("stk9");    // Kill All Monsters on Map
            if (kDown & HidNpadButton_Y)     cheats.enqueue("stshop");  // Open Shop in Level
            if (kDown & HidNpadButton_B)     cheats.enqueue("stexp");   // Next Level EXP
            if (kDown & HidNpadButton_Plus)  cheats.enqueue("stwnn");   // Instant Win Level
            if (kDown & HidNpadButton_Minus) cheats.enqueue("cheats");  // +50 Speed Skill
            return;
        }

        const HidAnalogStickState ls = padGetStickPos(&pad, 0);
        const HidAnalogStickState rs = padGetStickPos(&pad, 1);

        // Movement: Left Stick + D-Pad -> WASD
        constexpr int kMoveDead = 9000;
        const bool w = (kHeld & HidNpadButton_Up)    || (ls.y >  kMoveDead);
        const bool s = (kHeld & HidNpadButton_Down)  || (ls.y < -kMoveDead);
        const bool a = (kHeld & HidNpadButton_Left)  || (ls.x < -kMoveDead);
        const bool d = (kHeld & HidNpadButton_Right) || (ls.x >  kMoveDead);
        setKey(keyW, DIK_W, w);
        setKey(keyS, DIK_S, s);
        setKey(keyA, DIK_A, a);
        setKey(keyD, DIK_D, d);

        // Face & shoulder buttons
        if (kDown & HidNpadButton_A)     setGuestKey(DIK_SPACE, true);
        if (kUp   & HidNpadButton_A)     setGuestKey(DIK_SPACE, false);
        if (kDown & HidNpadButton_B)     setGuestKey(DIK_ENTER, true);
        if (kUp   & HidNpadButton_B)     setGuestKey(DIK_ENTER, false);
        if (kDown & HidNpadButton_X)     setGuestKey(DIK_R, true);
        if (kUp   & HidNpadButton_X)     setGuestKey(DIK_R, false);
        if (kDown & HidNpadButton_Y)     setGuestKey(DIK_I, true);
        if (kUp   & HidNpadButton_Y)     setGuestKey(DIK_I, false);
        if (kDown & HidNpadButton_StickL) setGuestKey(DIK_F, true);
        if (kUp   & HidNpadButton_StickL) setGuestKey(DIK_F, false);
        if (kDown & HidNpadButton_Plus)  setGuestKey(DIK_ESC, true);
        if (kUp   & HidNpadButton_Plus)  setGuestKey(DIK_ESC, false);
        if (kDown & HidNpadButton_Minus) setGuestKey(DIK_TAB, true);
        if (kUp   & HidNpadButton_Minus) setGuestKey(DIK_TAB, false);

        if (kDown & HidNpadButton_L) turnGuestWheel(-1);
        if (kDown & HidNpadButton_R) turnGuestWheel(1);

        // R3 -> Native Switch software keyboard for profile name or custom cheat code
        if (kDown & HidNpadButton_StickR) openSwitchKeyboard();

        // Aiming / Pointer: Right Stick — smooth, progressive cursor with velocity smoothing
        constexpr float kAimDead = 3000.f / 32767.f;
        const float ax = float(rs.x) / 32767.f;
        const float ay = -float(rs.y) / 32767.f; // invert Y (Switch stick +Y is up)
        const float len = std::sqrt(ax * ax + ay * ay);
        float targetVx = 0.f, targetVy = 0.f;
        if (len >= kAimDead) {
            const float mag = clamp01((len - kAimDead) / (1.f - kAimDead));
            // Progressive curve: ultra-fine micro-aim on slight tilt, smooth ramp to full speed
            const float curve = 0.12f * mag + 0.38f * mag * mag + 0.50f * mag * mag * mag;
            const float baseSpeed = guestCursorIsCrosshair() ? 0.80f : 0.62f;
            const float speed = baseSpeed * curve;
            const float aspect = (vp.h > 0) ? (float(vp.w) / float(vp.h)) : (16.f / 9.f);
            targetVx = (ax / len) * speed;
            targetVy = (ay / len) * speed * aspect;
        }
        const float smoothRate = (len >= kAimDead) ? 18.f : 28.f;
        const float alpha = clamp01(dt * smoothRate);
        aimVx += (targetVx - aimVx) * alpha;
        aimVy += (targetVy - aimVy) * alpha;
        if (std::fabs(aimVx) > 0.002f || std::fabs(aimVy) > 0.002f) {
            float px = 0.5f, py = 0.5f;
            getGuestPointer(px, py);
            px = clamp01(px + aimVx * dt);
            py = clamp01(py + aimVy * dt);
            setGuestPointer(px, py, 1);
        } else {
            aimVx = 0.f;
            aimVy = 0.f;
        }

        // Triggers: ZR = Fire / Left Click, ZL = Move-To / Right Click
        const bool wantFire = (kHeld & HidNpadButton_ZR) != 0;
        if (wantFire != leftClick) {
            leftClick = wantFire;
            float px = 0.5f, py = 0.5f;
            getGuestPointer(px, py);
            setGuestPointer(px, py, wantFire ? 0 : 2);
        }
        const bool wantRight = (kHeld & HidNpadButton_ZL) != 0;
        if (wantRight != rightClick) {
            rightClick = wantRight;
            setGuestRightButton(wantRight);
        }

        // Direct Touchscreen support (mapped to 4:3 game viewport)
        HidTouchScreenState touchState{};
        if (hidGetTouchScreenStates(&touchState, 1) && touchState.count > 0) {
            const float tx = float(touchState.touches[0].x);
            const float ty = float(touchState.touches[0].y);
            // Switch touchscreen coordinates are always 1280x720
            const Viewport tv = calcViewport(1280, 720);
            const float nx = clamp01((tx - float(tv.x)) / float(tv.w));
            const float ny = clamp01((ty - float(tv.y)) / float(tv.h));
            if (!touchActive) {
                touchActive = true;
                setGuestPointer(nx, ny, 0);
            } else {
                setGuestPointer(nx, ny, 1);
            }
            (void)vp;
        } else if (touchActive) {
            touchActive = false;
            float px = 0.5f, py = 0.5f;
            getGuestPointer(px, py);
            setGuestPointer(px, py, 2);
        }
    }
};

} // namespace

static EGLDisplay g_switchDpy = EGL_NO_DISPLAY;
static EGLSurface g_switchSurf = EGL_NO_SURFACE;
static EGLContext g_switchCtx = EGL_NO_CONTEXT;
static int g_switchScreenW = 1280;
static int g_switchScreenH = 720;

// Entry hooks invoked by d3d9_gles on Nintendo Switch
#include <exception>

extern "C" {
    extern char _start[];
    alignas(16) u8 __nx_exception_stack[0x8000];
    u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);

    void __libnx_exception_handler(ThreadExceptionDump* ctx) {
        const u64 base = reinterpret_cast<u64>(_start);
        const u64 pc   = ctx->pc.x;
        const u64 lr   = ctx->lr.x;
        const u64 far  = ctx->far.x;
        const u64 sp   = ctx->sp.x;
        char buf[512];
        int len = std::snprintf(buf, sizeof(buf),
            "\n[AS2-NX] === FATAL ARM64 EXCEPTION ===\n"
            "  error_desc = 0x%x\n"
            "  base       = 0x%016llx\n"
            "  pc         = 0x%016llx (off=0x%llx)\n"
            "  lr         = 0x%016llx (off=0x%llx)\n"
            "  far        = 0x%016llx\n"
            "  sp         = 0x%016llx\n"
            "  x0=0x%llx x1=0x%llx x2=0x%llx x3=0x%llx\n",
            ctx->error_desc,
            static_cast<unsigned long long>(base),
            static_cast<unsigned long long>(pc),
            static_cast<unsigned long long>(pc >= base ? pc - base : 0),
            static_cast<unsigned long long>(lr),
            static_cast<unsigned long long>(lr >= base ? lr - base : 0),
            static_cast<unsigned long long>(far),
            static_cast<unsigned long long>(sp),
            static_cast<unsigned long long>(ctx->cpu_gprs[0].x),
            static_cast<unsigned long long>(ctx->cpu_gprs[1].x),
            static_cast<unsigned long long>(ctx->cpu_gprs[2].x),
            static_cast<unsigned long long>(ctx->cpu_gprs[3].x));
        if (len > 0) {
            std::fwrite(buf, 1, static_cast<size_t>(len), stdout);
            std::fflush(stdout);
        }
        svcExitProcess();
    }

    void dxvkAndroidSetWindow(void*);
    void dxvkAndroidSetRenderSize(uint32_t, uint32_t);
    void* SDL_GL_GetProcAddress(const char* name) {
        return reinterpret_cast<void*>(eglGetProcAddress(name));
    }
    bool switchEglMakeCurrent() {
        // Pin GLES2/Mesa render thread to dedicated Switch Core 2
        svcSetThreadCoreMask(CUR_THREAD_HANDLE, 2, 1u << 2);
        if (g_switchDpy == EGL_NO_DISPLAY) {
            int sw = 1280, sh = 720;
            if (!initEgl(g_switchDpy, g_switchSurf, g_switchCtx, sw, sh)) {
                std::printf("[AS2-NX] FATAL: initEgl on render thread failed (err=0x%x)\n", eglGetError());
                return false;
            }
            g_switchScreenW = sw;
            g_switchScreenH = sh;
            std::printf("[AS2-NX] EGL initialized directly on render thread (%dx%d)\n", sw, sh);
            return true;
        }
        if (g_switchSurf == EGL_NO_SURFACE || g_switchCtx == EGL_NO_CONTEXT)
            return false;
        if (!eglMakeCurrent(g_switchDpy, g_switchSurf, g_switchSurf, g_switchCtx))
            return false;
        eglSwapInterval(g_switchDpy, 0);
        return true;
    }
    void switchEglReleaseCurrent() {
        if (g_switchDpy != EGL_NO_DISPLAY) {
            eglMakeCurrent(g_switchDpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            if (g_switchCtx != EGL_NO_CONTEXT) { eglDestroyContext(g_switchDpy, g_switchCtx); g_switchCtx = EGL_NO_CONTEXT; }
            if (g_switchSurf != EGL_NO_SURFACE) { eglDestroySurface(g_switchDpy, g_switchSurf); g_switchSurf = EGL_NO_SURFACE; }
            eglTerminate(g_switchDpy);
            g_switchDpy = EGL_NO_DISPLAY;
        }
    }
    void switchEglSwapBuffers() {
        static int swapCount = 0;
        const int n = ++swapCount;
        if (n <= 5) {
            std::printf("[AS2-NX] switchEglSwapBuffers #%d enter\n", n);
        }
        if (g_switchDpy != EGL_NO_DISPLAY && g_switchSurf != EGL_NO_SURFACE) {
            const EGLBoolean ok = eglSwapBuffers(g_switchDpy, g_switchSurf);
            if (n <= 5) {
                std::printf("[AS2-NX] switchEglSwapBuffers #%d done (ok=%d err=0x%x)\n", n, int(ok), eglGetError());
            }
        }
    }
    void switchEglGetSize(int* w, int* h) {
        if (w) *w = g_switchScreenW;
        if (h) *h = g_switchScreenH;
    }
    static bool g_clkrstInited = false;
    static bool g_clkrstOk = false;
    static ClkrstSession g_cpuClkSession{};
    static ClkrstSession g_gpuClkSession{};

    static void switchClkrstEnsureInit() {
        if (g_clkrstInited) return;
        g_clkrstInited = true;
        if (R_SUCCEEDED(clkrstInitialize())) {
            const bool cpuOk = R_SUCCEEDED(clkrstOpenSession(&g_cpuClkSession, PcvModuleId_CpuBus, 3));
            const bool gpuOk = R_SUCCEEDED(clkrstOpenSession(&g_gpuClkSession, PcvModuleId_GPU, 3));
            if (cpuOk && gpuOk) {
                g_clkrstOk = true;
            } else {
                if (cpuOk) clkrstCloseSession(&g_cpuClkSession);
                if (gpuOk) clkrstCloseSession(&g_gpuClkSession);
                clkrstExit();
            }
        }
    }

    static void switchClkrstShutdown() {
        if (g_clkrstOk) {
            clkrstSetClockRate(&g_cpuClkSession, 1020000000u);
            clkrstSetClockRate(&g_gpuClkSession, 307200000u);
            clkrstCloseSession(&g_cpuClkSession);
            clkrstCloseSession(&g_gpuClkSession);
            clkrstExit();
            g_clkrstOk = false;
        }
    }

    void switchSetFastLoad(bool fast) {
        static std::atomic<int> s_mode{-1};
        static std::atomic<int> s_logCount{0};
        const int want = fast ? 1 : 0;
        if (s_mode.exchange(want, std::memory_order_relaxed) != want) {
            switchClkrstEnsureInit();
            if (g_clkrstOk) {
                // Keep APM in Normal so it doesn't fight clkrst GPU rate.
                appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
                // Cool & battery-friendly 40+ FPS profile:
                // Gameplay: 1581 MHz CPU + 384 MHz GPU; Loading/Boot: 1785 MHz CPU + 307 MHz GPU.
                const u32 targetCpu = fast ? 1785000000u : 1581000000u;
                const u32 targetGpu = fast ? 307200000u  : 384000000u;
                clkrstSetClockRate(&g_cpuClkSession, targetCpu);
                clkrstSetClockRate(&g_gpuClkSession, targetGpu);
                u32 actualCpu = 0, actualGpu = 0;
                clkrstGetClockRate(&g_cpuClkSession, &actualCpu);
                clkrstGetClockRate(&g_gpuClkSession, &actualGpu);
                if (s_logCount.fetch_add(1, std::memory_order_relaxed) < 12) {
                    std::printf("[AS2-NX] Clock mode (clkrst) -> %s (CPU %u MHz / GPU %u MHz)\n",
                                fast ? "FastLoad" : "Gameplay",
                                unsigned(actualCpu / 1000000u), unsigned(actualGpu / 1000000u));
                }
            } else {
                appletSetCpuBoostMode(fast ? ApmCpuBoostMode_FastLoad : ApmCpuBoostMode_Normal);
                if (s_logCount.fetch_add(1, std::memory_order_relaxed) < 12) {
                    std::printf("[AS2-NX] Clock mode (apm) -> %s\n", fast ? "FastLoad (1785 MHz CPU / 76 MHz GPU)" : "Normal (1020 MHz CPU / 307 MHz GPU)");
                }
            }
        }
    }
    bool switchGetSystemFont(const unsigned char** outPtr, size_t* outSize) {
        static PlFontData fontData{};
        static bool loaded = false;
        if (!loaded) {
            if (R_SUCCEEDED(plGetSharedFontByType(&fontData, PlSharedFontType_Standard)) && fontData.address && fontData.size > 0) {
                loaded = true;
            }
        }
        if (!loaded) return false;
        if (outPtr) *outPtr = static_cast<const unsigned char*>(fontData.address);
        if (outSize) *outSize = fontData.size;
        return true;
    }
}

static void switchTerminateHandler() {
    const char* msg = "unknown exception";
    try {
        auto ep = std::current_exception();
        if (ep) std::rethrow_exception(ep);
    } catch (const std::exception& e) {
        msg = e.what();
    } catch (...) {
        msg = "non-std::exception";
    }
    std::fprintf(stdout, "\n[AS2-NX] === UNCAUGHT C++ TERMINATE ===\n  what: %s\n", msg);
    std::fflush(stdout);
    svcExitProcess();
}

static void patchKeyValueInFile(const char* path, const char* key, const char* val) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return;
    std::fseek(f, 0, SEEK_END);
    const long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 2 * 1024 * 1024) { std::fclose(f); return; }
    std::string data(static_cast<size_t>(sz), '\0');
    if (std::fread(&data[0], 1, data.size(), f) != data.size()) { std::fclose(f); return; }
    std::fclose(f);
    const std::string needle = std::string(key) + "=";
    size_t pos = data.find(needle);
    if (pos == std::string::npos) return;
    size_t valStart = pos + needle.size();
    size_t valEnd = valStart;
    while (valEnd < data.size() && data[valEnd] >= '0' && data[valEnd] <= '9') ++valEnd;
    if (data.compare(valStart, valEnd - valStart, val) == 0) return;
    data.replace(valStart, valEnd - valStart, val);
    FILE* out = std::fopen(path, "wb");
    if (out) {
        std::fwrite(data.data(), 1, data.size(), out);
        std::fclose(out);
    }
}

int main(int, char**) {
    // Pin main input/event loop to Core 0 (Core 1 = game CPU, Core 2 = GLES2 render)
    svcSetThreadCoreMask(CUR_THREAD_HANDLE, 0, 1u << 0);
    std::set_terminate(switchTerminateHandler);
    mkdir(kBaseDir, 0777);
    mkdir((std::string(kBaseDir) + "/saves").c_str(), 0777);

    // Redirect stdout & stderr to a single buffered log.txt handle (fast SD I/O; flushed on exit/crash)
    static char s_logBuf[8192];
    static char s_errBuf[8192];
    if (std::freopen(kLogPath, "w", stdout)) {
        std::setvbuf(stdout, s_logBuf, _IOFBF, sizeof(s_logBuf));
        dup2(STDOUT_FILENO, STDERR_FILENO);
        std::setvbuf(stderr, s_errBuf, _IOFBF, sizeof(s_errBuf));
    }

    // Initialize shared system font service for crisp TrueType UI text
    plInitialize(PlServiceType_User);

    u64 totalMem = 0;
    svcGetInfo(&totalMem, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
    const AppletType atype = appletGetAppletType();
    std::printf("[AS2-NX] Alien Shooter 2: Reloaded (Nintendo Switch Port By Bonano)\n");
    std::printf("[AS2-NX] AppletType=%d TotalMemory=%llu MB\n", int(atype), static_cast<unsigned long long>(totalMem >> 20));
    std::fflush(stdout);

    // Enforce clean 800x600 UI layout in config & any existing save file
    patchKeyValueInFile((std::string(kGameDir) + "/AlienShooter.cfg").c_str(), "DefaultScreenX", "800");
    patchKeyValueInFile((std::string(kGameDir) + "/AlienShooter.cfg").c_str(), "DefaultScreenY", "600");
    patchKeyValueInFile((std::string(kGameDir) + "/Saves/_global.dat").c_str(), "iScreenX", "800");
    patchKeyValueInFile((std::string(kGameDir) + "/Saves/_global.dat").c_str(), "iScreenY", "600");
    patchKeyValueInFile((std::string(kGameDir) + "/Saves/_global.dat.bak").c_str(), "iScreenX", "800");
    patchKeyValueInFile((std::string(kGameDir) + "/Saves/_global.dat.bak").c_str(), "iScreenY", "600");

    // Start in FastLoad (1785 MHz CPU) for fast boot/loading; Present() auto-switches to Normal (full GPU clock) during gameplay
    switchSetFastLoad(true);

    // Initialize input (Pro Controller + Handheld + Dual Joy-Con)
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    hidInitializeTouchScreen();

    // Determine screen dimensions (EGL itself is created directly on the render thread to avoid cross-thread Mesa/nvdrv issues)
    const bool docked = (appletGetOperationMode() == AppletOperationMode_Console);
    const int screenW = docked ? 1920 : 1280;
    const int screenH = docked ? 1080 : 720;
    g_switchScreenW = screenW;
    g_switchScreenH = screenH;
    std::printf("[AS2-NX] Screen target %dx%d (EGL will init on render thread)\n", screenW, screenH);

    // Configure D3D9 GLES bridge before starting the guest runtime
    setD3D9Renderer("gles");
    setD3D9Compatibility(true, 1);
    setD3D9HostWindow(static_cast<void*>(nwindowGetDefault()));
    setD3D9RenderSize(800, 600);
    acknowledgeD3D9Surface(true);

    const Viewport vp = calcViewport(screenW, screenH);
    setGuestDisplaySize(800, 600);
    setGuestResolution(800, 600);
    setGuestFrameLimit(60);
    setGuestLanguage("English");
    setGuestWidescreen(false);

    // Verify executable exists before launching worker
    struct stat st{};
    if (stat(kExePath, &st) != 0) {
        std::printf("[AS2-NX] FATAL: Missing %s\n", kExePath);
        return 1;
    }
    std::printf("[AS2-NX] Found %s (%ld bytes)\n", kExePath, long(st.st_size));

    // Change working directory to gamedata so relative asset opens work cleanly
    chdir(kGameDir);

    // Boot the statically recompiled game engine on a dedicated worker thread
    GuestBootWorker worker;
    try {
        worker.start(kExePath);
    } catch (const std::exception& ex) {
        std::printf("[AS2-NX] FATAL: worker.start failed: %s\n", ex.what());
        return 1;
    }

    SwitchControls controls;
    u64 prevTick = armGetSystemTick();
    const double tickFreq = double(armGetSystemTickFreq());

    while (appletMainLoop()) {
        const u64 now = armGetSystemTick();
        float dt = float(double(now - prevTick) / tickFreq);
        prevTick = now;
        if (dt > 0.1f) dt = 0.1f;

        padUpdate(&pad);
        const u64 held = padGetButtons(&pad);
        // Safe exit combo: Plus + Minus together
        if ((held & HidNpadButton_Plus) && (held & HidNpadButton_Minus)) break;

        controls.update(pad, vp, dt);

        if (worker.isFinished()) {
            std::printf("[AS2-NX] Worker finished: %s\n", worker.status().c_str());
            break;
        }

        svcSleepThread(4000000ULL); // ~4 ms poll interval (render thread drives swap)
    }

    quiesceGuestFilesForExit(2000);
    requestGuestRuntimeStop();

    if (g_switchDpy != EGL_NO_DISPLAY) {
        eglMakeCurrent(g_switchDpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (g_switchCtx != EGL_NO_CONTEXT) eglDestroyContext(g_switchDpy, g_switchCtx);
        if (g_switchSurf != EGL_NO_SURFACE) eglDestroySurface(g_switchDpy, g_switchSurf);
        eglTerminate(g_switchDpy);
    }
    plExit();
    switchClkrstShutdown();
    appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
    std::fflush(stdout);
    return 0;
}
