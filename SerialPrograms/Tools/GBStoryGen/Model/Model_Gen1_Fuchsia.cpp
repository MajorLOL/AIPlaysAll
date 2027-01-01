/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What happens in and around Fuchsia City: the Safari Zone with its steps and
 *  balls, the warden, Koga; the boulders and currents of the Seafoam Islands.
 *
 */

#include <algorithm>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


// ---------------------------------------------------------------------------
//  The Safari Zone
// ---------------------------------------------------------------------------

//  Out of steps or of balls: back at the entrance.
void Game::safari_ends(){
    say([&]{
        if (ram(wNumSafariBalls)){
            print("_TimesUpText");
        }
        print("_GameOverText");
    });
    note("The Safari Game is over");
    ram(wPlayerMovingDirection) = 0;
    ram(hWarpDestinationMap) = (uint8_t)c("SAFARI_ZONE_GATE");
    ram(wDestinationWarpID) = 3;
    ram(wSafariZoneGateCurScript) = (uint8_t)c("SCRIPT_SAFARIZONEGATE_LEAVING_SAFARI");
    set("EVENT_SAFARI_GAME_OVER");
    ram(wSafariZoneGameOver) = 1;
}
void Game::safari_balls(){
    if (event("EVENT_IN_SAFARI_ZONE") && !ram(wNumSafariBalls)){
        safari_ends();
    }else{
        ram(wSafariZoneGameOver) = 0;
    }
}
void Game::safari_steps(){
    const int left = big(wSafariSteps);
    if (left == 0){
        safari_ends();
        return;
    }
    set_big(wSafariSteps, left - 1);
    ram(wSafariZoneGameOver) = 0;
}

//  How somebody who cannot pay gets in: only in Yellow.
int Game::safari_for_less(){
    if (!yellow()){
        print("_SafariZoneGateSafariZoneWorker1NotEnoughMoneyText");
        return 0;
    }
    if (money() == 0){
        const int asked = ram(wSafariSteps);
        ram(wSafariSteps)++;
        print(asked == 0 ? "_SafariZoneLowCostText5" : asked == 1 ? "_SafariZoneLowCostText6" : asked == 2 ? "_SafariZoneLowCostText7" : "_SafariZoneLowCostText8");
        if (asked != 3){
            return 0;
        }
        print("_SafariZoneLowCostText3");
        print_more("_SafariZoneLowCostText4");
        return 1;
    }
    print("_SafariZoneGateSafariZoneWorker1NotEnoughMoneyText");
    const int balls = std::min(29, money() / 17 + 1);
    set_money(0);
    print("_SafariZoneLowCostText1");
    money_box();
    print("_SafariZoneLowCostText2");
    return balls;
}

