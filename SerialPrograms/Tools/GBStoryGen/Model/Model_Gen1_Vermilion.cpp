/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What happens on the maps from Vermilion City to Lavender Town: the ship and
 *  its captain, Lt. Surge, the guards of Saffron City, the rockets under the
 *  Game Corner, Erika, the Pokemon Tower, the flute and who sleeps on the road.
 *
 */

#include <algorithm>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


// ---------------------------------------------------------------------------
//  Vermilion City and the S.S. Anne
// ---------------------------------------------------------------------------

void Game::add_scripts_vermilion(){
    on_map_script("VERMILION_CITY", [this]{
        uint8_t& script = ram(wVermilionCityCurScript);
        if (just_loaded_again() && event("EVENT_SS_ANNE_LEFT") && !event("EVENT_WALKED_PAST_GUARD_AFTER_SS_ANNE_LEFT")){
            set("EVENT_WALKED_PAST_GUARD_AFTER_SS_ANNE_LEFT");
            script = (uint8_t)c("SCRIPT_VERMILIONCITY_PLAYER_EXIT_SHIP");
        }
        if (just_loaded()){
            ram(wFirstLockTrashCanIndex) = (uint8_t)(random() & 0x0e);
        }
        if (yellow() && event("EVENT_GOT_BIKE_VOUCHER")){
            set("EVENT_LEFT_FANCLUB_AFTER_BIKE_VOUCHER");
        }
        if (script == c("SCRIPT_VERMILIONCITY_PLAYER_EXIT_SHIP")){
            player_walks("UU");
            unlock();
            script = 0;
            return;
        }
        if (script == c("SCRIPT_VERMILIONCITY_PLAYER_ALLOWED_TO_PASS")){
            if (!on(18, 30)){
                script = 0;
            }
            return;
        }
        if (facing() != FACE_DOWN || !on(18, 30)){
            return;
        }
        tell("TEXT_VERMILIONCITY_SAILOR1");
        if (event("EVENT_SS_ANNE_LEFT") || !has("S_S_TICKET")){
            player_walks("U");
            delay(10);
        }
    });
    on_text("VermilionCityGambler1Text", [this]{
        print(event("EVENT_SS_ANNE_LEFT") ? "_VermilionCityGambler1SSAnneDepartedText" : "_VermilionCityGambler1DidYouSeeText");
    });
    on_text("VermilionCitySailor1Text", [this]{
        if (event("EVENT_SS_ANNE_LEFT")){
            print("_VermilionCitySailor1ShipSetSailText");
            return;
        }
        if (facing() == FACE_RIGHT || on(19, 29) || on(19, 31)){
            print("_VermilionCitySailor1WelcomeToSSAnneText");
            return;
        }
        print("_VermilionCitySailor1DoYouHaveATicketText");
        if (!has("S_S_TICKET")){
            print("_VermilionCitySailor1YouNeedATicketText");
            return;
        }
        print("_VermilionCitySailor1FlashedTicketText");
        ram(wVermilionCityCurScript) = (uint8_t)c("SCRIPT_VERMILIONCITY_PLAYER_ALLOWED_TO_PASS");
    });
    if (yellow()){
        on_text("VermilionCityOfficerJennyText", [this]{
            if (event("EVENT_GOT_SQUIRTLE_FROM_OFFICER_JENNY")){
                print("_OfficerJennyText5");
                return;
            }
            if (!bit(wBeatGymFlags, "BIT_THUNDERBADGE")){
                print("_OfficerJennyText1");
                return;
            }
            print("_OfficerJennyText2");
            if (!yes()){
                print("_OfficerJennyText4");
                return;
            }
            m_no_wait = true;
            if (give_mon("SQUIRTLE", 10)){
                print("_OfficerJennyText3");
                set("EVENT_GOT_SQUIRTLE_FROM_OFFICER_JENNY");
            }
        });
    }

    on_map_script("VERMILION_DOCK", [this]{
        if (event("EVENT_STARTED_WALKING_OUT_OF_DOCK")){
            if (!event("EVENT_WALKED_OUT_OF_DOCK") && !simulating()){
                ram(wJoyIgnore) = 0;
                set("EVENT_WALKED_OUT_OF_DOCK");
            }
            return;
        }
        if (!event("EVENT_GOT_HM01") || ram(wDestinationWarpID) != 1){
            return;
        }
        if (event("EVENT_SS_ANNE_LEFT")){
            set("EVENT_STARTED_WALKING_OUT_OF_DOCK");
            simulate("UUU");
            ram(wJoyIgnore) = 0xff;
            return;
        }
        //  The ship leaves; the way into it goes with it.
        set("EVENT_SS_ANNE_LEFT");
        note("The ship leaves");
        ram(wJoyIgnore) = 0xff;
        delay(120);
        delay(8 * 16 * 8);
        for (int block = 5; block <= 8; block++){
            replace_block(block, 2, 0x0d);
        }
        delay(120);
        ram(wNumberOfWarps)--;
    });

    on_map_script("SS_ANNE_2F", [this]{
        uint8_t& script = ram(wSSAnne2FCurScript);
        const int place = on(36, 8) ? 1 : on(37, 8) ? 2 : 0;
        if (script == c("SCRIPT_SSANNE2F_NOOP") || !place){
            return;
        }
        const int rival = c("SSANNE2F_RIVAL");
        show("TOGGLE_SS_ANNE_2F_RIVAL");
        lock();
        person_walks(rival, place == 2 ? "DDDD" : "DDD");
        unlock();
        const auto look = [&]{
            face(rival, place == 2 ? FACE_RIGHT : FACE_DOWN);
            set_player_facing(place == 2 ? FACE_LEFT : FACE_UP);
        };
        look();
        const Spot stands = person_at(rival);
        tell("TEXT_SSANNE2F_RIVAL");
        fight("OPP_RIVAL2", rival_team(1, 1), "_SSAnne2FRivalDefeatedText");
        put_person(rival, stands.x, stands.y);
        look();
        lock();
        tell("TEXT_SSANNE2F_RIVAL_CUT_MASTER");
        lock();
        person_walks(rival, place == 2 ? "DDDD" : "RDDDDD");
        hide("TOGGLE_SS_ANNE_2F_RIVAL");
        unlock();
        script = (uint8_t)c("SCRIPT_SSANNE2F_NOOP");
    });
    on_text("SSAnneCaptainsRoomCaptainText", [this]{
        if (event("EVENT_GOT_HM01")){
            print("_SSAnneCaptainsRoomCaptainNotSickAnymoreText");
            return;
        }
        print("_SSAnneCaptainsRoomRubCaptainsBackText");
        delay(140);
        set("EVENT_RUBBED_CAPTAINS_BACK");
        print("_SSAnneCaptainsRoomCaptainIFeelMuchBetterText");
        if (!give("HM_CUT")){
            print("_SSAnneCaptainsRoomCaptainHM01NoRoomText");
            return;
        }
        print("_SSAnneCaptainsRoomCaptainReceivedHM01Text");
        set("EVENT_GOT_HM01");
    });

    on_map_script("VERMILION_GYM", [this]{
        just_loaded();
        if (just_loaded_again()){
            replace_block(2, 2, event("EVENT_2ND_LOCK_OPENED") ? 0x05 : 0x24);
        }
    });
    //  15 cans, three below each other. Two that stand together have a switch.
    on_hidden("GymTrashScript", [this]{
        const int can = ram(wHiddenEventFunctionArgument);
        ram(wGymTrashCanIndex) = (uint8_t)can;
        if (event("EVENT_2ND_LOCK_OPENED")){
            say("_VermilionGymTrashText");
            return;
        }
        if (!event("EVENT_1ST_LOCK_OPENED")){
            if (can != ram(wFirstLockTrashCanIndex)){
                say("_VermilionGymTrashText");
                return;
            }
            set("EVENT_1ST_LOCK_OPENED");
            std::vector<int> next;
            if (can >= 3){
                next.push_back(can - 3);
            }
            if (can % 3 != 0){
                next.push_back(can - 1);
            }
            if (can % 3 != 2){
                next.push_back(can + 1);
            }
            if (can < 12){
                next.push_back(can + 3);
            }
            if (yellow()){
                //  Two of them there.
                const size_t one = random() % next.size();
                ram(wSecondLockTrashCanIndex) = (uint8_t)next[one];
                ram(wSecondLockTrashCanIndex + 1) = (uint8_t)next[(one + 1) % next.size()];
            }else{
                //  (The game takes the bits of the number of neighbors, and the
                //  first can when none is left.)
                const int one = (random() >> 4 | random() << 4) & (int)next.size();
                ram(wSecondLockTrashCanIndex) = (uint8_t)(one ? next[(size_t)one - 1] : 0);
            }
            say("_VermilionGymTrashSuccessText1");
            return;
        }
        if (can == ram(wSecondLockTrashCanIndex) || (yellow() && can == ram(wSecondLockTrashCanIndex + 1))){
            set("EVENT_2ND_LOCK_OPENED");
            set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_2");
            say("_VermilionGymTrashSuccessText3");
            return;
        }
        reset("EVENT_1ST_LOCK_OPENED");
        ram(wFirstLockTrashCanIndex) = (uint8_t)(random() & 0x0e);
        say("_VermilionGymTrashFailText");
    });
    on_text("VermilionGymLTSurgeText", [this]{
        leader(Leader{
            "OPP_LT_SURGE", 1, 2, "EVENT_BEAT_LT_SURGE", "EVENT_GOT_TM24", "TM_THUNDERBOLT", "_VermilionGymLTSurgePreBattleText",
            "_VermilionGymLTSurgeReceivedThunderBadgeText", "_VermilionGymLTSurgeThunderBadgeInfoText",
            "_VermilionGymLTSurgeReceivedTM24Text", "_VermilionGymLTSurgeTM24NoRoomText", "_VermilionGymLTSurgePostBattleAdviceText"
        }, [this]{
            set("EVENT_BEAT_VERMILION_GYM_TRAINER_0");
            set("EVENT_BEAT_VERMILION_GYM_TRAINER_1");
            set("EVENT_BEAT_VERMILION_GYM_TRAINER_2");
        });
    });
    on_text("VermilionGymGymGuideText", [this]{
        guide(2, [this]{ print("_VermilionGymGymGuideChampInMakingText"); }, "_VermilionGymGymGuideBeatLTSurgeText");
    });

    on_text("VermilionOldRodHouseFishingGuruText", [this]{
        if (bit(wStatusFlags1, "BIT_GOT_OLD_ROD")){
            print("_VermilionOldRodHouseFishingGuruHowAreTheFishBitingText");
            return;
        }
        print("_VermilionOldRodHouseFishingGuruDoYouLikeToFishText");
        if (!yes()){
            print("_VermilionOldRodHouseFishingGuruThatsSoDisappointingText");
        }else if (!give("OLD_ROD")){
            print("_VermilionOldRodHouseFishingGuruNoRoomText");
        }else{
            set_bit(wStatusFlags1, "BIT_GOT_OLD_ROD");
            print("_VermilionOldRodHouseFishingGuruTakeThisText");
        }
    });
    on_text("PokemonFanClubChairmanText", [this]{
        const bool has_it = event("EVENT_GOT_BIKE_VOUCHER") || (!yellow() && (has("BICYCLE") || has("BIKE_VOUCHER")));
        if (has_it){
            print("_PokemonFanClubChairFinalText");
            return;
        }
        print("_PokemonFanClubChairmanIntroText");
        if (!yes()){
            print("_PokemonFanClubNoStoryText");
            return;
        }
        print("_PokemonFanClubChairmanStoryText");
        if (!give("BIKE_VOUCHER")){
            print("_PokemonFanClubBagFullText");
            return;
        }
        print("_PokemonFanClubReceivedBikeVoucherText");
        set("EVENT_GOT_BIKE_VOUCHER");
    });
    on_text("Route11Gate2FOaksAideText", [this]{
        aide("EVENT_GOT_ITEMFINDER", 30, "ITEMFINDER", "_Route11Gate2FOaksAideItemfinderDescriptionText");
    });
    on_text("Route15Gate2FOaksAideText", [this]{ aide("EVENT_GOT_EXP_ALL", 50, "EXP_ALL", "_Route15Gate2FOaksAideExpAllText"); });

    //  The four guards around Saffron City: nobody passes without a drink.
    const auto drinks = [this]{
        const Label list = m_source.label("GuardDrinksList");
        for (int at = 0; m_source.rom(list, at); at++){
            if (count_of(m_source.rom(list, at)) > 0){
                take(m_source.rom(list, at));
                return true;
            }
        }
        return false;
    };
    const auto gate = [this, drinks](const char* map, Spot one, Spot other, int looks, const char* back, const char* thirsty, const char* thanks){
        const std::string way(back);
        on_map_script(map, [this, drinks, one, other, looks, way, thirsty, thanks]{
            if (bit(wStatusFlags1, "BIT_GAVE_SAFFRON_GUARDS_DRINK") || !(on(one.x, one.y) || on(other.x, other.y))){
                return;
            }
            set_player_facing(looks);
            if (drinks()){
                set_bit(wStatusFlags1, "BIT_GAVE_SAFFRON_GUARDS_DRINK");
                tell(thanks);
            }else{
                tell(thirsty);
                player_walks(way);
            }
        });
    };
    gate("ROUTE_5_GATE", Spot{3, 3}, Spot{4, 3}, FACE_LEFT, "U", "TEXT_ROUTE5GATE_GUARD_GEE_IM_THIRSTY", "TEXT_ROUTE5GATE_GUARD_GIVE_DRINK");
    gate("ROUTE_6_GATE", Spot{3, 2}, Spot{4, 2}, FACE_RIGHT, "D", "TEXT_ROUTE6GATE_GUARD_GEE_IM_THIRSTY", "TEXT_ROUTE6GATE_GUARD_GIVE_DRINK");
    gate("ROUTE_7_GATE", Spot{3, 3}, Spot{3, 4}, FACE_UP, "L", "TEXT_ROUTE7GATE_GUARD_GEE_IM_THIRSTY", "TEXT_ROUTE7GATE_GUARD_GIVE_DRINK");
    gate("ROUTE_8_GATE", Spot{2, 3}, Spot{2, 4}, yellow() ? FACE_UP : FACE_LEFT, "R",
        "TEXT_ROUTE8GATE_GUARD_GEE_IM_THIRSTY", "TEXT_ROUTE8GATE_GUARD_GIVE_DRINK");
    on_text("SaffronGateGuardText", [this, drinks]{
        if (bit(wStatusFlags1, "BIT_GAVE_SAFFRON_GUARDS_DRINK")){
            print("_SaffronGateGuardThanksForTheDrinkText");
        }else if (drinks()){
            print("_SaffronGateGuardImParchedText");
            print_more("_SaffronGateGuardYouCanGoOnThroughText");
            set_bit(wStatusFlags1, "BIT_GAVE_SAFFRON_GUARDS_DRINK");
        }else{
            print("_SaffronGateGuardGeeImThirstyText");
        }
    });
}


