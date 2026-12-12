/*  Serial Port Poller (Qt)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/GlobalServices.h"
#include "SerialPortPollerQt.h"
#include "AIPlaysAll/AIPlaysAll_Usage.h"

#ifdef _WIN32
#include <windows.h>
#include <cfgmgr32.h>
#pragma comment(lib, "cfgmgr32.lib")
#endif

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{



SerialPortPoller& SerialPortPoller::instance(){
    static SerialPortPoller poller;
    return poller;
}

namespace{

//  How long between two looks when nothing asks for one. With notices of
//  Windows, the look only catches what a notice missed.
const WallDuration STEADY_WITHOUT_NOTICES = std::chrono::seconds(1);
const WallDuration STEADY_WITH_NOTICES = std::chrono::seconds(30);

#ifdef _WIN32
DWORD CALLBACK serial_device_notice(
    HCMNOTIFICATION, PVOID context, CM_NOTIFY_ACTION action,
    PCM_NOTIFY_EVENT_DATA, DWORD
){
    if (action == CM_NOTIFY_ACTION_DEVICEINTERFACEARRIVAL ||
        action == CM_NOTIFY_ACTION_DEVICEINTERFACEREMOVAL
    ){
        static_cast<SerialPortPoller*>(context)->on_device_change();
    }
    return ERROR_SUCCESS;
}
#endif

}


SerialPortPoller::SerialPortPoller()
    : m_last_change(current_time())
    , m_highest(WallDuration(0))
    , m_follow_ups(0)
    , m_again(false)
{
    //  The first refresh happens one period after registration (the runner no
    //  longer runs a runnable at registration). The one-second startup delay is
    //  harmless, and the refresh stays on the runner thread: availablePorts()
    //  can hang the UI, so it must not run in the constructor's caller.
    start_device_notifications();
    global_periodic_runner().add_runnable(*this, std::chrono::seconds(1));
}
SerialPortPoller::~SerialPortPoller(){
    stop();
}
void SerialPortPoller::stop(){
    stop_device_notifications();
    global_periodic_runner().remove_runnable(*this);
}

void SerialPortPoller::start_device_notifications(){
#ifdef _WIN32
    //  Every kind of device: a USB serial board, a Bluetooth port and a
    //  driver that names no COM interface all come with one. A notice that
    //  is no serial port costs one look.
    CM_NOTIFY_FILTER filter{};
    filter.cbSize = sizeof(filter);
    filter.Flags = CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES;
    filter.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE;
    HCMNOTIFICATION handle = nullptr;
    if (CM_Register_Notification(&filter, this, serial_device_notice, &handle) == CR_SUCCESS){
        m_notification = handle;
    }else{
        global_logger_tagged().log(
            "Serial ports: Windows gives no notice of devices; they are looked up every second.",
            COLOR_ORANGE
        );
    }
#endif
}
void SerialPortPoller::stop_device_notifications() noexcept{
#ifdef _WIN32
    //  Waits for a notice that is being handled; never called from one.
    void* handle = m_notification;
    m_notification = nullptr;
    if (handle != nullptr){
        CM_Unregister_Notification((HCMNOTIFICATION)handle);
    }
#endif
}

void SerialPortPoller::on_device_change() noexcept{
    //  A burst of notices (a USB hub, a board that restarts) asks for one
    //  look, and keeps the follow-ups going.
    if (m_follow_ups.exchange(2) == 0){
        begin_refresh_now();
    }
}


void SerialPortPoller::begin_refresh_now(){
//    cout << "begin_refresh_now()" << endl;
    m_again.store(true);
    global_periodic_runner().trigger_run_now(*this);
}
WallClock SerialPortPoller::last_changed() const{
    ReadSpinLock lg(m_lock);
    return m_last_change;
}
QList<QSerialPortInfo> SerialPortPoller::ports() const{
    ReadSpinLock lg(m_lock);
    return m_list;
}

QSerialPortInfo SerialPortPoller::get_port(const std::string& name) const{
    ReadSpinLock lg(m_lock);
    auto iter = m_last.find(name);
    if (iter == m_last.end()){
        return QSerialPortInfo();
    }
    return iter->second;
}

void SerialPortPoller::run() noexcept{
//    cout << "SerialPortPoller::run() - start" << endl;
//    global_logger_tagged().log("Refreshing serial ports...");
//    cout << "SerialPortPoller::run() - start" << endl;

    try{
        //  AIPlaysAll: the name in "where the processor goes" (AIPlaysAll_Usage.h).
        static thread_local bool named = false;
        if (!named){
            named = true;
            AIPlaysAll::usage_name_thread("Serial ports (looking for boards)");
        }
        WallClock start = current_time();
        m_again.store(false);

        QList<QSerialPortInfo> list = QSerialPortInfo::availablePorts();

//        //  Test code to test delayed UI behavior.
//        std::this_thread::sleep_for(std::chrono::seconds(5));

        std::map<std::string, QSerialPortInfo> current;
        for (auto& port : list){
            current.emplace(port.portName().toStdString(), port);
        }

        WallClock now = current_time();
        bool changed = false;

        WriteSpinLock lg(m_lock);
        auto iter0 = m_last.begin();
        auto iter1 = current.begin();
        while (iter0 != m_last.end() && iter1 != current.end()){
            if (iter0->first < iter1->first){
                global_logger_tagged().log("Serial Port Removed: " + iter0->first, COLOR_RED);
                changed = true;
                ++iter0;
            }else if (iter0->first > iter1->first){
                global_logger_tagged().log("Serial Port Added: " + iter1->first, COLOR_BLUE);
                changed = true;
                ++iter1;
            }else{
                ++iter0;
                ++iter1;
            }
        }
        for (; iter0 != m_last.end(); ++iter0){
            global_logger_tagged().log("Serial Port Removed: " + iter0->first, COLOR_RED);
            changed = true;
        }
        for (; iter1 != current.end(); ++iter1){
            global_logger_tagged().log("Serial Port Added: " + iter1->first, COLOR_BLUE);
            changed = true;
        }
        m_last = std::move(current);
        m_list = std::move(list);

        if (changed){
            m_last_change = now;
            m_listeners.run_method(&Listener::on_serial_ports_changed, m_list);
        }

        WallClock end = current_time();

        //  Throttle the next call.
        WallDuration duration = end - start;
        WallDuration next_delay = duration * 10;
        const WallDuration steady = m_notification != nullptr
            ? STEADY_WITH_NOTICES
            : STEADY_WITHOUT_NOTICES;
        if (next_delay < steady){
            next_delay = steady;
        }
        //  Asked for while this look ran, or just after a device change:
        //  soon, but never more often than a look takes.
        if (m_again.load()){
            next_delay = std::max<WallDuration>(duration, std::chrono::milliseconds(100));
        }else if (m_follow_ups.load() > 0){
            m_follow_ups.fetch_sub(1);
            next_delay = std::max<WallDuration>(duration, std::chrono::seconds(1));
        }
//        cout << tostr_u_commas(std::chrono::duration_cast<Milliseconds>(duration).count()) << endl;
        if (LOG_EVERYTHING()){
            global_logger_tagged().log(
                "Serial port refresh took " + tostr_u_commas(std::chrono::duration_cast<Milliseconds>(duration).count()) + " ms.",
                COLOR_ORANGE
            );
        }else if (m_highest < duration){
            m_highest = duration;
            global_logger_tagged().log(
                "Serial port refresh took " + tostr_u_commas(std::chrono::duration_cast<Milliseconds>(duration).count()) + " ms. "
                "Further updates shorter than this will be suppressed.",
                COLOR_ORANGE
            );
        }
        global_periodic_runner().edit_duration(*this, next_delay);

    }catch (...){}
//    cout << "SerialPortPoller::run() - end" << endl;
}






}
