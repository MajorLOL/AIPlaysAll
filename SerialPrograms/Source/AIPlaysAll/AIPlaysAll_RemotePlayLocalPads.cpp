/*  AIPlaysAll: a gamepad of this PC for player 2, 3 or 4
 *
 *  See AIPlaysAll_RemotePlayLocalPads.h.
 *
 */

#include <atomic>
#include <chrono>
#include <map>
#include <mutex>
#include <thread>
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_RemotePlayLocalPads.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController_from_Gamepad.h"
#ifdef PA_SDL
#include <SDL3/SDL.h>
#include "ControllerInput/Gamepad/GamepadInput_SDL.h"
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RemotePlay{

using NintendoSwitch::ProControllerState;
using NintendoSwitch::ProControllerDeltas;

PadMapping pad_mapping(const NintendoSwitch::ProControllerFromGamepadTable& table){
    PadMapping mapping;
    for (const auto& ref : table.current_refs()){
        const auto& row = static_cast<const NintendoSwitch::ProControllerFromGamepadTableRow&>(*ref);
        const GamepadButton button = row.gamepad_button;
        if (button != GamepadButton::NONE){
            mapping.rows.emplace_back(button, row.snapshot());
        }
    }
    return mapping;
}
PadMapping pad_mapping(){
    return pad_mapping(NintendoSwitch::ConsoleSettings::instance().GAMEPAD_MAPPINGS.PRO_CONTROLLER);
}
ProControllerState pad_state(const GamepadInputState& pad, const PadMapping& mapping){
    ProControllerDeltas deltas;
    for (const auto& [button, row] : mapping.rows){
        if (pad.is_pressed(button)){
            deltas += row;
        }
    }
    ProControllerState state;
    deltas.to_state(state);
    if (deltas.left_x == 0 && deltas.left_y == 0){
        state.left_joystick.x = pad.left_stick.x;
        state.left_joystick.y = pad.left_stick.y;
    }
    if (deltas.right_x == 0 && deltas.right_y == 0){
        state.right_joystick.x = pad.right_stick.x;
        state.right_joystick.y = pad.right_stick.y;
    }
    return state;
}

namespace{

constexpr int PAD_SEATS = 3;

struct Pads{
    std::mutex lock;
    std::string keys[PAD_SEATS];
    bool connected[PAD_SEATS] = {};
    std::vector<LocalPad> seen;
    bool switch2 = false;
    LocalSend send;
    PoolThread thread;
    std::atomic<bool> stopping{false};
    bool running = false;   //  under lock
    ~Pads(){
        stopping.store(true);
        if (thread.joinable()){
            thread.join();
        }
    }
};
Pads& pads(){
    static Pads instance;
    return instance;
}

#ifdef PA_SDL
constexpr auto PAD_POLL = std::chrono::milliseconds(8);
constexpr auto PAD_REPEAT = std::chrono::milliseconds(500);

//  The thread: reads the gamepads of the seats and sends what changes.
void pad_loop(){
    Pads& p = pads();
    struct Seat{
        SDL_JoystickID id = 0;
        SDL_Gamepad* pad = nullptr;
        ProControllerState last;
        std::chrono::steady_clock::time_point repeat;
    };
    Seat seats[PAD_SEATS];
    PadMapping mapping = pad_mapping();
    std::map<std::string, SDL_JoystickID> ids;
    auto discover = std::chrono::steady_clock::now();
    while (!p.stopping.load()){
        SDL_UpdateGamepads();
        const auto now = std::chrono::steady_clock::now();

        //  Which gamepads there are, by name and which one of that name.
        if (now >= discover){
            discover = now + std::chrono::seconds(1);
            ids.clear();
            std::vector<LocalPad> seen;
            std::map<std::string, int> count;
            int n = 0;
            SDL_JoystickID* list = SDL_GetGamepads(&n);
            for (int c = 0; c < n && list != nullptr; c++){
                const char* raw = SDL_GetGamepadNameForID(list[c]);
                const std::string name = raw != nullptr && raw[0] != 0 ? raw : "Gamepad";
                const int nth = ++count[name];
                ids[local_pad_key(name, nth)] = list[c];
                seen.push_back(LocalPad{local_pad_key(name, nth), local_pad_shown(name, nth)});
            }
            SDL_free(list);
            //  A controller of the Switch 2 is no gamepad to this SDL.
            bool switch2 = false;
            int joysticks = 0;
            SDL_JoystickID* all = SDL_GetJoysticks(&joysticks);
            for (int c = 0; c < joysticks && all != nullptr && !switch2; c++){
                switch2 = !SDL_IsGamepad(all[c]) &&
                    is_switch2_pad(SDL_GetJoystickVendorForID(all[c]), SDL_GetJoystickProductForID(all[c]));
            }
            SDL_free(all);
            std::lock_guard<std::mutex> lg(p.lock);
            p.seen = std::move(seen);
            p.switch2 = switch2;
        }

        std::string keys[PAD_SEATS];
        LocalSend send;
        {
            std::lock_guard<std::mutex> lg(p.lock);
            for (int s = 0; s < PAD_SEATS; s++){
                keys[s] = p.keys[s];
            }
            send = p.send;
        }
        for (int s = 0; s < PAD_SEATS; s++){
            Seat& seat = seats[s];
            const auto found = ids.find(keys[s]);
            const SDL_JoystickID want = keys[s].empty() || found == ids.end() ? 0 : found->second;
            if (seat.pad != nullptr && (seat.id != want || !SDL_GamepadConnected(seat.pad))){
                SDL_CloseGamepad(seat.pad);
                seat.pad = nullptr;
                seat.id = 0;
            }
            if (seat.pad == nullptr && want != 0){
                seat.pad = SDL_OpenGamepad(want);
                seat.id = seat.pad != nullptr ? want : 0;
                //  The table of the settings, once per gamepad opened: a
                //  change there counts from the next gamepad on.
                mapping = pad_mapping();
            }
            ProControllerState state;
            if (seat.pad != nullptr){
                state = pad_state(read_gamepad(seat.pad), mapping);
            }
            //  A change at once, a held state again now and then (the
            //  controller holds a state for 2 s); a gamepad that went away
            //  lets go of everything.
            if (!(state == seat.last) || (!state.is_neutral() && now >= seat.repeat)){
                if (send){
                    send(s, state);
                }
                seat.last = state;
                seat.repeat = now + PAD_REPEAT;
            }
            std::lock_guard<std::mutex> lg(p.lock);
            p.connected[s] = seat.pad != nullptr;
        }
        std::this_thread::sleep_for(PAD_POLL);
    }
    for (Seat& seat : seats){
        if (seat.pad != nullptr){
            SDL_CloseGamepad(seat.pad);
        }
    }
}
#endif

}

bool local_pads_in_build(){
#ifdef PA_SDL
    return true;
#else
    return false;
#endif
}

std::string local_pad_key(const std::string& name, int nth){
    return name + "#" + std::to_string(nth);
}
std::string local_pad_shown(const std::string& name, int nth){
    return nth <= 1 ? name : name + " (" + std::to_string(nth) + ")";
}

std::vector<LocalPad> local_pads(){
    Pads& p = pads();
#ifdef PA_SDL
    //  The list comes from the thread; it runs while this panel lists them.
    {
        std::lock_guard<std::mutex> lg(p.lock);
        if (!p.running){
            p.stopping.store(false);
            p.thread = PoolThread(pad_loop);
            p.running = true;
        }
    }
#endif
    std::lock_guard<std::mutex> lg(p.lock);
    return p.seen;
}

bool is_switch2_pad(uint16_t vendor, uint16_t product){
    return vendor == 0x057e && (product == 0x2066 || product == 0x2067 || product == 0x2069 || product == 0x2073);
}
bool switch2_pad_unread(){
    Pads& p = pads();
    std::lock_guard<std::mutex> lg(p.lock);
    return p.switch2;
}

void set_local_send(LocalSend send){
    Pads& p = pads();
    std::lock_guard<std::mutex> lg(p.lock);
    p.send = std::move(send);
}

void set_local_pad(int seat, const std::string& key){
    if (seat < 0 || seat >= PAD_SEATS){
        return;
    }
    Pads& p = pads();
    std::lock_guard<std::mutex> lg(p.lock);
    p.keys[seat] = key;
    if (key.empty()){
        p.connected[seat] = false;
    }
#ifdef PA_SDL
    if (!key.empty() && !p.running){
        p.stopping.store(false);
        p.thread = PoolThread(pad_loop);
        p.running = true;
    }
#endif
}
std::string local_pad(int seat){
    if (seat < 0 || seat >= PAD_SEATS){
        return std::string();
    }
    Pads& p = pads();
    std::lock_guard<std::mutex> lg(p.lock);
    return p.keys[seat];
}
bool local_pad_connected(int seat){
    if (seat < 0 || seat >= PAD_SEATS){
        return false;
    }
    Pads& p = pads();
    std::lock_guard<std::mutex> lg(p.lock);
    return p.connected[seat];
}

void stop_local_pads(){
    Pads& p = pads();
    PoolThread thread;
    {
        std::lock_guard<std::mutex> lg(p.lock);
        if (!p.running){
            return;
        }
        p.running = false;
        thread = std::move(p.thread);
    }
    p.stopping.store(true);
    if (thread.joinable()){
        thread.join();
    }
}

}
}
}
