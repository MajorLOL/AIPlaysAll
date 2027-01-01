/*  Switch 2 Wireless: the board without its radio
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What an ESP32-S3 with this firmware says to the computer and does with what
 *  the computer sends. It speaks the protocol of Pokemon Automation's own
 *  boards (Common/PABotBase2/PABotBase2_MessageProtocol.h), so every program
 *  for a Pro Controller can use it as "NS2: Wireless Pro Controller".
 *
 *  Nothing in here knows the ESP32 or Bluetooth: the radio and the clock come
 *  from outside. The firmware (main.cpp) and the tests of the program
 *  (AIPlaysAll_Switch2Wireless_Tests.cpp) use this same file.
 *
 *  All of it runs in one thread: the loop that also reads the cable.
 *
 */

#ifndef AIPlaysAll_Switch2Wireless_BoardCore_H
#define AIPlaysAll_Switch2Wireless_BoardCore_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <deque>
#include <vector>
#include "Common/Cpp/StreamConnections/PollingStreamConnections.h"
#include "Common/PABotBase2/PABotBase2_MessageProtocol.h"
#include "Common/PABotBase2/Controllers/PABotBase2_Controller_NS2_OemController.h"
#include "Common/PABotBase2/ReliableConnectionLayer/PABotBase2_PacketProtocol.h"
#include "Common/SerialPABotBase/SerialPABotBase_Protocol_IDs.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Switch2Wireless{


//  Raise this when the firmware changes. The program shows it next to the name.
inline constexpr uint32_t FIRMWARE_VERSION = 2027010100;
inline constexpr const char* DEVICE_NAME = "AIPlaysAll Switch 2 Wireless (ESP32-S3)";

inline constexpr uint32_t CONTROLLER_ID = PABB_CID_NintendoSwitch2_WirelessProController;

//  How many commands the board holds. The computer fills it, so that a delay
//  on the cable never shows in the game.
inline constexpr size_t QUEUE_CAPACITY = 64;

using State = NintendoSwitch2::OemController_State0x09;
using Buttons = NintendoSwitch2::OemController_State0x09_Buttons;
static_assert(sizeof(State) == 61, "Bytes 2 to 62 of the report of a Pro Controller 2.");


//  The colors of the controller. The console reads them from the memory of the
//  controller when it connects: a byte for the format, and then the colors.
//  Where they are and what each one is, is the work of ndeadly:
//  https://github.com/ndeadly/switch2_controller_research (design_info.md).
inline constexpr uint32_t DESIGN_ADDRESS = 0x13018;
struct Design{
    uint8_t bytes[40];

    bool operator==(const Design& x) const{
        return memcmp(bytes, x.bytes, sizeof(bytes)) == 0;
    }
    //  Of the formats that are known, only these two are a Pro Controller 2.
    bool is_pro_controller() const{
        return bytes[0] == 0x01 || bytes[0] == 0x04;
    }
};

//  Each color is 0xRRGGBB.
inline Design make_design(uint32_t body, uint32_t buttons, uint32_t accent, uint32_t grips){
    Design design;
    memset(&design, 0, sizeof(design));
    uint8_t* ptr = design.bytes;
    *ptr++ = 0x01;
    for (uint32_t color : {body, buttons, accent, grips}){
        *ptr++ = (uint8_t)(color >> 16);
        *ptr++ = (uint8_t)(color >> 8);
        *ptr++ = (uint8_t)color;
    }
    return design;
}

//  "data" is what is in the memory of the controller from "address" on. Puts
//  the design in it, as far as it is in that part. False: none of it is.
inline bool put_design(const Design& design, uint32_t address, uint8_t* data, size_t bytes){
    const uint64_t start = std::max<uint64_t>(address, DESIGN_ADDRESS);
    const uint64_t end = std::min<uint64_t>((uint64_t)address + bytes, DESIGN_ADDRESS + sizeof(design.bytes));
    if (start >= end){
        return false;
    }
    memcpy(data + (start - address), design.bytes + (start - DESIGN_ADDRESS), (size_t)(end - start));
    return true;
}


