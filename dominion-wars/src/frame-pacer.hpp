#pragma once
#include <chrono>
#include <thread>

namespace dw {
// Keep the next presentation on a steady timeline. Recover small wake-up
// delays, but never try to replay an entire backlog after a loading stall.
class FramePacer {
public:
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
    static constexpr auto period=std::chrono::nanoseconds(16'666'667);
    static constexpr auto recovery=std::chrono::milliseconds(2);

    Time deadline(Time now)const{
        return next>now?next:now;
    }
    void wait()const{
        auto now=Clock::now();
        auto target=deadline(now);
        if(target>now)std::this_thread::sleep_until(target);
    }
    void presented(Time now){
        // A blocking swap can finish well after the scheduled wake-up.
        if(next==Time{}||now>next+recovery)next=now;
        next+=period;
    }
private:
    Time next{};
};
}