void Game::safari_gate(){
    uint8_t& script = ram(wSafariZoneGateCurScript);
    const int now = script;
    if (now == c("SCRIPT_SAFARIZONEGATE_DEFAULT")){
        const int place = on(3, 2) ? 1 : on(4, 2) ? 2 : 0;
        if (!place){
            return;
        }
        tell("TEXT_SAFARIZONEGATE_SAFARI_ZONE_WORKER1_1");
        ram(wJoyIgnore) = 0xff;
        set_player_facing(FACE_RIGHT);
        if (place == 1){
            simulate("R");
            lock();
            script = (uint8_t)c("SCRIPT_SAFARIZONEGATE_PLAYER_MOVING_RIGHT");
        }else{
            script = (uint8_t)c("SCRIPT_SAFARIZONEGATE_WOULD_YOU_LIKE_TO_JOIN");
        }
    }else if (now == c("SCRIPT_SAFARIZONEGATE_PLAYER_MOVING_RIGHT") || now == c("SCRIPT_SAFARIZONEGATE_WOULD_YOU_LIKE_TO_JOIN")){
        if (now == c("SCRIPT_SAFARIZONEGATE_PLAYER_MOVING_RIGHT") && simulating()){
            return;
        }
        unlock();
        tell("TEXT_SAFARIZONEGATE_SAFARI_ZONE_WORKER1_WOULD_YOU_LIKE_TO_JOIN");
        ram(wJoyIgnore) = 0xff;
    }else if (now == c("SCRIPT_SAFARIZONEGATE_PLAYER_MOVING")){
        if (simulating()){
            return;
        }
        unlock();
        script = (uint8_t)c("SCRIPT_SAFARIZONEGATE_LEAVING_SAFARI");
    }else if (now == c("SCRIPT_SAFARIZONEGATE_LEAVING_SAFARI")){
        set_player_facing(FACE_DOWN);
        if (event("EVENT_SAFARI_GAME_OVER")){
            reset("EVENT_SAFARI_GAME_OVER");
            reset("EVENT_IN_SAFARI_ZONE");
            lock();
            tell("TEXT_SAFARIZONEGATE_SAFARI_ZONE_WORKER1_GOOD_HAUL_COME_AGAIN");
            ram(wNumSafariBalls) = 0;
            simulate("DDD");
            script = (uint8_t)c("SCRIPT_SAFARIZONEGATE_PLAYER_MOVING_DOWN");
        }else{
            tell("TEXT_SAFARIZONEGATE_SAFARI_ZONE_WORKER1_LEAVING_EARLY");
        }
    }else if (now == c("SCRIPT_SAFARIZONEGATE_PLAYER_MOVING_DOWN")){
        if (!simulating()){
            unlock();
            script = (uint8_t)c("SCRIPT_SAFARIZONEGATE_DEFAULT");
        }
    }else if (!simulating()){
        script = ram(wNextSafariZoneGateScript);
    }
}

