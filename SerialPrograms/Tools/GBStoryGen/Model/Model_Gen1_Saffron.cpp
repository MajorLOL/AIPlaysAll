/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What happens in Saffron City: the doors of Silph Co. and who holds it, the
 *  Fighting Dojo, Sabrina.
 *
 */

#include <algorithm>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


//  The doors that the CARD KEY opens are closed again whenever the map is loaded,
//  but for those whose event is set.
void Game::silph_doors(const std::vector<SilphDoor>& doors){
    if (!just_loaded()){
        return;
    }
    const int x = ram(wCardKeyDoorX);
    const int y = ram(wCardKeyDoorY);
    ram(hUnlockedSilphCoDoors) = 0;
    int number = 0;
    for (const SilphDoor& door : doors){
        number++;
        if (door.x == x && door.y == y){
            ram(hUnlockedSilphCoDoors) = (uint8_t)number;
            ram(wCardKeyDoorX) = 0;
            ram(wCardKeyDoorY) = 0;
            set(door.unlocked);
        }
    }
    for (const SilphDoor& door : doors){
        if (!event(door.unlocked)){
            replace_block(door.x, door.y, door.closed);
        }
    }
}

void Game::add_scripts_saffron(){
    on_hidden("CardKey", [this]{
        const Label maps = m_source.label("SilphCoMapList");
        bool here_too = false;
        for (int at = 0; m_source.rom(maps, at) != 0xff; at++){
            here_too |= m_source.rom(maps, at) == ram(wCurMap);
        }
        if (!here_too){
            return;
        }
        const Spot ahead = in_front();
        const int next = tile_in_map(ahead.x, ahead.y);
        const bool top = on_map("SILPH_CO_11F");
        if (next != 0x18 && next != 0x24 && !(top && next == 0x5e)){
            return;
        }
        if (!has("CARD_KEY")){
            say("_CardKeyFailText");
            return;
        }
        say([&]{
            print("_CardKeySuccessText1");
            delay(60);
            print_more("_CardKeySuccessText2");
        });
        ram(wCardKeyDoorX) = (uint8_t)(ahead.x / 2);
        ram(wCardKeyDoorY) = (uint8_t)(ahead.y / 2);
        replace_block(ahead.x / 2, ahead.y / 2, top ? 0x03 : 0x0e);
        set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
    });
    on_map_script("SILPH_CO_1F", [this]{
        if (event("EVENT_BEAT_SILPH_CO_GIOVANNI") && !event("EVENT_SILPH_CO_RECEPTIONIST_AT_DESK")){
            set("EVENT_SILPH_CO_RECEPTIONIST_AT_DESK");
            show("TOGGLE_SILPH_CO_1F_RECEPTIONIST");
        }
    });
    const auto doors = [this](const char* map, const std::vector<SilphDoor>& all){
        on_map_script(map, [this, all]{ silph_doors(all); });
    };
    doors("SILPH_CO_2F", {{2, 2, 0x54, "EVENT_SILPH_CO_2_UNLOCKED_DOOR1"}, {2, 5, 0x54, "EVENT_SILPH_CO_2_UNLOCKED_DOOR2"}});
    doors("SILPH_CO_3F", {{4, 4, 0x5f, "EVENT_SILPH_CO_3_UNLOCKED_DOOR1"}, {8, 4, 0x5f, "EVENT_SILPH_CO_3_UNLOCKED_DOOR2"}});
    doors("SILPH_CO_4F", {{2, 6, 0x54, "EVENT_SILPH_CO_4_UNLOCKED_DOOR1"}, {6, 4, 0x54, "EVENT_SILPH_CO_4_UNLOCKED_DOOR2"}});
    doors("SILPH_CO_5F", {
        {3, 2, 0x5f, "EVENT_SILPH_CO_5_UNLOCKED_DOOR1"}, {3, 6, 0x5f, "EVENT_SILPH_CO_5_UNLOCKED_DOOR2"}, {7, 5, 0x5f, "EVENT_SILPH_CO_5_UNLOCKED_DOOR3"}
    });
    doors("SILPH_CO_6F", {{2, 6, 0x5f, "EVENT_SILPH_CO_6_UNLOCKED_DOOR"}});
    doors("SILPH_CO_8F", {{3, 4, 0x5f, "EVENT_SILPH_CO_8_UNLOCKED_DOOR"}});
    doors("SILPH_CO_9F", {
        {1, 4, 0x5f, "EVENT_SILPH_CO_9_UNLOCKED_DOOR1"}, {9, 2, 0x54, "EVENT_SILPH_CO_9_UNLOCKED_DOOR2"},
        {9, 5, 0x54, "EVENT_SILPH_CO_9_UNLOCKED_DOOR3"}, {5, 6, 0x5f, "EVENT_SILPH_CO_9_UNLOCKED_DOOR4"}
    });
    doors("SILPH_CO_10F", {{5, 4, 0x54, "EVENT_SILPH_CO_10_UNLOCKED_DOOR"}});

    on_text("SilphCo2FSilphWorkerFText", [this]{
        present("EVENT_GOT_TM36", "TM_SELFDESTRUCT", "SilphCo2FSilphWorkerFPleaseTakeThisText", "_SilphCo2FSilphWorkerFReceivedTM36Text",
            "_SilphCo2FSilphWorkerFTM36NoRoomText", "_SilphCo2FSilphWorkerFTM36ExplanationText");
    });
    const auto by_giovanni = [this](const char* text, const char* before, const char* after){
        on_text(text, [this, before, after]{ print(event("EVENT_BEAT_SILPH_CO_GIOVANNI") ? after : before); });
    };
    by_giovanni("SilphCo3FSilphWorkerMText", "_SilphCo3FSilphWorkerMWhatShouldIDoText", "_SilphCo3FSilphWorkerMYouSavedUsText");
    by_giovanni("SilphCo5FSilphWorkerMText", "_SilphCo5FSilphWorkerMThatsYouRightText", "_SilphCo5FSilphWorkerMYoureOurHeroText");
    by_giovanni("SilphCo7FSilphWorkerM2Text", "_SilphCo7FSilphWorkerM2AfterTheMasterBallText", "_SilphCo7FSilphWorkerM2CancelledMasterBallText");
    by_giovanni("SilphCo7FSilphWorkerM3Text", "_SilphCo7FSilphWorkerM3ItWouldBeBadText", "_SilphCo7FSilphWorkerM3YouChasedOffTeamRocketText");
    by_giovanni("SilphCo7FSilphWorkerM4Text", "_SilphCo7FSilphWorkerM4ItsReallyDangerousHereText", "_SilphCo7FSilphWorkerM4SafeAtLastText");
    by_giovanni("SilphCo8FSilphWorkerMText", "_SilphCo8FSilphWorkerMSilphIsFinishedText", "_SilphCo8FSilphWorkerMThanksForSavingUsText");
    by_giovanni("SilphCo10FSilphWorkerFText", "_SilphCo10FSilphWorkerFImScaredText", "_SilphCo10FSilphWorkerFQuietAboutMyCryingText");
    on_text("SilphCo9FNurseText", [this]{
        if (event("EVENT_BEAT_SILPH_CO_GIOVANNI")){
            print("SilphCo9FNurseThankYouText");
            return;
        }
        print("SilphCo9FNurseYouLookTiredText");
        heal();
        note("Healed");
        delay(60);
        print("SilphCo9FNurseDontGiveUpText");
    });

    on_map_script("SILPH_CO_7F", [this]{
        silph_doors({
            {5, 3, 0x54, "EVENT_SILPH_CO_7_UNLOCKED_DOOR1"}, {10, 2, 0x54, "EVENT_SILPH_CO_7_UNLOCKED_DOOR2"}, {10, 6, 0x54, "EVENT_SILPH_CO_7_UNLOCKED_DOOR3"}
        });
        const int place = on(3, 2) ? 1 : on(3, 3) ? 2 : 0;
        if (event("EVENT_BEAT_SILPH_CO_RIVAL") || !place){
            return;
        }
        const int rival = c("SILPHCO7F_RIVAL");
        ram(wSavedCoordIndex) = (uint8_t)place;
        lock();
        set_player_facing(FACE_DOWN);
        tell("TEXT_SILPHCO7F_RIVAL");
        lock();
        person_walks(rival, place == 1 ? "UUUU" : "UUU");
        unlock();
        tell("TEXT_SILPHCO7F_RIVAL_WAITED_HERE");
        const Spot stands = person_at(rival);
        fight("OPP_RIVAL2", rival_team(7, ram(wRivalStarter) + 4), "_SilphCo7FRivalDefeatedText");
        put_person(rival, stands.x, stands.y);
        lock();
        set("EVENT_BEAT_SILPH_CO_RIVAL");
        set_player_facing(FACE_DOWN);
        face(rival, FACE_UP);
        tell("TEXT_SILPHCO7F_RIVAL_GOOD_LUCK_TO_YOU");
        lock();
        person_walks(rival, place == 1 ? "RR" : "LUURRRD");
        hide("TOGGLE_SILPH_CO_7F_RIVAL");
        unlock();
    });
    on_text("SilphCo7FSilphWorkerM1Text", [this]{
        if (bit(wStatusFlags4, "BIT_GOT_LAPRAS")){
            print(event("EVENT_BEAT_SILPH_CO_GIOVANNI") ? "_SilphCo7FSilphWorkerM1SavedText" : "_SilphCo7FSilphWorkerM1IsOurPresidentOkText");
            return;
        }
        print("_SilphCo7FSilphWorkerM1HaveThisPokemonText");
        if (give_mon("LAPRAS", 15)){
            print("_SilphCo7FSilphWorkerM1LaprasDescriptionText");
            set_bit(wStatusFlags4, "BIT_GOT_LAPRAS");
        }
    });

    const std::vector<const char*> gone = {
        "TOGGLE_SAFFRON_CITY_1", "TOGGLE_SAFFRON_CITY_2", "TOGGLE_SAFFRON_CITY_3", "TOGGLE_SAFFRON_CITY_4", "TOGGLE_SAFFRON_CITY_5",
        "TOGGLE_SAFFRON_CITY_6", "TOGGLE_SAFFRON_CITY_7", "TOGGLE_SAFFRON_CITY_E", "TOGGLE_SAFFRON_CITY_F",
        "TOGGLE_SILPH_CO_2F_2", "TOGGLE_SILPH_CO_2F_3", "TOGGLE_SILPH_CO_2F_4", "TOGGLE_SILPH_CO_2F_5", "TOGGLE_SILPH_CO_3F_1", "TOGGLE_SILPH_CO_3F_2",
        "TOGGLE_SILPH_CO_4F_1", "TOGGLE_SILPH_CO_4F_2", "TOGGLE_SILPH_CO_4F_3", "TOGGLE_SILPH_CO_5F_1", "TOGGLE_SILPH_CO_5F_2", "TOGGLE_SILPH_CO_5F_3",
        "TOGGLE_SILPH_CO_5F_4", "TOGGLE_SILPH_CO_6F_1", "TOGGLE_SILPH_CO_6F_2", "TOGGLE_SILPH_CO_6F_3", "TOGGLE_SILPH_CO_7F_1", "TOGGLE_SILPH_CO_7F_2",
        "TOGGLE_SILPH_CO_7F_3", "TOGGLE_SILPH_CO_7F_4", "TOGGLE_SILPH_CO_8F_1", "TOGGLE_SILPH_CO_8F_2", "TOGGLE_SILPH_CO_8F_3", "TOGGLE_SILPH_CO_9F_1",
        "TOGGLE_SILPH_CO_9F_2", "TOGGLE_SILPH_CO_9F_3", "TOGGLE_SILPH_CO_10F_1", "TOGGLE_SILPH_CO_10F_2", "TOGGLE_SILPH_CO_11F_1"
    };
    on_map_script("SILPH_CO_11F", [this, gone]{
        silph_doors({{3, 6, 0x20, "EVENT_SILPH_CO_11_UNLOCKED_DOOR"}});
        if (yellow() && !event("EVENT_BEAT_SILPH_CO_11F_JESSIE_JAMES") && ram(wYCoord) == 3 && ram(wXCoord) < 4){
            const bool right = ram(wXCoord) == 3;
            jessie_and_james(Pair{
                "SILPHCO11F_JESSIE", "SILPHCO11F_JAMES", "TOGGLE_SILPH_CO_11F_JESSIE", "TOGGLE_SILPH_CO_11F_JAMES",
                right ? "UUUU" : "UUUUU", right ? "UUUUU" : "UUUU", 0x2d,
                "_SilphCoJessieJamesText1", "_SilphCoJessieJamesText2", "_SilphCoJessieJamesText3", "_SilphCoJessieJamesText4",
                "EVENT_BEAT_SILPH_CO_11F_JESSIE_JAMES"
            }, "");
            return;
        }
        if (event("EVENT_BEAT_SILPH_CO_GIOVANNI")){
            no_trainers();
            return;
        }
        const int place = on(6, 13) ? 1 : on(7, 12) ? 2 : 0;
        if (!place){
            return;
        }
        const int boss = c("SILPHCO11F_GIOVANNI");
        ram(wSavedCoordIndex) = (uint8_t)place;
        lock();
        tell("TEXT_SILPHCO11F_GIOVANNI");
        lock();
        person_walks(boss, "DDD");
        const auto look = [&]{
            set_player_facing(place == 1 ? FACE_UP : FACE_LEFT);
            face(boss, place == 1 ? FACE_DOWN : FACE_RIGHT);
        };
        look();
        unlock();
        const Spot stands = person_at(boss);
        fight_person(boss, "_SilphCo11FGiovanniILostAgainText");
        put_person(boss, stands.x, stands.y);
        look();
        lock();
        tell("TEXT_SILPHCO11F_GIOVANNI_YOU_RUINED_OUR_PLANS");
        lock();
        delay(30);
        for (const char* const one : gone){
            hide(one);
        }
        if (!yellow()){
            hide("TOGGLE_SILPH_CO_11F_2");
            hide("TOGGLE_SILPH_CO_11F_3");
        }
        for (const char* const one : {
            "TOGGLE_SAFFRON_CITY_8", "TOGGLE_SAFFRON_CITY_9", "TOGGLE_SAFFRON_CITY_A", "TOGGLE_SAFFRON_CITY_B", "TOGGLE_SAFFRON_CITY_C", "TOGGLE_SAFFRON_CITY_D"
        }){
            show(one);
        }
        delay(30);
        set("EVENT_BEAT_SILPH_CO_GIOVANNI");
        unlock();
    });
    on_text("SilphCo11FSilphPresidentText", [this]{
        present("EVENT_GOT_MASTER_BALL", "MASTER_BALL", "_SilphCo11FSilphPresidentText", "_SilphCo11FSilphPresidentReceivedMasterBallText",
            "_SilphCo11FSilphPresidentNoRoomText", "_SilphCo11FSilphPresidentMasterBallDescriptionText");
    });

    on_text("SaffronGymSabrinaText", [this]{
        leader(Leader{
            "OPP_SABRINA", 1, 5, "EVENT_BEAT_SABRINA", "EVENT_GOT_TM46", "TM_PSYWAVE", "_SaffronGymSabrinaText",
            "_SaffronGymSabrinaReceivedMarshBadgeText", "_SaffronGymSabrinaMarshBadgeInfoText", "_SaffronGymSabrinaReceivedTM46Text",
            "_SaffronGymSabrinaTM46NoRoomText", "_SaffronGymSabrinaPostBattleAdviceText"
        }, [this]{
            for (int number = c("EVENT_BEAT_SAFFRON_GYM_TRAINER_0"); number <= c("EVENT_BEAT_SAFFRON_GYM_TRAINER_6"); number++){
                change_event(number, true);
            }
        });
    });

    on_map_script("FIGHTING_DOJO", [this]{
        if (event("EVENT_DEFEATED_FIGHTING_DOJO")){
            no_trainers();
            return;
        }
        if (event("EVENT_BEAT_KARATE_MASTER") || !on(4, 3)){
            return;
        }
        //  (The four before him look out for the player first.)
        trainers("FightingDojoTrainerHeaders");
        no_trainers();
        if (event("EVENT_BEAT_KARATE_MASTER") || !on(4, 3) || controlled()){
            return;
        }
        set_player_facing(FACE_RIGHT);
        face(c("FIGHTINGDOJO_KARATE_MASTER"), FACE_LEFT);
        tell("TEXT_FIGHTINGDOJO_KARATE_MASTER");
    });
    on_text("FightingDojoKarateMasterText", [this]{
        if (event("EVENT_DEFEATED_FIGHTING_DOJO")){
            print("_FightingDojoKarateMasterStayAndTrainWithUsText");
            return;
        }
        if (event("EVENT_BEAT_KARATE_MASTER")){
            print("_FightingDojoKarateMasterIWillGiveYouAPokemonText");
            return;
        }
        print("_FightingDojoKarateMasterText");
        then([this]{
            fight_person(c("FIGHTINGDOJO_KARATE_MASTER"), "_FightingDojoKarateMasterDefeatedText");
            lock();
            for (int number = c("EVENT_BEAT_KARATE_MASTER"); number <= c("EVENT_BEAT_FIGHTING_DOJO_TRAINER_3"); number++){
                change_event(number, true);
            }
            tell("TEXT_FIGHTINGDOJO_KARATE_MASTER_I_WILL_GIVE_YOU_A_POKEMON");
            unlock();
        });
    });
    const auto ball = [this](const char* text, const char* species, const char* asks, const char* got, const char* there){
        on_text(text, [this, species, asks, got, there]{
            if (event("EVENT_GOT_HITMONLEE") || event("EVENT_GOT_HITMONCHAN")){
                print("_FightingDojoBetterNotGetGreedyText");
                return;
            }
            dex_page(c(species));
            print(asks);
            if (yes() && give_mon(species, 30)){
                hide(there);
                set(got);
                set("EVENT_DEFEATED_FIGHTING_DOJO");
            }
        });
    };
    ball("FightingDojoHitmonleePokeBallText", "HITMONLEE", "_FightingDojoHitmonleePokeBallText", "EVENT_GOT_HITMONLEE", "TOGGLE_FIGHTING_DOJO_GIFT_1");
    ball("FightingDojoHitmonchanPokeBallText", "HITMONCHAN", "_FightingDojoHitmonchanPokeBallText", "EVENT_GOT_HITMONCHAN", "TOGGLE_FIGHTING_DOJO_GIFT_2");

    on_text("CopycatsHouse2FCopycatText", [this]{
        if (event("EVENT_GOT_TM31")){
            print("_CopycatsHouse2FCopycatTM31Explanation2Text");
            return;
        }
        m_no_wait = true;
        print("_CopycatsHouse2FCopycatDoYouLikePokemonText");
        if (!has("POKE_DOLL")){
            wait_for_button();
            return;
        }
        print("_CopycatsHouse2FCopycatTM31PreReceiveText");
        if (!give("TM_MIMIC")){
            print("_CopycatsHouse2FCopycatTM31NoRoomText");
            wait_for_button();
            return;
        }
        print("_CopycatsHouse2FCopycatReceivedTM31Text");
        print("_CopycatsHouse2FCopycatTM31Explanation1Text");
        wait_for_button();
        take("POKE_DOLL");
        set("EVENT_GOT_TM31");
    });
    on_text("MrPsychicsHouseMrPsychicText", [this]{
        present("EVENT_GOT_TM29", "TM_PSYCHIC_M", "_MrPsychicsHouseMrPsychicYouWantedThisText", "_MrPsychicsHouseMrPsychicReceivedTM29Text",
            "_MrPsychicsHouseMrPsychicTM29NoRoomText", "_MrPsychicsHouseMrPsychicTM29ExplanationText");
    });
}


}
}