// ---------------------------------------------------------------------------
//  Celadon City and what is under it
// ---------------------------------------------------------------------------

//  A plate that turns the player around: he slides until the list ends.
void Game::spinners(const char* table){
    if (bit(wMovementFlags, "BIT_SPINNING")){
        if (!simulating()){
            ram(wJoyIgnore) = 0;
            set_bit(wMovementFlags, "BIT_SPINNING", false);
        }
        no_trainers();
        return;
    }
    const Label list = m_source.label(table);
    for (int at = 0; m_source.rom(list, at) != 0xff; at += 4){
        if (m_source.rom(list, at) != ram(wYCoord) || m_source.rom(list, at + 1) != ram(wXCoord)){
            continue;
        }
        //  The last line of the way is walked first.
        std::string way;
        for (int step = m_source.rom16(list, at + 2); m_source.rom(list.bank, step) != 0xff; step += 2){
            const int key = m_source.rom(list.bank, step);
            const char one = key == KEY_DOWN ? 'D' : key == KEY_UP ? 'U' : key == KEY_LEFT ? 'L' : 'R';
            way = std::string((size_t)m_source.rom(list.bank, step + 1), one) + way;
        }
        set_bit(wMovementFlags, "BIT_SPINNING");
        simulate(way);
        ram(wJoyIgnore) = 0xff;
        no_trainers();
        return;
    }
}

