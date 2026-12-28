#include "frame-pacer.hpp"
#include "protocol.h"
#include <stdexcept>

using namespace std::chrono_literals;
static void check(bool ok){
    if(!ok)throw std::runtime_error("Frame pacing regression");
}

int main(){
    static_assert((PRESENT_PACED & (PLASMA_FEEDBACK | 255u))==0);
    using Pacer=dw::FramePacer;
    Pacer pacer;
    auto t=Pacer::Time{}+1s;
    check(pacer.deadline(t)==t);
    pacer.presented(t);

    // Variable render cost and small oversleeps must not drift the timeline.
    for(int i=1;i<=600;++i){
        auto deadline=t+i*Pacer::period;
        auto ready=deadline-(i%2?4ms:11ms);
        check(pacer.deadline(ready)==deadline);
        pacer.presented(deadline+100us);
    }
    static_assert(600*Pacer::period>=10s && 600*Pacer::period<10s+1us);
    auto late=t+601*Pacer::period+1ms;
    check(pacer.deadline(late)==late);
    pacer.presented(late);
    check(pacer.deadline(late+5ms)==t+602*Pacer::period);

    // After loading or a pause, present immediately and start a fresh period.
    auto resumed=late+750ms;
    check(pacer.deadline(resumed)==resumed);
    pacer.presented(resumed);
    check(pacer.deadline(resumed+1ms)==resumed+Pacer::period);
    // The scheduled frame takes 60 ms to swap. Avoid a short follow-up frame.
    auto blocked=resumed+Pacer::period+60ms;
    pacer.presented(blocked);
    check(pacer.deadline(blocked+1ms)==blocked+Pacer::period);
    for(int i=1;i<=20;++i){
        auto slow=blocked+i*35ms;
        check(pacer.deadline(slow)==slow);
        pacer.presented(slow);
    }
}