//  Why the console is gone. The program knows the first two by their number,
//  and shows "Disconnected by console" for any other.
enum class Goodbye : uint32_t{
    CONSOLE_OFF = 0,    //  Asleep or off.
    REJECTED    = 1,    //  It no longer knows this controller.
    SENT_AWAY   = 2,    //  The console ended it, without saying why.
    LINK_LOST   = 3,    //  Out of reach, or disturbed.
};


//  The radio, as this file needs it.
class Radio{
public:
    virtual ~Radio() = default;

    virtual bool is_paired() const = 0;     //  There is a console to go back to.
    virtual bool is_connected() const = 0;
    virtual bool is_streaming() const = 0;  //  The console reads the reports.

    //  Counts the reports that went out. It may start at zero again with each
    //  connection.
    virtual uint32_t reports_sent() const = 0;

    //  The lights that the console turned on, 0 while it gave no number.
    virtual uint8_t player_lights() const = 0;

    //  Most significant byte first, as the program shows them.
    virtual void own_address(uint8_t address[6]) const = 0;
    virtual void console_address(uint8_t address[6]) const = 0;

    //  What every report from now on says.
    virtual void set_state(const State& state) = 0;

    //  Call the console: it connects, and wakes when it sleeps.
    virtual void start_calling() = 0;
    virtual void stop_calling() = 0;

    //  Forget the console and wait for a new one.
    virtual void forget_console() = 0;

    //  The colors, also without power. A console that is connected is let go:
    //  it reads them when it connects again.
    virtual Design design() const = 0;
    virtual void set_design(const Design& design) = 0;
};


inline State neutral_state(){
    State state;
    memset(&state, 0, sizeof(state));
    //  Two values of 12 bits, both 2048.
    static const uint8_t CENTER[3] = {0x00, 0x08, 0x80};
    memcpy(state.left_stick, CENTER, 3);
    memcpy(state.right_stick, CENTER, 3);
    return state;
}

//  Is a button pressed or a stick moved? Not the motion: that moves always.
inline bool is_pressed(const State& state){
    if (state.buttons[0] != 0 || state.buttons[1] != 0 || state.buttons[2] != 0){
        return true;
    }
    //  The program sends 2047 for a stick in the middle, or 2048.
    auto moved = [](const uint8_t stick[3]){
        const int x = stick[0] | ((stick[1] & 0x0f) << 8);
        const int y = (stick[1] >> 4) | (stick[2] << 4);
        return x < 2048 - 64 || x > 2048 + 64 || y < 2048 - 64 || y > 2048 + 64;
    };
    return moved(state.left_stick) || moved(state.right_stick);
}

inline bool presses_home(const State& state){
    return (state.buttons[2] & 0x01) != 0;
}



//  Sees in what goes over the cable that the computer started a new session.
//  The stream itself starts again by itself, but it does not say so to the
//  layer above it.
class SessionWatcher final : public UnreliableStreamConnectionPolling{
public:
    explicit SessionWatcher(UnreliableStreamConnectionPolling& cable)
        : m_cable(cable)
    {}

    //  True once after each new session.
    bool take_new_session(){
        const bool ret = m_new_session;
        m_new_session = false;
        return ret;
    }

    virtual size_t unreliable_send(const void* data, size_t bytes) noexcept override{
        const uint8_t* ptr = (const uint8_t*)data;
        if (bytes >= sizeof(PABotBase2::PacketHeader) &&
            ptr[0] == PABB2_CONNECTION_MAGIC_NUMBER &&
            ptr[3] == PABB2_CONNECTION_OPCODE_RET_RESET
        ){
            m_new_session = true;
        }
        return m_cable.unreliable_send(data, bytes);
    }
    virtual size_t unreliable_recv(void* data, size_t max_bytes, const WallDuration& timeout) noexcept override{
        return m_cable.unreliable_recv(data, max_bytes, timeout);
    }

private:
    UnreliableStreamConnectionPolling& m_cable;
    bool m_new_session = false;
};



//
//  The controller: plays the commands of the computer one after the other.
//
//  - The clock runs only while the console reads the reports. A command waits
//    until there is a console to press the button on.
//  - A command is over when its time is over and at least one report with it
//    went out. So a press is never lost between two reports.
//  - The next command starts at the moment that the one before it had to end,
//    not when the board noticed it: many short commands do not add up a delay.
//
class Controller{
public:
    //  L + R after pairing. The console asks for it on the page where it pairs.
    static constexpr int64_t CONFIRM_US = 1'000'000;

