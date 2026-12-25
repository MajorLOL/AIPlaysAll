/*  OS Sleep (Apple)
 *
 *  From: https://github.com/PokemonAutomation/Arduino-Source
 *
 */

#include <mutex>
#include <utility>
#include <IOKit/pwr_mgt/IOPMLib.h>
#include "CommonFramework/Logging/Logger.h"
#include "SystemSleep.h"

namespace PokemonAutomation{



class AppleSleepController final : public SystemSleepController{
public:
    virtual ~AppleSleepController(){
        stop();
    }
    virtual void stop() noexcept override{
        std::lock_guard<Mutex> lg(m_lock);
        //  The requests stay counted: they can still be popped after this.
        //  But nothing is held for them anymore.
        m_stopping = true;
        try{
            update_state();
        }catch (...){}
    }
    virtual void push_screen_on() override{
        std::lock_guard<Mutex> lg(m_lock);
        m_screen_on_requests++;
        update_state();
    }
    virtual void pop_screen_on() override{
        std::lock_guard<Mutex> lg(m_lock);
        m_screen_on_requests--;
        update_state();
    }
    virtual void push_no_sleep() override{
        std::lock_guard<Mutex> lg(m_lock);
        m_no_sleep_requests++;
        update_state();
    }
    virtual void pop_no_sleep() override{
        std::lock_guard<Mutex> lg(m_lock);
        m_no_sleep_requests--;
        update_state();
    }


private:
    void update_state(); // call after holding the lock
    bool disable_sleep(CFStringRef prevention_type, IOPMAssertionID& session_id); // call after holding the lock
    bool enable_sleep(IOPMAssertionID session_id); // call after holding the lock

    size_t m_screen_on_requests = 0;
    size_t m_no_sleep_requests = 0;

    bool m_stopping = false;
    IOPMAssertionID m_session_id = kIOPMNullAssertionID;
};


bool AppleSleepController::disable_sleep(CFStringRef prevention_type, IOPMAssertionID& session_id){
    auto ret = IOPMAssertionCreateWithDescription(
        prevention_type,
        CFSTR("SerialPrograms"),
        CFSTR("SerialPrograms is running"),
        nullptr,
        nullptr,
        0,
        nullptr, &session_id
    );
    if (ret != kIOReturnSuccess){
        session_id = kIOPMNullAssertionID;
        global_logger_tagged().log("Unable to disable sleep. Error code " + std::to_string(ret), COLOR_RED);
        return false;
    }
    return true;
}

bool AppleSleepController::enable_sleep(IOPMAssertionID session_id){
    if (session_id != kIOPMNullAssertionID){
        auto ret = IOPMAssertionRelease(session_id);
        if (ret != kIOReturnSuccess){
            //  It is not kept to try again: the next request must get one that
            //  holds. macOS releases what is left when the program ends.
            global_logger_tagged().log("Unable to enable sleep. Error code " + std::to_string(ret), COLOR_RED);
            return false;
        }
    }
    return true;
}



void AppleSleepController::update_state(){
    //  "m_state" is what is held. It is not what is asked for when macOS refused
    //  that: then the next push or pop tries again.
    SleepSuppress before_state = m_state.load(std::memory_order_relaxed);

    //  The strongest one that is still asked for.
    SleepSuppress after_state = SleepSuppress::NONE;
    if (!m_stopping){
        if (m_no_sleep_requests > 0){
            after_state = SleepSuppress::NO_SLEEP;
        }
        if (m_screen_on_requests > 0){
            after_state = SleepSuppress::SCREEN_ON;
        }
    }
    if (before_state == after_state){
        return;
    }

    // kIOPMAssertPreventUserIdleSystemSleep:
    //    Prevents the system from sleeping automatically due to a lack of user activity.
    // kIOPMAssertPreventUserIdleDisplaySleep:
    //    Prevents the display from dimming automatically.
    // kIOPMAssertionTypeNoDisplaySleep prevents display sleep - Deprecated in 10.7
    // kIOPMAssertionTypeNoIdleSleep prevents idle sleep - Deprecated in 10.7

    //  Make the new assertion before the old one is released, so that there is
    //  no moment without one. If it cannot be made, the old one stays.
    IOPMAssertionID session_id = kIOPMNullAssertionID;
    switch (after_state){
    case SleepSuppress::NONE:
        break;
    case SleepSuppress::NO_SLEEP:
        if (!disable_sleep(kIOPMAssertPreventUserIdleSystemSleep, session_id)){
            return;
        }
        global_logger_tagged().log("Disabled OS sleep.", COLOR_BLUE);
        break;
    case SleepSuppress::SCREEN_ON:
        if (!disable_sleep(kIOPMAssertPreventUserIdleDisplaySleep, session_id)){
            return;
        }
        global_logger_tagged().log("Disabled display sleep and OS sleep.", COLOR_BLUE);
        break;
    }
    std::swap(m_session_id, session_id);
    if (enable_sleep(session_id) && after_state == SleepSuppress::NONE){
        global_logger_tagged().log("Enabled display sleep and OS sleep.", COLOR_BLUE);
    }

    m_state.store(after_state, std::memory_order_release);
    notify_listeners(after_state);
}


SystemSleepController& SystemSleepController::instance(){
    static AppleSleepController controller;
    return controller;
}






}
