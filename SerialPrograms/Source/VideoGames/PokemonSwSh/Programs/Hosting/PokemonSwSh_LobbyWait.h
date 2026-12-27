/*  Lobby Wait
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_LobbyWait_H
#define PokemonAutomation_PokemonSwSh_LobbyWait_H

#include <algorithm>
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_AutoHosts.h"
#include "VideoGames/PokemonSwSh/Inference/Dens/PokemonSwSh_RaidLobbyReader.h"
#include "PokemonSwSh_RaidBanList.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  AIPlaysAll: the wait before the program goes to the friend requests. The lobby
//  closes 3 minutes after it opened ("full_lobby_timer"), so this leaves the time
//  that the requests take ("accept_duration" and the way there and back).
inline Milliseconds pause_before_accept_FRs(
    Milliseconds pause,
    Milliseconds full_lobby_timer,
    Milliseconds accept_duration
){
    const Milliseconds latest = full_lobby_timer - accept_duration - 30000ms;
    return std::max<Milliseconds>(0ms, std::min(pause, latest));
}

static RaidLobbyState raid_lobby_wait(
    ConsoleHandle& console, ProControllerContext& context,
    bool HOST_ONLINE,
    uint8_t accept_FR_slot,
    Milliseconds accept_FR_pause,
    Milliseconds lobby_wait_delay,
    const RaidBanList& ban_list
){
    Milliseconds GAME_TO_HOME_DELAY_SAFE = GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0;
    Milliseconds AUTO_FR_DURATION = GameSettings::instance().AUTO_FR_DURATION0;
    bool TOLERATE_SYSTEM_UPDATE_MENU_SLOW = ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_SLOW;
    Milliseconds FULL_LOBBY_TIMER = GameSettings::instance().FULL_LOBBY_TIMER0;

    context.wait_for_all_requests();
    WallClock start = current_time();
    WallClock deadline_start_time = start + lobby_wait_delay;
    WallClock deadline_lobby_limit = start + FULL_LOBBY_TIMER;
    RaidLobbyReader inference(console.logger(), console.overlay());
    RaidLobbyState state;

    //  AIPlaysAll: each time the lobby is read, the names are held against the ban list.
    auto read_lobby = [&]{
        VideoSnapshot screen = console.video().snapshot();
        RaidLobbyState lobby = inference.read(screen);
        lobby.refused = banned_raider_in_lobby(console, context, screen, lobby, ban_list);
        return lobby;
    };
    auto done_waiting = [&]{
        return state.refused || (state.valid && state.raid_is_full() && state.raiders_are_ready());
    };

    if (HOST_ONLINE && accept_FR_slot > 0){
        //  AIPlaysAll: leave the lobby with the raid code on the screen first.
        const Milliseconds pause = pause_before_accept_FRs(
            accept_FR_pause, FULL_LOBBY_TIMER,
            GAME_TO_HOME_DELAY_SAFE + AUTO_FR_DURATION
        );
        const WallClock pause_end = start + pause;
        while (pause > 0ms){
            state = read_lobby();
            if (done_waiting()){
                return state;
            }
            const WallClock now = current_time();
            if (now >= pause_end){
                break;
            }
            context.wait_for(std::min<Milliseconds>(
                1000ms, std::chrono::duration_cast<Milliseconds>(pause_end - now) + 1ms
            ));
        }

        const WallClock accept_start = current_time();
        accept_FRs(
            console, context,
            accept_FR_slot - 1, true,
            GAME_TO_HOME_DELAY_SAFE,
            AUTO_FR_DURATION,
            TOLERATE_SYSTEM_UPDATE_MENU_SLOW
        );
        context.wait_for_all_requests();
        WallDuration time_elapsed = current_time() - start;
        WallDuration delay = current_time() - accept_start;

        while (true){
            state = read_lobby();
            if (done_waiting()){
                return state;
            }
            time_elapsed = current_time() - start;
            if (time_elapsed + delay >= lobby_wait_delay){
                break;
            }
            accept_FRs(
                console, context,
                accept_FR_slot - 1, false,
                GAME_TO_HOME_DELAY_SAFE,
                AUTO_FR_DURATION,
                TOLERATE_SYSTEM_UPDATE_MENU_SLOW
            );
            context.wait_for_all_requests();
        }
    }

    while (true){
        state = read_lobby();
        if (done_waiting()){
            return state;
        }
        if (current_time() > deadline_start_time){
            break;
        }
        context.wait_for(std::chrono::milliseconds(1000));
    }

//    context.wait_for_all_requests();

    while (true){
        if (state.refused || !state.valid || state.raiders_are_ready()){
            return state;
        }
        if (current_time() > deadline_lobby_limit){
            return state;
        }
        context.wait_for(std::chrono::milliseconds(1000));
        state = read_lobby();
    }
}



}
}
}
#endif