    //  Calling costs nothing, but it wakes a console. So it stops when no
    //  console answers, and tries again as long as something waits for it.
    static constexpr int64_t CALL_US = 20'000'000;
    static constexpr int64_t CALL_PAUSE_US = 10'000'000;

    //  A console that ended the connection itself is left alone at first,
    //  unless HOME is pressed: it may have gone to sleep, and a program that
    //  still runs must not wake it with the presses that it had on the way.
    static constexpr int64_t LEAVE_ALONE_US = 5'000'000;

    //  A command that starts this much too late starts its own clock.
    static constexpr int64_t MAX_CATCH_UP_US = 20'000;

public:
    explicit Controller(Radio& radio)
        : m_radio(radio)
        , m_now(neutral_state())
    {
        m_radio.set_state(m_now);
    }

    size_t queued() const{
        return m_queue.size();
    }

    //  False: the queue is full.
    bool push(uint8_t id, uint16_t milliseconds, const State& state, int64_t now_us){
        if (m_replace_on_next){
            clear();
        }
        if (m_queue.size() >= QUEUE_CAPACITY){
            return false;
        }
        m_queue.push_back(Command{id, milliseconds, state});
        m_confirm_wanted = false;

        //  A wait alone does not wake a console. But it does get back the one
        //  that was lost: the clock of the wait runs only while it is there.
        if (!m_radio.is_streaming() && (is_pressed(state) || m_link_lost)){
            const bool leave_alone = m_left_alone && now_us - m_left_alone_us < LEAVE_ALONE_US;
            if (!leave_alone || presses_home(state)){
                if (!m_want_console && is_pressed(state)){
                    //  A new press gets a call of its own, of the full length.
                    m_call_to_end = true;
                    if (m_calling){
                        m_call_changed_us = now_us;
                    }
                }else if (!m_want_console && !m_calling){
                    //  Not what is left of the last press.
                    m_call_to_end = false;
                }
                m_want_console = true;
            }
        }
        return true;
    }

    //  Stop everything and let go of all buttons, now.
    void cancel(){
        clear();
        if (!m_confirming){
            let_go();
        }
    }

    //  Keep going until the next command comes, then drop the rest.
    void replace_on_next(){
        m_replace_on_next = true;
    }

    void on_paired(){
        m_confirm_wanted = true;
    }

    //  The console that read the reports is gone.
    template <typename Finished>
    void on_goodbye(Goodbye reason, int64_t now_us, Finished&& finished){
        if (m_streaming){
            m_streaming = false;
            on_streaming_stopped(now_us, finished);
        }
        m_link_lost = reason == Goodbye::LINK_LOST;
        m_left_alone = !m_link_lost;
        m_left_alone_us = now_us;
        m_want_console = m_link_lost && (m_playing || !m_queue.empty());
        m_call_to_end = false;
    }

    //  Give the finished commands to "finished(id)". Call this often: at least
    //  once per millisecond.
    template <typename Finished>
    void run(int64_t now_us, Finished&& finished){
        const bool streaming = m_radio.is_streaming();
        if (streaming != m_streaming){
            m_streaming = streaming;
            if (streaming){
                on_streaming_started(now_us);
            }else{
                on_streaming_stopped(now_us, finished);
            }
        }
        if (!streaming){
            call_console(now_us);
            return;
        }

        if (m_confirming && (now_us >= m_confirm_until_us || !m_queue.empty())){
            m_confirming = false;
            let_go();
        }

        while (true){
            if (m_playing){
                if (now_us < m_end_us || !was_sent()){
                    return;
                }
                m_playing = false;
                finished(m_id);
            }else{
                if (m_let_go){
                    if (!was_sent()){
                        return;
                    }
                    m_let_go = false;
                }
                //  Nothing to go on from: the next command starts now.
                m_end_us = now_us;
            }
            if (m_queue.empty()){
                if (!m_confirming){
                    show(neutral_state());
                }
                return;
            }
            const Command command = m_queue.front();
            m_queue.pop_front();
            const int64_t start_us = now_us - m_end_us > MAX_CATCH_UP_US ? now_us : m_end_us;
            m_playing = true;
            m_id = command.id;
            m_end_us = start_us + (int64_t)command.milliseconds * 1000;
            show(command.state);
        }
    }


private:
    struct Command{
        uint8_t id;
        uint16_t milliseconds;
        State state;
    };