void Game::add_scripts_celadon(){
    on_text("CeladonCityGramps3Text", [this]{
        present("EVENT_GOT_TM41", "TM_SOFTBOILED", "_CeladonCityGramps3Text", "_CeladonCityGramps3ReceivedTM41Text",
            "_CeladonCityGramps3TM41NoRoomText", "_CeladonCityGramps3TM41ExplanationText");
    });
    on_text("CeladonGymErikaText", [this]{
        leader(Leader{
            "OPP_ERIKA", 1, 3, "EVENT_BEAT_ERIKA", "EVENT_GOT_TM21", "TM_MEGA_DRAIN", "_CeladonGymErikaPreBattleText",
            "_CeladonGymErikaReceivedRainbowBadgeText", "_CeladonGymRainbowBadgeInfoText", "_CeladonGymReceivedTM21Text", "_CeladonGymTM21NoRoomText",
            "_CeladonGymErikaPostBattleAdviceText"
        }, [this]{
            for (int number = c("EVENT_BEAT_CELADON_GYM_TRAINER_0"); number <= c("EVENT_BEAT_CELADON_GYM_TRAINER_6"); number++){
                change_event(number, true);
            }
        });
    });
    on_text("CeladonMansionRoofHouseEeveePokeballText", [this]{
        if (give_mon("EEVEE", 25)){
            hide("TOGGLE_CELADON_MANSION_EEVEE_GIFT");
        }
    });
    on_text("CeladonMart3FClerkText", [this]{
        present("EVENT_GOT_TM18", "TM_COUNTER", "_CeladonMart3FClerkTM18PreReceiveText", "_CeladonMart3FClerkReceivedTM18Text",
            "_CeladonMart3FClerkTM18NoRoomText", "_CeladonMart3FClerkTM18ExplanationText");
    });
    on_text("CeladonMartRoofLittleGirlText", [this]{
        std::vector<int> drinks;
        for (const char* const drink : {"FRESH_WATER", "SODA_POP", "LEMONADE"}){
            if (has(drink)){
                drinks.push_back(c(drink));
            }
        }
        if (drinks.empty()){
            print("_CeladonMartRoofLittleGirlImThirstyText");
            return;
        }
        m_no_wait = true;
        print("_CeladonMartRoofLittleGirlGiveHerADrinkText");
        if (!yes()){
            return;
        }
        print("_CeladonMartRoofLittleGirlGiveHerWhichDrinkText");
        const int count = (int)drinks.size();
        frame_box(0, 0, 13, count * 2 + 1);
        for (int c0 = 0; c0 < count; c0++){
            write(2, 2 + c0 * 2, item_name(drinks[(size_t)c0]));
        }
        menu_at(1, 2, count - 1, 0, KEY_A | KEY_B);
        if (menu() & KEY_B){
            return;
        }
        const int drink = drinks[ram(wCurrentMenuItem)];
        const bool water = drink == c("FRESH_WATER");
        const bool soda = drink == c("SODA_POP");
        const char* const got = water ? "EVENT_GOT_TM13" : soda ? "EVENT_GOT_TM48" : "EVENT_GOT_TM49";
        if (event(got)){
            print("_CeladonMartRoofLittleGirlImNotThirstyText");
            wait_for_button();
            return;
        }
        print(water ? "_CeladonMartRoofLittleGirlYayFreshWaterText" : soda ? "_CeladonMartRoofLittleGirlYaySodaPopText" : "_CeladonMartRoofLittleGirlYayLemonadeText");
        wait_for_button();
        take(drink);
        if (!give(water ? "TM_ICE_BEAM" : soda ? "TM_ROCK_SLIDE" : "TM_TRI_ATTACK")){
            print("_CeladonMartRoofLittleGirlNoRoomText");
            wait_for_button();
            return;
        }
        print(water ? "_CeladonMartRoofLittleGirlReceivedTM13Text" : soda ? "_CeladonMartRoofLittleGirlReceivedTM48Text" : "_CeladonMartRoofLittleGirlReceivedTM49Text");
        wait_for_button();
        set(got);
    });

    //  The three elevators: the doors lead back until a floor is chosen.
    const auto elevator = [this](const char* map){
        on_map_script(map, [this]{
            if (just_loaded()){
                for (int warp = 0; warp < 2; warp++){
                    ram(wWarpEntries + warp * 4 + 2) = ram(wWarpedFromWhichWarp);
                    ram(wWarpEntries + warp * 4 + 3) = ram(wWarpedFromWhichMap);
                }
            }
            if (bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_USED_ELEVATOR")){
                set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_USED_ELEVATOR", false);
                //  It shakes.
                delay(3 + 100 * 2 + 30);
            }
        });
    };
    elevator("CELADON_MART_ELEVATOR");
    elevator("ROCKET_HIDEOUT_ELEVATOR");
    elevator("SILPH_CO_ELEVATOR");
    on_text("CeladonMartElevatorText", [this]{
        m_no_wait = true;
        elevator_list({"FLOOR_1F", "FLOOR_2F", "FLOOR_3F", "FLOOR_4F", "FLOOR_5F"}, "CeladonMartElevatorWarpMaps");
    });
    on_text("RocketHideoutElevatorText", [this]{
        m_no_wait = true;
        if (!has("LIFT_KEY")){
            print("_RocketHideoutElevatorAppearsToNeedKeyText");
            wait_for_button();
            return;
        }
        elevator_list({"FLOOR_B1F", "FLOOR_B2F", "FLOOR_B4F"}, "RocketHideoutElevatorWarpMaps");
    });
    on_text("SilphCoElevatorElevatorText", [this]{
        m_no_wait = true;
        elevator_list({
            "FLOOR_1F", "FLOOR_2F", "FLOOR_3F", "FLOOR_4F", "FLOOR_5F", "FLOOR_6F", "FLOOR_7F", "FLOOR_8F", "FLOOR_9F", "FLOOR_10F", "FLOOR_11F"
        }, "SilphCoElevatorWarpMaps");
    });

    on_map_script("GAME_CORNER", [this]{
        just_loaded_again();
        if (just_loaded() && !event("EVENT_FOUND_ROCKET_HIDEOUT")){
            replace_block(8, 2, 0x2a);
        }
    });
    on_text("GameCornerRocketText", [this]{
        print("_GameCornerRocketImGuardingThisPosterText");
        then([this]{
            const int rocket = c("GAMECORNER_ROCKET");
            fight_person(rocket, "_GameCornerRocketBattleEndText");
            lock();
            tell("TEXT_GAMECORNER_ROCKET_AFTER_BATTLE");
            lock();
            const bool direct = ram(wYCoord) == 6 || ram(wXCoord) == 8;
            person_walks(rocket, direct ? "RRRRR" : "DRRURRRR");
            unlock();
            hide("TOGGLE_GAME_CORNER_ROCKET");
        });
    });
    on_text("GameCornerPosterText", [this]{
        m_no_wait = true;
        print("_GameCornerPosterSwitchBehindPosterText");
        delay(60);
        set("EVENT_FOUND_ROCKET_HIDEOUT");
        replace_block(8, 2, 0x43);
    });

    on_map_script("ROCKET_HIDEOUT_B1F", [this]{
        if (!just_loaded()){
            return;
        }
        if (event("EVENT_BEAT_ROCKET_HIDEOUT_1_TRAINER_4")){
            set("EVENT_ENTERED_ROCKET_HIDEOUT");
        }
        replace_block(12, 8, event("EVENT_ENTERED_ROCKET_HIDEOUT") ? 0x0e : 0x54);
    });
    on_map_script("ROCKET_HIDEOUT_B2F", [this]{ spinners("RocketHideout2ArrowTilePlayerMovement"); });
    on_map_script("ROCKET_HIDEOUT_B3F", [this]{ spinners("RocketHideout3ArrowTilePlayerMovement"); });
    on_map_script("ROCKET_HIDEOUT_B4F", [this]{
        if (yellow()){
            if (!event("EVENT_BEAT_ROCKET_HIDEOUT_4_JESSIE_JAMES") && (on(24, 14) || on(25, 14))){
                const bool left = on(25, 14);
                jessie_and_james(Pair{
                    "ROCKETHIDEOUTB4F_JESSIE", "ROCKETHIDEOUTB4F_JAMES", "TOGGLE_ROCKET_HIDEOUT_B4F_JESSIE", "TOGGLE_ROCKET_HIDEOUT_B4F_JAMES",
                    left ? "DDDD" : "DDD", left ? "DDD" : "DDDD", 0x2b,
                    "_RocketHideoutJessieJamesText1", "_RocketHideoutJessieJamesText2", "_RocketHideoutJessieJamesText3", "_RocketHideoutJessieJamesText4",
                    "EVENT_BEAT_ROCKET_HIDEOUT_4_JESSIE_JAMES"
                }, "");
            }
            return;
        }
        if (just_loaded()){
            if (event("EVENT_BEAT_ROCKET_HIDEOUT_4_TRAINER_0") && event("EVENT_BEAT_ROCKET_HIDEOUT_4_TRAINER_1")){
                set("EVENT_ROCKET_HIDEOUT_4_DOOR_UNLOCKED");
            }
            replace_block(12, 5, event("EVENT_ROCKET_HIDEOUT_4_DOOR_UNLOCKED") ? 0x0e : 0x2d);
        }
    });
    if (!yellow()){
        on_text("RocketHideoutB4FRocket3AfterBattleText", [this]{
            print("_RocketHideoutB4FRocket3AfterBattleText");
            if (!event("EVENT_ROCKET_DROPPED_LIFT_KEY")){
                set("EVENT_ROCKET_DROPPED_LIFT_KEY");
                show("TOGGLE_ROCKET_HIDEOUT_B4F_ITEM_5");
            }
        });
    }else{
        //  There he drops it as soon as he is beaten.
        on_text("RocketHideoutB4FRocketEndBattleText", [this]{
            set("EVENT_ROCKET_DROPPED_LIFT_KEY");
            show("TOGGLE_ROCKET_HIDEOUT_B4F_ITEM_5");
        });
        on_text("RocketHideoutB4FRocketAfterBattleText", [this]{ print("_RocketHideoutB4FRocketAfterBattleText"); });
    }
    //  He keeps nobody here.
    on_text("DaycareGentlemanText", [this]{ print("_DaycareGentlemanIntroText"); });
    on_text("RocketHideoutB1FRocket5EndBattleText", [this]{ set("EVENT_BEAT_ROCKET_HIDEOUT_1_TRAINER_4"); });
    on_text("RocketHideoutB4FGiovanniText", [this]{
        if (event("EVENT_BEAT_ROCKET_HIDEOUT_GIOVANNI")){
            print("_RocketHideoutB4FGiovanniHopeWeMeetAgainText");
            return;
        }
        print("_RocketHideoutB4FGiovanniImpressedYouGotHereText");
        then([this]{
            fight_person(c("ROCKETHIDEOUTB4F_GIOVANNI"), "_RocketHideoutB4FGiovanniWhatCannotBeText");
            lock();
            set("EVENT_BEAT_ROCKET_HIDEOUT_GIOVANNI");
            tell("TEXT_ROCKETHIDEOUTB4F_GIOVANNI_HOPE_WE_MEET_AGAIN");
            lock();
            delay(30);
            hide("TOGGLE_ROCKET_HIDEOUT_B4F_GIOVANNI");
            show("TOGGLE_ROCKET_HIDEOUT_B4F_ITEM_4");
            delay(30);
            set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
            unlock();
        });
    });

    on_text("Route16FlyHouseBrunetteGirlText", [this]{
        present("EVENT_GOT_HM02", "HM_FLY", "_Route16FlyHouseBrunetteGirlText", "_Route16FlyHouseBrunetteGirlReceivedHM02Text",
            "_Route16FlyHouseBrunetteGirlHM02NoRoomText", "_Route16FlyHouseBrunetteGirlHM02ExplanationText");
    });
    //  Onto the Cycling Road only with the bicycle in the bag.
    const auto cycling = [this](const char* map, int top, const char* waits, const char* explains){
        on_map_script(map, [this, top, waits, explains]{
            set_bit(wStatusFlags6, "BIT_ALWAYS_ON_BIKE", false);
            const int below = ram(wYCoord) - top;
            if (has("BICYCLE") || ram(wXCoord) != 4 || below < 0 || below > 3){
                return;
            }
            tell(waits);
            if (below){
                player_walks(std::string((size_t)below, 'U'));
            }
            tell(explains);
            player_walks("R");
        });
    };
    cycling("ROUTE_16_GATE_1F", 7, "TEXT_ROUTE16GATE1F_GUARD_WAIT_UP", "TEXT_ROUTE16GATE1F_GUARD");
    cycling("ROUTE_18_GATE_1F", 3, "TEXT_ROUTE18GATE1F_GUARD_EXCUSE_ME", "TEXT_ROUTE18GATE1F_GUARD");
    on_text("Route16Gate1FGuardText", [this]{
        print(has("BICYCLE") ? "_Route16Gate1FGuardCyclingRoadExplanationText" : "_Route16Gate1FGuardNoPedestriansAllowedText");
    });
    on_text("Route18Gate1FGuardText", [this]{
        print(has("BICYCLE") ? "_Route18Gate1FGuardCyclingRoadUphillText" : "_Route18Gate1FGuardYouNeedABicycleText");
    });
}