void Game::add_scripts_fuchsia(){
    on_map_script("SAFARI_ZONE_GATE", [this]{ safari_gate(); });
    on_text("SafariZoneGateSafariZoneWorker1WouldYouLikeToJoinText", [this]{
        m_no_wait = true;
        print("_SafariZoneGateSafariZoneWorker1WouldYouLikeToJoinText");
        money_box();
        const auto out = [this]{
            simulate("D");
            ram(wSafariZoneGateCurScript) = (uint8_t)c("SCRIPT_SAFARIZONEGATE_PLAYER_MOVING_DOWN");
        };
        if (!yes()){
            print("_SafariZoneGateSafariZoneWorker1PleaseComeAgainText");
            wait_for_button();
            out();
            return;
        }
        int balls = 30;
        if (pay(500)){
            money_box();
            print("_SafariZoneGateSafariZoneWorker1ThatllBe500PleaseText");
            print_more("_SafariZoneGateSafariZoneWorker1CallYouOnThePAText");
        }else{
            balls = safari_for_less();
        }
        wait_for_button();
        if (!balls){
            out();
            return;
        }
        ram(wNumSafariBalls) = (uint8_t)balls;
        set_big(wSafariSteps, 502);
        simulate("UUU");
        set("EVENT_IN_SAFARI_ZONE");
        reset("EVENT_SAFARI_GAME_OVER");
        note("Into the Safari Zone with " + std::to_string(balls) + " balls");
        ram(wSafariZoneGateCurScript) = (uint8_t)c("SCRIPT_SAFARIZONEGATE_PLAYER_MOVING");
    });
    on_text("SafariZoneGateSafariZoneWorker1LeavingEarlyText", [this]{
        print("_SafariZoneGateSafariZoneWorker1LeavingEarlyText");
        const bool leaves = yes();
        print(leaves ? "_SafariZoneGateSafariZoneWorker1ReturnSafariBallsText" : "_SafariZoneGateSafariZoneWorker1GoodLuckText");
        set_player_facing(leaves ? FACE_DOWN : FACE_UP);
        simulate(leaves ? "DDD" : "U");
        if (leaves){
            reset("EVENT_SAFARI_GAME_OVER");
            reset("EVENT_IN_SAFARI_ZONE");
        }
        ram(wNextSafariZoneGateScript) = (uint8_t)c(leaves ? "SCRIPT_SAFARIZONEGATE_DEFAULT" : "SCRIPT_SAFARIZONEGATE_LEAVING_SAFARI");
        ram(wSafariZoneGateCurScript) = (uint8_t)c("SCRIPT_SAFARIZONEGATE_SET_SCRIPT_AFTER_MOVE");
    });
    on_text("SafariZoneGateSafariZoneWorker2Text", [this]{
        print("_SafariZoneGateSafariZoneWorker2FirstTimeHereText");
        print(yes() ? "_SafariZoneGateSafariZoneWorker2SafariZoneExplanationText" : "_SafariZoneGateSafariZoneWorker2YoureARegularHereText");
    });
    on_text("SafariZoneSecretHouseFishingGuruText", [this]{
        present("EVENT_GOT_HM03", "HM_SURF", "_SafariZoneSecretHouseFishingGuruYouHaveWonText", "_SafariZoneSecretHouseFishingGuruReceivedHM03Text",
            "_SafariZoneSecretHouseFishingGuruHM03NoRoomText", "_SafariZoneSecretHouseFishingGuruHM03ExplanationText");
    });
    on_text("WardensHouseWardenText", [this]{
        if (event("EVENT_GOT_HM04")){
            print("_WardensHouseWardenHM04ExplanationText");
            return;
        }
        if (has("GOLD_TEETH")){
            print("_WardensHouseWardenGaveTheGoldTeethText");
            print_more("_WardensHouseWardenTeethPoppedInHisTeethText");
            take("GOLD_TEETH");
            set("EVENT_GAVE_GOLD_TEETH");
        }else if (!event("EVENT_GAVE_GOLD_TEETH")){
            print("_WardensHouseWardenGibberish1Text");
            print(yes() ? "_WardensHouseWardenGibberish2Text" : "_WardensHouseWardenGibberish3Text");
            return;
        }
        print("_WardensHouseWardenThanksText");
        if (!give("HM_STRENGTH")){
            print("_WardensHouseWardenHM04NoRoomText");
            return;
        }
        print("_WardensHouseWardenReceivedHM04Text");
        set("EVENT_GOT_HM04");
    });
    on_text("WardensHouseDisplayText", [this]{
        const bool left = ram(hSpriteIndex) == c("TEXT_WARDENSHOUSE_DISPLAY_LEFT");
        print(left ? "_WardensHouseDisplayPhotosAndFossilsText" : "_WardensHouseDisplayMerchandiseText");
    });
    on_text("FuchsiaGoodRodHouseFishingGuruText", [this]{
        if (bit(wStatusFlags1, "BIT_GOT_GOOD_ROD")){
            print("_FuchsiaGoodRodHouseFishingGuruHowAreTheFishText");
            return;
        }
        print("_FuchsiaGoodRodHouseFishingGuruText");
        if (!yes()){
            print("_FuchsiaGoodRodHouseFishingGuruThatsSoDisappointingText");
        }else if (give("GOOD_ROD")){
            set_bit(wStatusFlags1, "BIT_GOT_GOOD_ROD");
            print("_FuchsiaGoodRodHouseFishingGuruReceivedGoodRodText");
        }else{
            print("_FuchsiaGoodRodHouseFishingGuruNoRoomText");
        }
    });
    on_text("FuchsiaCityFossilSignText", [this]{
        const bool dome = event("EVENT_GOT_DOME_FOSSIL");
        const bool helix = event("EVENT_GOT_HELIX_FOSSIL");
        print(dome ? "_FuchsiaCityFossilSignOmanyteText" : helix ? "_FuchsiaCityFossilSignKabutoText" : "_FuchsiaCityFossilSignUndeterminedText");
        if (dome || helix){
            dex_page(c(dome ? "OMANYTE" : "KABUTO"));
        }
    });
    const auto kept = [this](const char* text, const char* sign, const char* species){
        on_text(text, [this, sign, species]{
            print(sign);
            dex_page(c(species));
        });
    };
    kept("FuchsiaCityChanseySignText", "_FuchsiaCityChanseySignText", "CHANSEY");
    kept("FuchsiaCityVoltorbSignText", "_FuchsiaCityVoltorbSignText", "VOLTORB");
    kept("FuchsiaCityKangaskhanSignText", "_FuchsiaCityKangaskhanSignText", "KANGASKHAN");
    kept("FuchsiaCitySlowpokeSignText", "_FuchsiaCitySlowpokeSignText", "SLOWPOKE");
    kept("FuchsiaCityLaprasSignText", "_FuchsiaCityLaprasSignText", "LAPRAS");
    on_text("FuchsiaGymKogaText", [this]{
        leader(Leader{
            "OPP_KOGA", 1, 4, "EVENT_BEAT_KOGA", "EVENT_GOT_TM06", "TM_TOXIC", "_FuchsiaGymKogaBeforeBattleText",
            "_FuchsiaGymKogaReceivedSoulBadgeText", "_FuchsiaGymKogaSoulBadgeInfoText", "_FuchsiaGymKogaReceivedTM06Text",
            "_FuchsiaGymKogaTM06NoRoomText", "_FuchsiaGymKogaPostBattleAdviceText"
        }, [this]{
            for (int number = c("EVENT_BEAT_FUCHSIA_GYM_TRAINER_0"); number <= c("EVENT_BEAT_FUCHSIA_GYM_TRAINER_5"); number++){
                change_event(number, true);
            }
        });
    });
    on_text("FuchsiaGymGymGuideText", [this]{
        guide(4, [this]{ print("_FuchsiaGymGymGuideChampInMakingText"); }, "_FuchsiaGymGymGuideBeatKogaText");
    });
    add_scripts_seafoam();
}


