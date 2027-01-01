/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The last part of the story: Giovanni's gym in Viridian City, the guards of
 *  Route 23, Victory Road, the Elite Four, the champion and the Hall of Fame.
 *  And what is the same in many maps: statues, shelves, hidden items, PCs.
 *
 */

#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


// ---------------------------------------------------------------------------
//  The way to the Indigo Plateau
// ---------------------------------------------------------------------------

//  The guards of Route 23: "number" is the badge, the CASCADEBADGE first.
void Game::badge_guard(int number){
    static const char* const BADGES[7] = {"CASCADEBADGE", "THUNDERBADGE", "RAINBOWBADGE", "SOULBADGE", "MARSHBADGE", "VOLCANOBADGE", "EARTHBADGE"};
    ram(wWhichBadge) = (uint8_t)number;
    set_buffer(wNameBuffer, BADGES[number]);
    if (!((ram(wObtainedBadges) >> (number + 1)) & 1)){
        print("_Route23YouDontHaveTheBadgeYetText");
        note(std::string("No way without the ") + BADGES[number]);
        simulate("D");
        return;
    }
    print("_Route23OhThatIsTheBadgeText");
    print_more("_Route23GoRightAheadText");
    change_event(c("EVENT_PASSED_CASCADEBADGE_CHECK") + number, true);
}