    void clear(){
        m_queue.clear();
        m_playing = false;
        m_replace_on_next = false;
        m_want_console = false;
    }

    void show(const State& state){
        if (memcmp(&m_now, &state, sizeof(State)) != 0){
            m_now = state;
            m_radio.set_state(state);
        }
        m_shown_at_report = m_radio.reports_sent();
    }

    //  Let go of what is pressed, and do not press anything before the console
    //  saw that. Without it, the same button again right away would be one long
    //  press to the console.
    void let_go(){
        if (m_streaming && is_pressed(m_now)){
            m_let_go = true;
        }
        show(neutral_state());
    }

    //  One report may be on its way with the state from before. The second one
    //  after it has this state for sure.
    bool was_sent(){
        const uint32_t sent = m_radio.reports_sent();
        if (sent < m_shown_at_report){
            //  The radio started to count again.
            m_shown_at_report = sent;
        }
        return sent - m_shown_at_report >= 2;
    }

    void on_streaming_started(int64_t now_us){
        stop_calling();
        m_want_console = false;
        m_left_alone = false;
        m_link_lost = false;
        m_let_go = false;
        m_shown_at_report = m_radio.reports_sent();
        if (m_playing){
            m_end_us = now_us + m_left_us;
        }
        if (m_confirm_wanted && !m_playing && m_queue.empty()){
            State state = neutral_state();
            state.buttons[0] = 1 << 4;  //  R
            state.buttons[1] = 1 << 4;  //  L
            show(state);
            m_confirming = true;
            m_confirm_until_us = now_us + CONFIRM_US;
        }
        m_confirm_wanted = false;
    }

    template <typename Finished>
    void on_streaming_stopped(int64_t now_us, Finished&& finished){
        if (m_confirming){
            m_confirming = false;
            show(neutral_state());
        }
        if (!m_playing){
            return;
        }
        m_left_us = m_end_us > now_us ? m_end_us - now_us : 0;
        //  The console let go of the button when it lost the controller. Do not
        //  press it a second time when it is back.
        if (is_pressed(m_now) && was_sent()){
            m_playing = false;
            finished(m_id);
            show(neutral_state());
        }
    }

    void call_console(int64_t now_us){
        const bool wanted = m_want_console && m_radio.is_paired() && !m_radio.is_connected();
        if (!wanted){
            //  Not while it connects: a console that wakes can drop the
            //  connection a few times before it stays.
            //  And not when the button is let go: one short press of HOME has
            //  to be enough to wake a console, as with a real controller. All
            //  other calls end with the program.
            const bool calling_still =
                m_calling && m_call_to_end && m_radio.is_paired() && now_us - m_call_changed_us < CALL_US;
            if (!m_radio.is_connected() && !calling_still){
                stop_calling();
            }
            return;
        }
        if (m_calling){
            if (now_us - m_call_changed_us >= CALL_US){
                stop_calling();
                m_call_changed_us = now_us;
                m_call_paused = true;
                m_call_to_end = false;
            }
            return;
        }
        if (m_call_paused && now_us - m_call_changed_us < CALL_PAUSE_US){
            return;
        }
        m_call_paused = false;
        m_calling = true;
        m_call_changed_us = now_us;
        m_radio.start_calling();
    }
    void stop_calling(){
        m_call_paused = false;
        if (m_calling){
            m_calling = false;
            m_radio.stop_calling();
        }
    }


private:
    Radio& m_radio;

    State m_now;
    uint32_t m_shown_at_report = 0;

    std::deque<Command> m_queue;
    bool m_replace_on_next = false;

    bool m_streaming = false;

    bool m_let_go = false;

    bool m_playing = false;
    uint8_t m_id = 0;
    int64_t m_end_us = 0;
    int64_t m_left_us = 0;

    bool m_confirm_wanted = false;
    bool m_confirming = false;
    int64_t m_confirm_until_us = 0;

    bool m_want_console = false;
    bool m_calling = false;
    bool m_call_paused = false;
    bool m_call_to_end = false;     //  also when nothing wants the console any more
    int64_t m_call_changed_us = 0;

