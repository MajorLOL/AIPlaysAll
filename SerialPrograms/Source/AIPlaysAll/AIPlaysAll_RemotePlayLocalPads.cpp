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
#include "AIPlaysAll_RemotePlayLocalPads.h"
#ifdef PA_SDL
#include <SDL3/SDL.h>
#include "ControllerInput/Gamepad/GamepadInput_SDL.h"
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RemotePlay{

using NintendoSwitch::ProControllerState;

namespace{

constexpr int PAD_SEATS = 3;

struct Pads{
    std::mutex lock;
    std::string keys[PAD_SEATS];
    bool connected[PAD_SEATS] = {};
    std::vector<LocalPad> seen;
    LocalSend send;
    std::thread thread;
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
            std::lock_guard<std::mutex> lg(p.lock);
            p.seen = std::move(seen);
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
            }
            ProControllerState state;
            if (seat.pad != nullptr){
                state = read_gamepad(seat.pad).controller_state;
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
            p.thread = std::thread(pad_loop);
            p.running = true;
        }
    }
#endif
    std::lock_guard<std::mutex> lg(p.lock);
    return p.seen;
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
        p.thread = std::thread(pad_loop);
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
    std::thread thread;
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