void Game::add_scripts_league(){
    on_map_script("VIRIDIAN_GYM", [this]{ spinners("ViridianGymArrowTilePlayerMovement"); });
    on_text("ViridianGymGiovanniText", [this]{
        if (event("EVENT_BEAT_VIRIDIAN_GYM_GIOVANNI") && event("EVENT_GOT_TM27")){
            m_no_wait = true;
            print("_ViridianGymGiovanniPostBattleAdviceText");
            wait_for_button();
            delay(30);
            hide("TOGGLE_VIRIDIAN_GYM_GIOVANNI");
            delay(30);
            return;
        }
        leader(Leader{
            "OPP_GIOVANNI", 3, 7, "EVENT_BEAT_VIRIDIAN_GYM_GIOVANNI", "EVENT_GOT_TM27", "TM_FISSURE", "_ViridianGymGiovanniPreBattleText",
            "_ViridianGymGiovanniReceivedEarthBadgeText", "_ViridianGymGiovanniEarthBadgeInfoText", "ViridianGymGiovanniReceivedTM27Text",
            "_ViridianGymGiovanniTM27NoRoomText", "_ViridianGymGiovanniPostBattleAdviceText"
        }, [this]{
            for (int number = c("EVENT_BEAT_VIRIDIAN_GYM_TRAINER_0"); number <= c("EVENT_BEAT_VIRIDIAN_GYM_TRAINER_7"); number++){
                change_event(number, true);
            }
            show("TOGGLE_ROUTE_22_RIVAL_2");
            set("EVENT_2ND_ROUTE22_RIVAL_BATTLE");
            set("EVENT_ROUTE22_RIVAL_WANTS_BATTLE");
        });
    });
    on_text("ViridianGymGymGuideText", [this]{
        print(event("EVENT_BEAT_VIRIDIAN_GYM_GIOVANNI") ? "_ViridianGymGuidePostBattleText" : "_ViridianGymGuidePreBattleText");
    });

    //  Houses with a door on one route and a stair to another one: outside is
    //  always the route that they stand on.
    for (const std::pair<const char*, const char*>& house : {
        std::pair<const char*, const char*>{"UNDERGROUND_PATH_ROUTE_5", "ROUTE_5"},
        std::pair<const char*, const char*>{"UNDERGROUND_PATH_ROUTE_6", "ROUTE_6"},
        std::pair<const char*, const char*>{"UNDERGROUND_PATH_ROUTE_7", "ROUTE_7"},
        std::pair<const char*, const char*>{"UNDERGROUND_PATH_ROUTE_8", "ROUTE_8"},
        std::pair<const char*, const char*>{"DIGLETTS_CAVE_ROUTE_2", "ROUTE_2"},
        std::pair<const char*, const char*>{"DIGLETTS_CAVE_ROUTE_11", "ROUTE_11"},
    }){
        const int route = c(house.second);
        on_map_script(house.first, [this, route]{ ram(wLastMap) = (uint8_t)route; });
    }

    on_map_script("ROUTE_22_GATE", [this]{
        if (ram(wRoute22GateCurScript) == c("SCRIPT_ROUTE22GATE_PLAYER_MOVING") && !simulating()){
            unlock();
            ram(wRoute22GateCurScript) = (uint8_t)c("SCRIPT_ROUTE22GATE_DEFAULT");
        }
        if (ram(wRoute22GateCurScript) == c("SCRIPT_ROUTE22GATE_DEFAULT") && (on(4, 2) || on(5, 2))){
            if (yellow()){
                set_player_facing(FACE_LEFT);
            }
            tell("TEXT_ROUTE22GATE_GUARD");
        }
        ram(wLastMap) = (uint8_t)(ram(wYCoord) < 4 ? c("ROUTE_23") : c("ROUTE_22"));
    });
    on_text("Route22GateGuardText", [this]{
        if (ram(wObtainedBadges) & 1){
            print("_Route22GateGuardGoRightAheadText");
            ram(wRoute22GateCurScript) = (uint8_t)c("SCRIPT_ROUTE22GATE_NOOP");
            return;
        }
        print("_Route22GateGuardNoBoulderbadgeText");
        print("_Route22GateGuardICantLetYouPassText");
        simulate("D");
        ram(wRoute22GateCurScript) = (uint8_t)c("SCRIPT_ROUTE22GATE_PLAYER_MOVING");
    });

    on_map_script("ROUTE_23", [this]{
        if (just_loaded_again()){
            reset("EVENT_VICTORY_ROAD_2_BOULDER_ON_SWITCH1");
            reset("EVENT_VICTORY_ROAD_2_BOULDER_ON_SWITCH2");
            reset("EVENT_VICTORY_ROAD_3_BOULDER_ON_SWITCH1");
            reset("EVENT_VICTORY_ROAD_3_BOULDER_ON_SWITCH2");
            show("TOGGLE_VICTORY_ROAD_3F_BOULDER");
            hide("TOGGLE_VICTORY_ROAD_2F_BOULDER");
        }
        if (controlled()){
            return;
        }
        static const int LINES[7] = {35, 56, 85, 96, 105, 119, 136};
        for (int guard = 0; guard < 7; guard++){
            if (ram(wYCoord) != LINES[guard] || (guard == 0 && ram(wXCoord) >= 14)){
                continue;
            }
            const int flag = c("EVENT_PASSED_CASCADEBADGE_CHECK") + 6 - guard;
            if (!((ram(wEventFlags + flag / 8) >> (flag % 8)) & 1)){
                display_text(guard + 1);
            }
            return;
        }
    });
    static const char* const GUARDS[7] = {
        "Route23Guard1Text", "Route23Guard2Text", "Route23Swimmer1Text", "Route23Swimmer2Text", "Route23Guard3Text", "Route23Guard4Text", "Route23Guard5Text"
    };
    for (int guard = 0; guard < 7; guard++){
        on_text(GUARDS[guard], [this, guard]{ badge_guard(6 - guard); });
    }

    on_map_script("INDIGO_PLATEAU_LOBBY", [this]{
        if (!just_loaded_again()){
            return;
        }
        reset("EVENT_VICTORY_ROAD_1_BOULDER_ON_SWITCH");
        if (bit(wElite4Flags, "BIT_STARTED_ELITE_4")){
            //  A new attempt: all four fight again.
            set_bit(wElite4Flags, "BIT_STARTED_ELITE_4", false);
            for (int number = c("INDIGO_PLATEAU_EVENTS_START"); number <= c("EVENT_LANCES_ROOM_LOCK_DOOR"); number++){
                change_event(number, false);
            }
        }
    });

    //  Victory Road: a boulder on a plate opens the way.
    on_map_script("VICTORY_ROAD_1F", [this]{
        if (just_loaded() && event("EVENT_VICTORY_ROAD_1_BOULDER_ON_SWITCH")){
            replace_block(4, 6, 0x1d);
        }
        if (!event("EVENT_VICTORY_ROAD_1_BOULDER_ON_SWITCH") && boulder_is_at(17, 13)){
            set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
            set("EVENT_VICTORY_ROAD_1_BOULDER_ON_SWITCH");
            no_trainers();
        }
    });
    on_map_script("VICTORY_ROAD_2F", [this]{
        if (just_loaded_again()){
            reset("EVENT_VICTORY_ROAD_1_BOULDER_ON_SWITCH");
            set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
        }
        if (just_loaded()){
            if (event("EVENT_VICTORY_ROAD_2_BOULDER_ON_SWITCH1")){
                replace_block(3, 4, 0x15);
            }
            if (event("EVENT_VICTORY_ROAD_2_BOULDER_ON_SWITCH2")){
                replace_block(11, 7, 0x1d);
            }
        }
        const char* const plate = boulder_is_at(1, 16) ? "EVENT_VICTORY_ROAD_2_BOULDER_ON_SWITCH1" :
            boulder_is_at(9, 16) ? "EVENT_VICTORY_ROAD_2_BOULDER_ON_SWITCH2" : nullptr;
        if (plate){
            no_trainers();
            if (!event(plate)){
                set(plate);
                set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
            }
        }
    });
    on_map_script("VICTORY_ROAD_3F", [this]{
        if (just_loaded() && event("EVENT_VICTORY_ROAD_3_BOULDER_ON_SWITCH1")){
            replace_block(3, 5, 0x1d);
        }
        if (bit(wMiscFlags, "BIT_PUSHED_BOULDER")){
            set_bit(wMiscFlags, "BIT_PUSHED_BOULDER", false);
            if (boulder_is_at(3, 5)){
                set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
                set("EVENT_VICTORY_ROAD_3_BOULDER_ON_SWITCH1");
                no_trainers();
                return;
            }
            if (boulder_is_at(23, 15) && !event("EVENT_VICTORY_ROAD_3_BOULDER_ON_SWITCH2")){
                set("EVENT_VICTORY_ROAD_3_BOULDER_ON_SWITCH2");
                hide("TOGGLE_VICTORY_ROAD_3F_BOULDER");
                show("TOGGLE_VICTORY_ROAD_2F_BOULDER");
                note("The boulder falls to the second floor");
            }
        }
        if (falls_down("VICTORY_ROAD_2F", Spot{23, 15}, 2)){
            no_trainers();
        }
    });
    add_scripts_elite();
}
bool Game::boulder_is_at(int x, int y) const{
    const int person = ram(hSpriteIndex);
    if (person < 1 || person > 15){
        return false;
    }
    const Spot there = person_at(person);
    return there.x == x && there.y == y;
}