    bool m_link_lost = false;
    bool m_left_alone = false;
    int64_t m_left_alone_us = 0;
};



//
//  The messages between the computer and the controller.
//
class Board{
public:
    Board(ReliableStreamConnectionPolling& stream, SessionWatcher& session, Radio& radio)
        : m_stream(stream)
        , m_session(session)
        , m_radio(radio)
        , m_controller(radio)
    {}

    const Controller& controller() const{
        return m_controller;
    }

    void on_paired(){
        m_controller.on_paired();
    }
    //  "was_streaming": the console did read the reports. A console that wakes
    //  can connect and leave a few times before it stays: that is no goodbye.
    void on_goodbye(Goodbye reason, bool was_streaming, int64_t now_us){
        if (!was_streaming && reason != Goodbye::REJECTED){
            return;
        }
        m_controller.on_goodbye(reason, now_us, [&](uint8_t id){
            send_finished(id, now_us);
        });
        if (m_in_session){
            send_u32(PABB2_MESSAGE_OPCODE_CONSOLE_DISCONNECT, 0, (uint32_t)reason);
        }
    }

    //  Call this after each packet from the cable, and at least once per
    //  millisecond.
    void run(int64_t now_us){
        if (m_session.take_new_session()){
            //  Another program, or the same one again. What the last one still
            //  wanted is over.
            m_in_session = false;
            m_session_number++;
            m_inbox.clear();
            m_outbox.clear();
            m_skip = 0;
            m_controller.cancel();
        }
        read_messages(now_us);
        m_controller.run(now_us, [&](uint8_t id){
            send_finished(id, now_us);
        });
        send_messages();
    }


private:
    //  The size of a message is in two bytes, but none is larger than this.
    static constexpr size_t MAX_MESSAGE = 512;
    //  The computer does not read? Then do not take more from it either.
    static constexpr size_t MAX_OUTBOX = 2048;

    void read_messages(int64_t now_us){
        using PABotBase2::MessageHeader;
        while (m_outbox.size() < MAX_OUTBOX){
            if (m_skip > 0){
                const size_t bytes = m_stream.reliable_recv(nullptr, m_skip);
                if (bytes == 0){
                    return;
                }
                m_skip -= bytes;
                continue;
            }

            size_t wanted = sizeof(MessageHeader);
            if (m_inbox.size() >= sizeof(MessageHeader)){
                wanted = message_bytes(m_inbox);
                if (wanted > MAX_MESSAGE){
                    m_skip = wanted - m_inbox.size();
                    m_inbox.clear();
                    continue;
                }
                if (wanted <= m_inbox.size()){
                    //  (Smaller than the header itself: nothing to do with it.)
                    if (wanted >= sizeof(MessageHeader)){
                        on_message(now_us);
                    }
                    m_inbox.clear();
                    continue;
                }
            }
            const size_t have = m_inbox.size();
            m_inbox.resize(wanted);
            const size_t bytes = m_stream.reliable_recv(m_inbox.data() + have, wanted - have);
            m_inbox.resize(have + bytes);
            if (bytes == 0){
                return;
            }
        }
    }

    static size_t message_bytes(const std::vector<uint8_t>& message){
        return (size_t)message[0] | ((size_t)message[1] << 8);
    }

