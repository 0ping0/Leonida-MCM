#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>

// Documented VISE script-tick heartbeat. Pause normally suspends script ticks;
// fail closed before the first tick and after a gap, with no game-native call.
struct DemoHeartbeat {
    using Clock=std::chrono::steady_clock;
    static constexpr std::int64_t MaxGapMs=350;
    std::atomic<std::int64_t> last{-1};
    static std::int64_t now() noexcept {return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();}
    void reset() noexcept {last.store(-1,std::memory_order_release);}
    void mark(std::int64_t t=now()) noexcept {last.store(t,std::memory_order_release);}
    bool fresh(std::int64_t t=now()) const noexcept {auto n=last.load(std::memory_order_acquire);return n>=0&&t>=n&&t-n<=MaxGapMs;}
};
