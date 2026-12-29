#pragma once
#include "guest_runtime.h"
#include <pthread.h>
#include <mutex>
#include <string>
#include <stdexcept>
#include <atomic>

#ifdef __SWITCH__
#include <switch.h>
#endif

class GuestBootWorker {
    pthread_t thread_{};
    bool started_=false;
    std::atomic<bool> finished_{false};
    std::mutex mutex_;
    std::string executable_,status_="Arranque CRT pendiente";
    static void* run(void* context) {
#ifdef __SWITCH__
        // Pin lifted game CPU thread to dedicated Switch Core 1 (Core 0 = main/audio, Core 2 = GLES2 render)
        svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 1u << 1);
#endif
        auto& self=*static_cast<GuestBootWorker*>(context);
        auto result=connectGuestRuntime(self.executable_.c_str());
        {
            std::lock_guard<std::mutex> guard(self.mutex_);
            self.status_=result;
        }
        self.finished_.store(true, std::memory_order_release);
        return nullptr;
    }
public:
    ~GuestBootWorker(){if(started_){requestGuestRuntimeStop();pthread_join(thread_,nullptr);}}
    void start(const std::string& executable) {
        if(started_)return;
        executable_=executable;
        finished_.store(false, std::memory_order_release);
        {std::lock_guard<std::mutex> guard(mutex_);status_="Ejecutando entrada CRT del juego…";}
        pthread_attr_t attributes;
        if(pthread_attr_init(&attributes))throw std::runtime_error("Guest thread attributes failed");
#ifdef __SWITCH__
        int result=pthread_attr_setstacksize(&attributes,4u<<20);
#else
        int result=pthread_attr_setstacksize(&attributes,64u<<20);
#endif
        if(!result)result=pthread_create(&thread_,&attributes,run,this);
        pthread_attr_destroy(&attributes);
        if(result)throw std::runtime_error("Guest worker creation failed: "+std::to_string(result));
        started_=true;
    }
    bool isFinished() const { return finished_.load(std::memory_order_acquire); }
    std::string status(){std::lock_guard<std::mutex> guard(mutex_);return status_;}
};