    void on_message(int64_t now_us){
        using namespace PABotBase2;
        m_in_session = true;

        MessageHeader header;
        memcpy(&header, m_inbox.data(), sizeof(header));
        uint32_t data = 0;
        if (m_inbox.size() >= sizeof(Message_u32)){
            memcpy(&data, m_inbox.data() + sizeof(MessageHeader), sizeof(data));
        }

        switch (header.opcode){
        case PABB2_MESSAGE_OPCODE_PROTOCOL_VERSION:
            send_u32(PABB2_MESSAGE_OPCODE_RET_U32, header.id, PABB2_MESSAGE_PROTOCOL_VERSION);
            return;
        case PABB2_MESSAGE_OPCODE_FIRMWARE_VERSION:
            send_u32(PABB2_MESSAGE_OPCODE_RET_U32, header.id, FIRMWARE_VERSION);
            return;
        case PABB2_MESSAGE_OPCODE_DEVICE_IDENTIFIER:
            send_u32(PABB2_MESSAGE_OPCODE_RET_U32, header.id, PABB_PID_PABOTBASE_ESP32S3);
            return;
        case PABB2_MESSAGE_OPCODE_DEVICE_NAME:
            send(PABB2_MESSAGE_OPCODE_RET_DATA, header.id, DEVICE_NAME, strlen(DEVICE_NAME));
            return;
        case PABB2_MESSAGE_OPCODE_CONTROLLER_LIST:{
            const uint32_t list[] = {CONTROLLER_ID};
            send(PABB2_MESSAGE_OPCODE_RET_DATA, header.id, list, sizeof(list));
            return;
        }
        case PABB2_MESSAGE_OPCODE_CQ_CAPACITY:
            send_u32(PABB2_MESSAGE_OPCODE_RET_U32, header.id, (uint32_t)QUEUE_CAPACITY);
            return;
        case PABB2_MESSAGE_OPCODE_REQUEST_SESSION_NUM:
            send_u32(PABB2_MESSAGE_OPCODE_RET_U32, header.id, m_session_number);
            return;
        case PABB2_MESSAGE_OPCODE_SET_LOGGING_FLAG:
            return;

        case PABB2_MESSAGE_OPCODE_READ_CONTROLLER_MODE:
            send_u32(PABB2_MESSAGE_OPCODE_RET_U32, header.id, m_mode);
            return;
        case PABB2_MESSAGE_OPCODE_CHANGE_CONTROLLER_MODE:
            m_controller.cancel();
            set_mode(data);
            return;
        case PABB2_MESSAGE_OPCODE_RESET_TO_CONTROLLER:
            m_controller.cancel();
            set_mode(data);
            m_radio.forget_console();
            return;

        case PABB2_MESSAGE_OPCODE_REQUEST_STATUS:{
            NintendoSwitch2::OemController_Status status;
            memset(&status, 0, sizeof(status));
            status.status = (uint8_t)(
                (m_radio.is_connected() ? 1 : 0) |
                (m_radio.is_streaming() ? 2 : 0) |
                (m_radio.is_paired() ? 4 : 0)
            );
            status.player_lights = m_radio.is_connected() ? m_radio.player_lights() : 0;
            m_radio.console_address(status.paired_mac_address);
            uint8_t body[sizeof(uint32_t) + sizeof(status)];
            memcpy(body, &m_mode, sizeof(uint32_t));
            memcpy(body + sizeof(uint32_t), &status, sizeof(status));
            send(PABB2_MESSAGE_OPCODE_RET_U32_DATA, header.id, body, sizeof(body));
            return;
        }
        case PABB2_MESSAGE_OPCODE_CONTROLLER_MAC_ADDRESS:{
            uint8_t address[6] = {};
            m_radio.own_address(address);
            send(PABB2_MESSAGE_OPCODE_RET_DATA, header.id, address, sizeof(address));
            return;
        }
        case PABB2_MESSAGE_OPCODE_PAIRED_MAC_ADDRESS:{
            uint8_t address[6] = {};
            m_radio.console_address(address);
            send(PABB2_MESSAGE_OPCODE_RET_DATA, header.id, address, sizeof(address));
            return;
        }

        //  Only the colors. The rest of the memory of this controller is made
        //  up by the library, and nothing else in it can be changed.
        case PABB2_MESSAGE_REQ_NS2_OEM_CONTROLLER_READ_FLASH:{
            if (!is_about_design(0)){
                break;
            }
            const Design design = m_radio.design();
            send(PABB2_MESSAGE_OPCODE_RET_DATA, header.id, design.bytes, sizeof(design.bytes));
            return;
        }
        case PABB2_MESSAGE_REQ_NS2_OEM_CONTROLLER_WRITE_FLASH:{
            Design design;
            if (!is_about_design(sizeof(design.bytes))){
                break;
            }
            memcpy(design.bytes, m_inbox.data() + sizeof(Message_NS2_OemController_Flash), sizeof(design.bytes));
            if (!design.is_pro_controller()){
                break;
            }
            if (!(design == m_radio.design())){
                m_radio.set_design(design);
            }
            send(PABB2_MESSAGE_OPCODE_RET, header.id, nullptr, 0);
            return;
        }

        case PABB2_MESSAGE_OPCODE_CQ_CANCEL:
            m_controller.cancel();
            return;
        case PABB2_MESSAGE_OPCODE_CQ_REPLACE_ON_NEXT:
            m_controller.replace_on_next();
            return;

        case PABB2_MESSAGE_CMD_NS2_OEM_CONTROLLER_BUTTONS_0X09:{
            Message_Command_NS2_OemController_Buttons0x09 command;
            if (m_inbox.size() != sizeof(command)){
                break;
            }
            memcpy(&command, m_inbox.data(), sizeof(command));
            State state = neutral_state();
            static_assert(sizeof(Buttons) == 9, "The first bytes of the whole state.");
            memcpy(&state, &command.buttons, sizeof(Buttons));
            push(command.id, command.milliseconds, state, now_us);
            return;
        }
        case PABB2_MESSAGE_CMD_NS2_OEM_CONTROLLER_FULL_STATE_0X09:{
            Message_Command_NS2_OemController_FullState0x09 command;
            if (m_inbox.size() != sizeof(command)){
                break;
            }
            memcpy(&command, m_inbox.data(), sizeof(command));
            push(command.id, command.milliseconds, command.state, now_us);
            return;
        }
        default:
            break;
        }

        //  Not known here. The computer waits for an answer to some of these.
        send(PABB2_MESSAGE_OPCODE_REQUEST_DROPPED, header.id, nullptr, 0);
    }