// ---------------------------------------------------------------------------
//  The Elite Four and the champion
// ---------------------------------------------------------------------------

void Game::add_scripts_elite(){
    struct Room{
        const char* map;
        const char* beaten;
        const char* walked;
        const char* stay;
        const char* member;
        int open;
        int closed;
    };
    const auto room = [this](const Room& one){
        const Room the = one;
        const auto script = [this, the]{
            if (just_loaded()){
                if (on_map("LORELEIS_ROOM")){
                    set_bit(wElite4Flags, "BIT_STARTED_ELITE_4");
                }
                replace_block(2, 0, event(the.beaten) ? the.open : the.closed);
            }
            if (controlled()){
                return;
            }
            const Spot at = here();
            if ((at.x != 4 && at.x != 5) || (at.y != 10 && at.y != 11)){
                return;
            }
            //  Who goes in cannot go back.
            if (at.y == 11 && !event(the.walked)){
                set(the.walked);
                simulate("UUUUUU");
                return;
            }
            tell(the.stay);
            simulate("U");
        };
        on_map_script(the.map, script);
        on_trainer_beaten(the.map, [this, the]{
            tell(the.member);
            if (on_map("AGATHAS_ROOM")){
                ram(wChampionsRoomCurScript) = (uint8_t)c("SCRIPT_CHAMPIONSROOM_PLAYER_ENTERS");
            }
        });
    };
    room(Room{"LORELEIS_ROOM", "EVENT_BEAT_LORELEIS_ROOM_TRAINER_0", "EVENT_AUTOWALKED_INTO_LORELEIS_ROOM",
        "TEXT_LORELEISROOM_DONT_RUN_AWAY", "TEXT_LORELEISROOM_LORELEI", 0x05, 0x24});
    room(Room{"BRUNOS_ROOM", "EVENT_BEAT_BRUNOS_ROOM_TRAINER_0", "EVENT_AUTOWALKED_INTO_BRUNOS_ROOM",
        "TEXT_BRUNOSROOM_BRUNO_DONT_RUN_AWAY", "TEXT_BRUNOSROOM_BRUNO", 0x05, 0x24});
    room(Room{"AGATHAS_ROOM", "EVENT_BEAT_AGATHAS_ROOM_TRAINER_0", "EVENT_AUTOWALKED_INTO_AGATHAS_ROOM",
        "TEXT_AGATHASROOM_AGATHA_DONT_RUN_AWAY", "TEXT_AGATHASROOM_AGATHA", 0x0e, 0x3b});

    on_map_script("LANCES_ROOM", [this]{
        const auto entrance = [this]{
            const bool shut = event("EVENT_LANCES_ROOM_LOCK_DOOR");
            replace_block(2, 6, shut ? 0x72 : 0x31);
            replace_block(3, 6, shut ? 0x73 : 0x32);
        };
        if (just_loaded()){
            entrance();
        }
        if (event("EVENT_BEAT_LANCE") || controlled()){
            no_trainers();
            return;
        }
        if (on(5, 1) || on(6, 2)){
            tell("TEXT_LANCESROOM_LANCE");
        }else if ((on(5, 11) || on(6, 11)) && !event("EVENT_LANCES_ROOM_LOCK_DOOR")){
            set("EVENT_LANCES_ROOM_LOCK_DOOR");
            entrance();
        }else if (on(24, 16)){
            ram(wJoyIgnore) = 0xff;
            simulate(std::string("LLLLLLDDDDDDDLLLLLLLLLLLL") + (yellow() ? "UUUUUUUUUUUUU" : "UUUUUUUUUUUU"));
        }
    });
    on_trainer_beaten("LANCES_ROOM", [this]{ tell("TEXT_LANCESROOM_LANCE"); });
    on_text("LancesRoomLanceAfterBattleText", [this]{ set("EVENT_BEAT_LANCE"); });

    on_map_script("CHAMPIONS_ROOM", [this]{
        uint8_t& script = ram(wChampionsRoomCurScript);
        const int now = script;
        if (now == c("SCRIPT_CHAMPIONSROOM_PLAYER_ENTERS")){
            simulate("UUURU");
            ram(wJoyIgnore) = 0xff;
            script = (uint8_t)c("SCRIPT_CHAMPIONSROOM_RIVAL_READY_TO_BATTLE");
            return;
        }
        if (now == c("SCRIPT_CHAMPIONSROOM_CLEANUP_SCRIPT")){
            if (!simulating()){
                unlock();
                script = (uint8_t)c("SCRIPT_CHAMPIONSROOM_DEFAULT");
            }
            return;
        }
        if (now != c("SCRIPT_CHAMPIONSROOM_RIVAL_READY_TO_BATTLE") || simulating()){
            return;
        }
        unlock();
        set_bit(wOptions, "BIT_BATTLE_ANIMATION", false);           //  (The set bit means: off)
        tell("TEXT_CHAMPIONSROOM_RIVAL");
        script = (uint8_t)c("SCRIPT_CHAMPIONSROOM_DEFAULT");        //  If he wins
        const int rival = c("CHAMPIONSROOM_RIVAL");
        const int oak = c("CHAMPIONSROOM_OAK");
        if (!fight("OPP_RIVAL3", rival_team(1, ram(wRivalStarter)), "_RivalDefeatedText")){
            return;
        }
        set("EVENT_BEAT_CHAMPION_RIVAL");
        lock();
        tell("TEXT_CHAMPIONSROOM_RIVAL");
        lock();
        tell("TEXT_CHAMPIONSROOM_OAK");
        show("TOGGLE_CHAMPIONS_ROOM_OAK");
        person_walks(oak, "UUUUU");
        set_player_facing(FACE_LEFT);
        face(rival, FACE_LEFT);
        face(oak, FACE_DOWN);
        lock();
        tell("TEXT_CHAMPIONSROOM_OAK_CONGRATULATES_PLAYER");
        face(oak, FACE_RIGHT);
        lock();
        tell("TEXT_CHAMPIONSROOM_OAK_DISAPPOINTED_WITH_RIVAL");
        face(oak, FACE_DOWN);
        lock();
        tell("TEXT_CHAMPIONSROOM_OAK_COME_WITH_ME");
        person_walks(oak, "UU");
        hide("TOGGLE_CHAMPIONS_ROOM_OAK");
        simulate("LUUUU");
        ram(wJoyIgnore) = 0xff;
        script = (uint8_t)c("SCRIPT_CHAMPIONSROOM_CLEANUP_SCRIPT");
    });
    on_text("ChampionsRoomRivalText", [this]{
        print(event("EVENT_BEAT_CHAMPION_RIVAL") ? "_ChampionsRoomRivalAfterBattleText" : "_ChampionsRoomRivalIntroText");
    });
    on_map_script("HALL_OF_FAME", [this]{
        if (ram(wHallOfFameCurScript) == c("SCRIPT_HALLOFFAME_DEFAULT")){
            simulate("UUUUU");
            ram(wJoyIgnore) = 0xff;
            ram(wHallOfFameCurScript) = (uint8_t)c("SCRIPT_HALLOFFAME_OAK_CONGRATULATIONS");
            return;
        }
        if (simulating()){
            return;
        }
        set_player_facing(FACE_RIGHT);
        face(c("HALLOFFAME_OAK"), FACE_LEFT);
        unlock();
        tell("TEXT_HALLOFFAME_OAK");
        ram(wJoyIgnore) = 0xff;
        hide("TOGGLE_CERULEAN_CAVE_GUY");
        hall_of_fame();
    });
}