// ---------------------------------------------------------------------------
//  The Pokemon Tower, Mr. Fuji, and who sleeps on the road
// ---------------------------------------------------------------------------

void Game::add_scripts_lavender(){
    on_map_script("POKEMON_TOWER_2F", [this]{
        const bool on_left = on(15, 5);
        if (event("EVENT_BEAT_POKEMON_TOWER_RIVAL") || !(on_left || on(14, 6))){
            return;
        }
        const int rival = c("POKEMONTOWER2F_RIVAL");
        change_event(c("EVENT_POKEMON_TOWER_RIVAL_ON_LEFT"), on_left);
        set_player_facing(on_left ? FACE_LEFT : FACE_UP);
        face(rival, on_left ? FACE_RIGHT : FACE_DOWN);
        delay(3);
        tell("TEXT_POKEMONTOWER2F_RIVAL");
    });
    on_text("PokemonTower2FRivalText", [this]{
        if (event("EVENT_BEAT_POKEMON_TOWER_RIVAL")){
            print("_PokemonTower2FRivalHowsYourDexText");
            return;
        }
        print("_PokemonTower2FRivalWhatBringsYouHereText");
        then([this]{
            const int rival = c("POKEMONTOWER2F_RIVAL");
            fight("OPP_RIVAL2", rival_team(4, ram(wRivalStarter) + 1), "_PokemonTower2FRivalDefeatedText");
            lock();
            set("EVENT_BEAT_POKEMON_TOWER_RIVAL");
            tell("TEXT_POKEMONTOWER2F_RIVAL");
            lock();
            person_walks(rival, event("EVENT_POKEMON_TOWER_RIVAL_ON_LEFT") ? "DDRRRRDD" : "RDDRDDRR");
            hide("TOGGLE_POKEMON_TOWER_2F_RIVAL");
            unlock();
        });
    });
    on_map_script("POKEMON_TOWER_5F", [this]{
        const bool pure = ram(wXCoord) >= 10 && ram(wXCoord) <= 11 && ram(wYCoord) >= 8 && ram(wYCoord) <= 9;
        if (!pure){
            set_bit(wStatusFlags4, "BIT_NO_BATTLES", false);
            reset("EVENT_IN_PURIFIED_ZONE");
            return;
        }
        no_trainers();
        if (event("EVENT_IN_PURIFIED_ZONE")){
            return;
        }
        set("EVENT_IN_PURIFIED_ZONE");
        lock();
        set_bit(wStatusFlags4, "BIT_NO_BATTLES");
        heal();
        note("Healed");
        delay(60);
        tell("TEXT_POKEMONTOWER5F_PURIFIEDZONE");
        unlock();
    });
    on_map_script("POKEMON_TOWER_6F", [this]{
        if (event("EVENT_BEAT_GHOST_MAROWAK") || !on(10, 16)){
            return;
        }
        no_trainers();
        tell("TEXT_POKEMONTOWER6F_BEGONE");
        fight_with(c("RESTLESS_SOUL"), 30, false);
        lock();
        if (ram(wBattleResult)){
            unlock();
            player_walks("R");
            return;
        }
        set("EVENT_BEAT_GHOST_MAROWAK");
        tell("TEXT_POKEMONTOWER6F_MAROWAK_DEPARTED");
        unlock();
    });
    on_text("PokemonTower6FMarowakDepartedText", [this]{
        print("_PokemonTower6FGhostWasCubonesMotherText");
        delay(60);
        print("_PokemonTower6FSoulWasCalmedText");
    });

    if (yellow()){
        on_map_script("POKEMON_TOWER_7F", [this]{
            const bool left = on(11, 12);
            if (event("EVENT_BEAT_POKEMONTOWER_7_JESSIE_JAMES") || !(left || on(10, 12))){
                return;
            }
            jessie_and_james(Pair{
                "POKEMONTOWER7F_JESSIE", "POKEMONTOWER7F_JAMES", "TOGGLE_POKEMON_TOWER_7F_JESSIE", "TOGGLE_POKEMON_TOWER_7F_JAMES",
                left ? "DDDD" : "DDD", left ? "DDD" : "DDDD", 0x2c,
                "_PokemonTowerJessieJamesText1", "_PokemonTowerJessieJamesText2", "_PokemonTowerJessieJamesText3", "_PokemonTowerJessieJamesText4",
                "EVENT_BEAT_POKEMONTOWER_7_JESSIE_JAMES"
            }, "");
        });
    }else{
        //  Each of the three leaves when he is beaten.
        on_map_script("POKEMON_TOWER_7F", [this]{
            for (int rocket = 1; rocket <= 3; rocket++){
                const char* const beaten = rocket == 1 ? "EVENT_BEAT_POKEMONTOWER_7_TRAINER_0" :
                    rocket == 2 ? "EVENT_BEAT_POKEMONTOWER_7_TRAINER_1" : "EVENT_BEAT_POKEMONTOWER_7_TRAINER_2";
                const char* const there = rocket == 1 ? "TOGGLE_POKEMON_TOWER_7F_ROCKET_1" :
                    rocket == 2 ? "TOGGLE_POKEMON_TOWER_7F_ROCKET_2" : "TOGGLE_POKEMON_TOWER_7F_ROCKET_3";
                if (!event(beaten) || !shown(there)){
                    continue;
                }
                lock();
                display_text(rocket);
                lock();
                const Label places = m_source.label("PokemonTower7FNPCCoordMovementTable");
                for (int at = (rocket - 1) * 16, tries = 0; tries < 12; at += 4, tries++){
                    if (m_source.rom(places, at) != ram(wYCoord) || m_source.rom(places, at + 1) != ram(wXCoord)){
                        continue;
                    }
                    std::string way;
                    for (int step = m_source.rom16(places, at + 2); m_source.rom(places.bank, step) != 0xff; step++){
                        const int one = m_source.rom(places.bank, step);
                        way += one == c("NPC_MOVEMENT_DOWN") ? 'D' : one == c("NPC_MOVEMENT_UP") ? 'U' : one == c("NPC_MOVEMENT_LEFT") ? 'L' : 'R';
                    }
                    person_walks(rocket, way);
                    break;
                }
                hide(there);
                unlock();
                return;
            }
        });
    }
    on_text("PokemonTower7FMrFujiText", [this]{
        print("_PokemonTower7FMrFujiRescueText");
        set("EVENT_RESCUED_MR_FUJI");
        set("EVENT_RESCUED_MR_FUJI_2");
        show("TOGGLE_MR_FUJIS_HOUSE_MR_FUJI");
        hide("TOGGLE_SAFFRON_CITY_E");
        show("TOGGLE_SAFFRON_CITY_F");
        then([this]{
            ram(wJoyIgnore) = 0xff;
            hide("TOGGLE_POKEMON_TOWER_7F_MR_FUJI");
            set_player_facing(FACE_UP);
            warp_to("MR_FUJIS_HOUSE", 1);
            ram(wLastMap) = (uint8_t)c("LAVENDER_TOWN");
        });
    });
    on_text("MrFujisHouseSuperNerdText", [this]{
        print(event("EVENT_RESCUED_MR_FUJI") ? "_MrFujisHouseSuperNerdMrFujiHadBeenPrayingText" : "_MrFujisHouseSuperNerdMrFujiIsntHereText");
    });
    on_text("MrFujisHouseLittleGirlText", [this]{
        print(event("EVENT_RESCUED_MR_FUJI") ? "_MrFujisHouseLittleGirlPokemonAreNiceToHugText" : "_MrFujisHouseLittleGirlThisIsMrFujisHouseText");
    });
    on_text("MrFujisHouseMrFujiText", [this]{
        present("EVENT_GOT_POKE_FLUTE", "POKE_FLUTE", "_MrFujisHouseMrFujiIThinkThisMayHelpYourQuestText", "_MrFujisHouseMrFujiReceivedPokeFluteText",
            "_MrFujisHouseMrFujiPokeFluteNoRoomText", "_MrFujisHouseMrFujiHasMyFluteHelpedYouText");
    });

    //  The two that sleep: the flute sets the event, the map does the rest.
    const auto sleeper = [this](const char* map, const char* wakes, const char* beaten, const char* there, const char* woke, const char* after){
        on_map_script(map, [this, wakes, beaten, there, woke, after]{
            if (event(beaten) || !event(wakes)){
                return;
            }
            reset(wakes);
            tell(woke);
            hide(there);
            fight_with(c("SNORLAX"), 30, false);
            if (ram(wBattleResult) != 2){
                tell(after);
            }
            set(beaten);
        });
    };
    sleeper("ROUTE_12", "EVENT_FIGHT_ROUTE12_SNORLAX", "EVENT_BEAT_ROUTE12_SNORLAX", "TOGGLE_ROUTE_12_SNORLAX",
        "TEXT_ROUTE12_SNORLAX_WOKE_UP", "TEXT_ROUTE12_SNORLAX_CALMED_DOWN");
    sleeper("ROUTE_16", "EVENT_FIGHT_ROUTE16_SNORLAX", "EVENT_BEAT_ROUTE16_SNORLAX", "TOGGLE_ROUTE_16_SNORLAX",
        "TEXT_ROUTE16_SNORLAX_WOKE_UP", "TEXT_ROUTE16_SNORLAX_RETURNED_TO_MOUNTAINS");
    on_text("Route12SuperRodHouseFishingGuruText", [this]{
        if (bit(wStatusFlags1, "BIT_GOT_SUPER_ROD")){
            print("_Route12SuperRodHouseFishingGuruTryFishingText");
            return;
        }
        print("_Route12SuperRodHouseFishingGuruDoYouLikeToFishText");
        if (!yes()){
            print("_Route12SuperRodHouseFishingGuruThatsDisappointingText");
        }else if (!give("SUPER_ROD")){
            print("_Route12SuperRodHouseFishingGuruNoRoomText");
        }else{
            set_bit(wStatusFlags1, "BIT_GOT_SUPER_ROD");
            print("_Route12SuperRodHouseFishingGuruReceivedSuperRodText");
        }
    });
    on_text("Route12Gate2FBrunetteGirlText", [this]{
        present("EVENT_GOT_TM39", "TM_SWIFT", "_Route12Gate2FBrunetteGirlYouCanHaveThisText", "_Route12Gate2FBrunetteGirlReceivedTM39Text",
            "_Route12Gate2FBrunetteGirlTM39NoRoomText", "_Route12Gate2FBrunetteGirlTM39ExplanationText");
    });
}


}
}