    //  The message in the inbox: all of the colors and nothing else, with
    //  this many bytes behind it.
    bool is_about_design(size_t data_bytes) const{
        PABotBase2::Message_NS2_OemController_Flash request;
        if (m_inbox.size() != sizeof(request) + data_bytes){
            return false;
        }
        memcpy(&request, m_inbox.data(), sizeof(request));
        return
            request.controller_type == CONTROLLER_ID &&
            request.address == DESIGN_ADDRESS &&
            request.bytes == sizeof(Design::bytes);
    }

    void set_mode(uint32_t mode){
        if (mode == CONTROLLER_ID || mode == PABB_CID_NONE){
            m_mode = mode;
        }
    }

    void push(uint8_t id, uint16_t milliseconds, const State& state, int64_t now_us){
        if (!m_controller.push(id, milliseconds, state, now_us)){
            send(PABB2_MESSAGE_OPCODE_CQ_COMMAND_DROPPED, id, nullptr, 0);
        }
    }

    void send_finished(uint8_t id, int64_t now_us){
        send_u32(PABB2_MESSAGE_OPCODE_CQ_COMMAND_FINISHED, id, (uint32_t)(now_us / 1000));
    }
    void send_u32(uint8_t opcode, uint8_t id, uint32_t data){
        send(opcode, id, &data, sizeof(data));
    }
    void send(uint8_t opcode, uint8_t id, const void* body, size_t bytes){
        PABotBase2::MessageHeader header;
        header.message_bytes = (uint16_t)(sizeof(header) + bytes);
        header.opcode = opcode;
        header.id = id;
        const uint8_t* ptr = (const uint8_t*)&header;
        m_outbox.insert(m_outbox.end(), ptr, ptr + sizeof(header));
        ptr = (const uint8_t*)body;
        if (bytes > 0){
            m_outbox.insert(m_outbox.end(), ptr, ptr + bytes);
        }
    }
    void send_messages(){
        //  Whole messages: the stream takes one or refuses it.
        size_t sent = 0;
        while (sent < m_outbox.size()){
            const size_t bytes = (size_t)m_outbox[sent] | ((size_t)m_outbox[sent + 1] << 8);
            if (!m_stream.reliable_send_all_or_nothing(m_outbox.data() + sent, bytes)){
                break;
            }
            sent += bytes;
        }
        m_outbox.erase(m_outbox.begin(), m_outbox.begin() + (ptrdiff_t)sent);
    }


private:
    ReliableStreamConnectionPolling& m_stream;
    SessionWatcher& m_session;
    Radio& m_radio;
    Controller m_controller;

    //  No answers and no news before the computer asked something.
    bool m_in_session = false;
    uint32_t m_session_number = 0;
    uint32_t m_mode = CONTROLLER_ID;

    std::vector<uint8_t> m_inbox;
    std::vector<uint8_t> m_outbox;
    size_t m_skip = 0;
};



}
}
}
#endif