//  The team is shown and written down, the names of those who made the game run
//  over the screen, the game is saved: then it begins again with the title.
void Game::hall_of_fame(){
    unlock();
    clear(0, 0, 19, 17);
    note("Into the Hall of Fame");
    if (ram(wNumHoFTeams) != 0xff){
        ram(wNumHoFTeams)++;
    }
    ram(hWY) = 0x90;
    delay(100);
    for (int index = 0; index < ram(wPartyCount); index++){
        clear(0, 0, 19, 17);
        write_name(1, 4, wPartyMonNicks + index * 11);
        write_number(4, 6, ram(member(index) + 0x21), 3, false, true);
        delay(180);
        frame_box(2, 13, 17, 17);
        write(4, 15, "HALL OF FAME");
        delay(180);
    }
    clear(0, 0, 19, 17);
    frame_box(0, 4, 12, 16);
    write_name(1, 6, wPlayerName);
    write(1, 8, "PLAY TIME");
    delay(300);
    ram(hWY) = 0;
    clear(0, 0, 19, 17);
    delay(4200);
    write(6, 8, "THE END");
    set_bit(wStatusFlags7, "BIT_NO_MAP_MUSIC", false);
    set_bit(wElite4Flags, "BIT_UNUSED_BEAT_ELITE_4");
    ram(wLoreleisRoomCurScript) = 0;
    ram(wBrunosRoomCurScript) = 0;
    ram(wAgathasRoomCurScript) = 0;
    ram(wLancesRoomCurScript) = 0;
    ram(wHallOfFameCurScript) = 0;
    for (int number = c("INDIGO_PLATEAU_EVENTS_START"); number <= c("INDIGO_PLATEAU_EVENTS_END"); number++){
        change_event(number, false);
    }
    ram(wLastBlackoutMap) = (uint8_t)c("PALLET_TOWN");
    write_save();
    delay(600);
    wait_for_button();
    throw Leave::RESET;
}