// ---------------------------------------------------------------------------
//  The Seafoam Islands
// ---------------------------------------------------------------------------

//  A place where the floor is open. The player falls, with "number" for where.
bool Game::falls_down(const char* map, Spot hole, int number){
    if (bit(wStatusFlags3, "BIT_ON_DUNGEON_WARP") || !on(hole.x, hole.y)){
        return false;
    }
    drop_to(map, number);
    return true;
}
//  True: go on with the rest of the map's script.
bool Game::seafoam_floor(const SeafoamFloor& floor){
    if (bit(wMiscFlags, "BIT_PUSHED_BOULDER")){
        set_bit(wMiscFlags, "BIT_PUSHED_BOULDER", false);
        const Spot boulder = person_at(ram(hSpriteIndex));
        for (int number = 0; number < 2; number++){
            if (boulder.x == floor.holes[number].x && boulder.y == floor.holes[number].y){
                set(floor.down[number]);
                hide(floor.here[number]);
                show(floor.below[number]);
                note("A boulder falls down hole " + std::to_string(number + 1));
                return true;
            }
        }
        return false;
    }
    return !falls_down(floor.map_below, floor.holes[0], 1) && !falls_down(floor.map_below, floor.holes[1], 2);
}

void Game::add_scripts_seafoam(){
    on_map_script("SEAFOAM_ISLANDS_1F", [this]{
        set("EVENT_IN_SEAFOAM_ISLANDS");
        (void)seafoam_floor(SeafoamFloor{
            "SEAFOAM_ISLANDS_B1F", {{17, 6}, {24, 6}}, {"EVENT_SEAFOAM1_BOULDER1_DOWN_HOLE", "EVENT_SEAFOAM1_BOULDER2_DOWN_HOLE"},
            {"TOGGLE_SEAFOAM_ISLANDS_1F_BOULDER_1", "TOGGLE_SEAFOAM_ISLANDS_1F_BOULDER_2"},
            {"TOGGLE_SEAFOAM_ISLANDS_B1F_BOULDER_1", "TOGGLE_SEAFOAM_ISLANDS_B1F_BOULDER_2"}
        });
    });
    on_map_script("SEAFOAM_ISLANDS_B1F", [this]{
        (void)seafoam_floor(SeafoamFloor{
            "SEAFOAM_ISLANDS_B2F", {{18, 6}, {23, 6}}, {"EVENT_SEAFOAM2_BOULDER1_DOWN_HOLE", "EVENT_SEAFOAM2_BOULDER2_DOWN_HOLE"},
            {"TOGGLE_SEAFOAM_ISLANDS_B1F_BOULDER_1", "TOGGLE_SEAFOAM_ISLANDS_B1F_BOULDER_2"},
            {"TOGGLE_SEAFOAM_ISLANDS_B2F_BOULDER_1", "TOGGLE_SEAFOAM_ISLANDS_B2F_BOULDER_2"}
        });
    });
    on_map_script("SEAFOAM_ISLANDS_B2F", [this]{
        (void)seafoam_floor(SeafoamFloor{
            "SEAFOAM_ISLANDS_B3F", {{19, 6}, {22, 6}}, {"EVENT_SEAFOAM3_BOULDER1_DOWN_HOLE", "EVENT_SEAFOAM3_BOULDER2_DOWN_HOLE"},
            {"TOGGLE_SEAFOAM_ISLANDS_B2F_BOULDER_1", "TOGGLE_SEAFOAM_ISLANDS_B2F_BOULDER_2"},
            {"TOGGLE_SEAFOAM_ISLANDS_B3F_BOULDER_3", "TOGGLE_SEAFOAM_ISLANDS_B3F_BOULDER_4"}
        });
    });
    const auto both = [this](const char* first, const char* second){ return event(first) && event(second); };
    on_map_script("SEAFOAM_ISLANDS_B3F", [this, both]{
        if (!seafoam_floor(SeafoamFloor{
            "SEAFOAM_ISLANDS_B4F", {{3, 16}, {6, 16}}, {"EVENT_SEAFOAM4_BOULDER1_DOWN_HOLE", "EVENT_SEAFOAM4_BOULDER2_DOWN_HOLE"},
            {"TOGGLE_SEAFOAM_ISLANDS_B3F_BOULDER_1", "TOGGLE_SEAFOAM_ISLANDS_B3F_BOULDER_2"},
            {"TOGGLE_SEAFOAM_ISLANDS_B4F_BOULDER_1", "TOGGLE_SEAFOAM_ISLANDS_B4F_BOULDER_2"}
        })){
            return;
        }
        uint8_t& script = ram(wSeafoamIslandsB3FCurScript);
        const uint8_t normal = (uint8_t)c("SCRIPT_SEAFOAMISLANDSB3F_DEFAULT");
        const bool still = both("EVENT_SEAFOAM3_BOULDER1_DOWN_HOLE", "EVENT_SEAFOAM3_BOULDER2_DOWN_HOLE");
        if (script == normal){
            if (!still && on(15, 8)){
                simulate("DDDRRRRRDDDDDD");
                set_bit(wStatusFlags7, "BIT_FORCED_WARP");
                script = (uint8_t)c("SCRIPT_SEAFOAMISLANDSB3F_OBJECT_MOVING1");
                note("The current takes the player away");
            }
        }else if (script == c("SCRIPT_SEAFOAMISLANDSB3F_MOVE_OBJECT")){
            if (still){
                return;
            }
            if (ram(wXCoord) != 18 && ram(wXCoord) != 19){
                script = normal;
                return;
            }
            simulate(ram(wXCoord) == 18 ? "DDDDRRDDDDDD" : "LDDDDRRDDDDDD");
            set_bit(wStatusFlags7, "BIT_FORCED_WARP");
            script = (uint8_t)c("SCRIPT_SEAFOAMISLANDSB3F_OBJECT_MOVING2");
        }else if (!simulating()){
            script = normal;
        }
    });
    on_map_script("SEAFOAM_ISLANDS_B4F", [this, both]{
        uint8_t& script = ram(wSeafoamIslandsB4FCurScript);
        const uint8_t normal = (uint8_t)c("SCRIPT_SEAFOAMISLANDSB4F_DEFAULT");
        if (script == normal){
            if (both("EVENT_SEAFOAM3_BOULDER1_DOWN_HOLE", "EVENT_SEAFOAM3_BOULDER2_DOWN_HOLE")){
                return;
            }
            const bool two = on(20, 17) || on(21, 17);
            if (two || on(20, 16) || on(21, 16)){
                simulate(two ? "UU" : "U");
                set_bit(wStatusFlags7, "BIT_FORCED_WARP", false);
                script = (uint8_t)c("SCRIPT_SEAFOAMISLANDSB4F_OBJECT_MOVING1");
            }
        }else if (script == c("SCRIPT_SEAFOAMISLANDSB4F_MOVE_OBJECT")){
            const bool left = on(4, 14);
            if (both("EVENT_SEAFOAM4_BOULDER1_DOWN_HOLE", "EVENT_SEAFOAM4_BOULDER2_DOWN_HOLE") || (!left && !on(5, 14))){
                script = normal;
                return;
            }
            simulate(left ? "URRRUUU" : "URRUUU");
            script = (uint8_t)c("SCRIPT_SEAFOAMISLANDSB4F_OBJECT_MOVING2");
        }else if (script == c("SCRIPT_SEAFOAMISLANDSB4F_OBJECT_MOVING2")){
            if (ram(wSimulatedJoypadStatesIndex) == 1){
                ram(wWalkBikeSurfState) = 0;            //  Thrown onto the land
            }
            if (!simulating()){
                script = normal;
            }
        }else if (!simulating()){
            unlock();
            script = normal;
        }
    });
    //  Outside again, the boulders that did not stop the currents are back.
    on_map_script("ROUTE_20", [this, both]{
        if (!event("EVENT_IN_SEAFOAM_ISLANDS")){
            return;
        }
        reset("EVENT_IN_SEAFOAM_ISLANDS");
        if (!both("EVENT_SEAFOAM3_BOULDER1_DOWN_HOLE", "EVENT_SEAFOAM3_BOULDER2_DOWN_HOLE")){
            show("TOGGLE_SEAFOAM_ISLANDS_1F_BOULDER_1");
            show("TOGGLE_SEAFOAM_ISLANDS_1F_BOULDER_2");
            for (const char* const boulder : {
                "TOGGLE_SEAFOAM_ISLANDS_B1F_BOULDER_1", "TOGGLE_SEAFOAM_ISLANDS_B1F_BOULDER_2", "TOGGLE_SEAFOAM_ISLANDS_B2F_BOULDER_1",
                "TOGGLE_SEAFOAM_ISLANDS_B2F_BOULDER_2", "TOGGLE_SEAFOAM_ISLANDS_B3F_BOULDER_3", "TOGGLE_SEAFOAM_ISLANDS_B3F_BOULDER_4"
            }){
                hide(boulder);
            }
        }
        if (!both("EVENT_SEAFOAM4_BOULDER1_DOWN_HOLE", "EVENT_SEAFOAM4_BOULDER2_DOWN_HOLE")){
            show("TOGGLE_SEAFOAM_ISLANDS_B3F_BOULDER_1");
            show("TOGGLE_SEAFOAM_ISLANDS_B3F_BOULDER_2");
            hide("TOGGLE_SEAFOAM_ISLANDS_B4F_BOULDER_1");
            hide("TOGGLE_SEAFOAM_ISLANDS_B4F_BOULDER_2");
        }
    });
}


}
}
