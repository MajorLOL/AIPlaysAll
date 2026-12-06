/*  Serial Port Poller (Qt)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  "QSerialPortInfo::availablePorts()" can take a long time to return.
 *  This can hang the UI which is bad. So we run it in the background
 *  as a poller.
 *
 *  AIPlaysAll: on Windows it no longer looks every second. Windows tells
 *  it when a device comes or goes (CM_Register_Notification), and it looks
 *  then, and once every 30 s in case a notice was missed. Looking every
 *  second cost 30-60 ms of a core each second, and on a busy computer a
 *  single look took up to 2.3 s (build 0.3.0.15, a 7 hour run).
 *
 */

#ifndef PokemonAutomation_SerialPortPoller_H
#define PokemonAutomation_SerialPortPoller_H

#include <atomic>
#include <map>
#include <QSerialPortInfo>
#include "Common/Cpp/ListenerSet.h"
#include "Common/Cpp/Concurrency/SpinLock.h"
#include "Common/Cpp/Concurrency/PeriodicRunner.h"

namespace PokemonAutomation{



class SerialPortPoller : public PeriodicRunner::Runnable{
public:
    struct Listener{
        virtual void on_serial_ports_changed(const QList<QSerialPortInfo>& ports) = 0;
    };
    void add_listener(Listener& listener){
        m_listeners.add(listener);
    }
    void remove_listener(Listener& listener){
        m_listeners.remove(listener);
    }

public:
    static SerialPortPoller& instance();

    void stop();

    void begin_refresh_now();
    WallClock last_changed() const;
    QList<QSerialPortInfo> ports() const;
    QSerialPortInfo get_port(const std::string& name) const;

    virtual void run() noexcept override;

    //  A device came or went: look now and twice more a second apart (a
    //  driver names its COM port a moment after the device is there).
    void on_device_change() noexcept;

private:
    SerialPortPoller();
    ~SerialPortPoller();

    void start_device_notifications();
    void stop_device_notifications() noexcept;

    mutable SpinLock m_lock;
    WallClock m_last_change;
    std::map<std::string, QSerialPortInfo> m_last;
    QList<QSerialPortInfo> m_list;
    WallDuration m_highest;

    //  Looks still to take soon after a device change.
    std::atomic<int> m_follow_ups;
    //  A look was asked for while one was running.
    std::atomic<bool> m_again;
    //  The HCMNOTIFICATION on Windows.
    void* m_notification = nullptr;

    ListenerSet<Listener> m_listeners;
};





}
#endif