// ---------------------------------------------------------------------------
//  What is the same in many maps
// ---------------------------------------------------------------------------

void Game::add_scripts_everywhere(){
    on_hidden("HiddenItems", [this]{ hidden_item(); });
    on_hidden("HiddenCoins", [this]{ hidden_coins(); });
    on_hidden("Bookshelf", [this]{
        const Spot ahead = in_front();
        const bool shop_shelf = ram(wCurMapTileset) == c("MART") || ram(wCurMapTileset) == c("POKECENTER");
        const bool lift = ram(wCurMapTileset) == c("LOBBY") && tile_in_map(ahead.x, ahead.y) == 0x16;
        say(lift ? "_ElevatorText" : shop_shelf ? "_PokemonStuffText" : "_PokemonBooksText");
    });
    on_hidden("GymStatues", [this]{
        const Label gyms = m_source.label("MapBadgeFlags");
        for (int at = 0; m_source.rom(gyms, at) != 0xff; at += 2){
            if (m_source.rom(gyms, at) == ram(wCurMap) && facing() == FACE_UP){
                const int badge = m_source.rom(gyms, at + 1);
                say((ram(wBeatGymFlags) & badge) == badge ? "_GymStatueText2" : "_GymStatueText1");
            }
        }
    });
    //  A PC: it is turned on and off again. Its lists are not part of the model.
    on_hidden("OpenPokemonCenterPC", [this]{
        if (facing() == FACE_UP){
            say("_TurnedOnPC1Text");
        }
    });
    on_hidden("OpenRedsPC", [this]{
        if (facing() == FACE_UP){
            say("_TurnedOnPC2Text");
        }
    });
}

void Game::add_scripts(){
    add_scripts_pallet();
    add_scripts_viridian();
    add_scripts_pewter();
    add_scripts_cerulean();
    add_scripts_vermilion();
    add_scripts_celadon();
    add_scripts_lavender();
    add_scripts_saffron();
    add_scripts_fuchsia();
    add_scripts_cinnabar();
    add_scripts_league();
    add_scripts_everywhere();
}


}
}
