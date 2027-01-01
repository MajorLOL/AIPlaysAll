/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What happens on Cinnabar Island: the burned mansion with its switches, the
 *  laboratory that wakes fossils, the gym with its questions.
 *
 */

#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


//  The six doors of the gym, by their events.
void Game::cinnabar_gates(){
    struct Gate{
        int x;
        int y;
        int closed;
    };
    static const Gate GATES[6] = {{9, 3, 0x54}, {6, 3, 0x54}, {6, 6, 0x54}, {3, 8, 0x5f}, {2, 6, 0x54}, {2, 3, 0x54}};
    const int first = c("EVENT_CINNABAR_GYM_GATE0_UNLOCKED");
    for (int number = 6; number >= 1; number--){
        const Gate& gate = GATES[number - 1];
        const int flag = first + number;
        const bool open = ((ram(wEventFlags + flag / 8) >> (flag % 8)) & 1) != 0;
        replace_block(gate.x, gate.y, open ? 0x0e : gate.closed);
    }
}

void Game::quiz(int gate, bool yes_is_right){
    ram(wOpponentAfterWrongAnswer) = 0;
    if (yellow()){
        ram(wCinnabarGymQuizWrongAnswer) &= 0x7f;
    }
    m_no_wait = true;
    print(yellow() && gate > 1 ? "_CinnabarGymQuizShortIntroText" : "_CinnabarGymQuizIntroText");
    static const char* const QUESTIONS[6] = {
        "_CinnabarQuizQuestionsText1", "_CinnabarQuizQuestionsText2", "_CinnabarQuizQuestionsText3",
        "_CinnabarQuizQuestionsText4", "_CinnabarQuizQuestionsText5", "_CinnabarQuizQuestionsText6"
    };
    print(QUESTIONS[gate - 1]);
    if (yes() == yes_is_right){
        set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
        print("_CinnabarGymQuizCorrectText");
        wait_for_button();
        change_event(c("EVENT_CINNABAR_GYM_GATE0_UNLOCKED") + gate, true);
        cinnabar_gates();
        note("The right answer: gate " + std::to_string(gate) + " opens");
        return;
    }
    delay(30);
    print("_CinnabarGymQuizIncorrectText");
    note("The wrong answer at gate " + std::to_string(gate));
    const int beaten = c("EVENT_BEAT_CINNABAR_GYM_TRAINER_0") + gate;
    if (!((ram(wEventFlags + beaten / 8) >> (beaten % 8)) & 1)){
        ram(wOpponentAfterWrongAnswer) = (uint8_t)(gate + 2);
        if (yellow()){
            ram(wCinnabarGymQuizWrongAnswer) |= 0x80;
        }
    }
}

//  The seven behind the doors: whoever is beaten opens his door.
void Game::cinnabar_trainer(int person){
    static const char* const BEFORE[7] = {
        "_CinnabarGymSuperNerd1BattleText", "_CinnabarGymSuperNerd2BattleText", "_CinnabarGymSuperNerd3BattleText", "_CinnabarGymSuperNerd4BattleText",
        "_CinnabarGymSuperNerd5BattleText", "_CinnabarGymSuperNerd6BattleText", "_CinnabarGymSuperNerd7BattleText"
    };
    static const char* const LOSES[7] = {
        "_CinnabarGymSuperNerd1EndBattleText", "_CinnabarGymSuperNerd2EndBattleText", "_CinnabarGymSuperNerd3EndBattleText",
        "_CinnabarGymSuperNerd4EndBattleText", "_CinnabarGymSuperNerd5EndBattleText", "_CinnabarGymSuperNerd6EndBattleText",
        "_CinnabarGymSuperNerd7EndBattleText"
    };
    static const char* const AFTER[7] = {
        "_CinnabarGymSuperNerd1AfterBattleText", "_CinnabarGymSuperNerd2AfterBattleText", "_CinnabarGymSuperNerd3AfterBattleText",
        "_CinnabarGymSuperNerd4AfterBattleText", "_CinnabarGymSuperNerd5AfterBattleText", "_CinnabarGymSuperNerd6AfterBattleText",
        "_CinnabarGymSuperNerd7AfterBattleText"
    };
    static const char* const NOT_YET[7] = {
        "", "_CinnabarGymText_1", "_CinnabarGymText_2", "_CinnabarGymText_3", "_CinnabarGymText_4", "_CinnabarGymText_5", "_CinnabarGymText_6"
    };
    const int number = person - 2;
    const auto is = [this](int flag){ return ((ram(wEventFlags + flag / 8) >> (flag % 8)) & 1) != 0; };
    const int beaten = c("EVENT_BEAT_CINNABAR_GYM_TRAINER_0") + number;
    const int gate = c("EVENT_CINNABAR_GYM_GATE0_UNLOCKED") + number;
    if (is(beaten)){
        print(AFTER[number]);
        return;
    }
    if (yellow() && number > 0 && !(ram(wCinnabarGymQuizWrongAnswer) & 0x80) && !is(gate)){
        print(NOT_YET[number]);
        return;
    }
    print(BEFORE[number]);
    then([this, person, number, beaten, gate]{
        const Spot stands = person_at(person);
        if (yellow()){
            ram(wCinnabarGymQuizWrongAnswer) &= 0x7f;
        }
        fight_person(person, LOSES[number]);
        put_person(person, stands.x, stands.y);
        change_event(beaten, true);
        change_event(gate, true);
        cinnabar_gates();
        ram(wJoyIgnore) = 0;
        ram(wOpponentAfterWrongAnswer) = 0;
    });
}

void Game::add_scripts_cinnabar(){
    on_map_script("CINNABAR_ISLAND", [this]{
        set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
        reset("EVENT_MANSION_SWITCH_ON");
        reset("EVENT_LAB_STILL_REVIVING_FOSSIL");
        if (controlled() || has("SECRET_KEY") || !on(18, 4)){
            return;
        }
        set_player_facing(FACE_UP);
        tell("TEXT_CINNABARISLAND_DOOR_IS_LOCKED");
        simulate("D");
    });

    //  The switches in the mansion turn all of its doors.
    struct Door{
        int x;
        int y;
        int off;
        int on;
    };
    const auto mansion = [this](const char* map, const std::vector<Door>& doors){
        on_map_script(map, [this, doors]{
            if (!just_loaded()){
                return;
            }
            const bool turned = event("EVENT_MANSION_SWITCH_ON");
            for (const Door& door : doors){
                replace_block(door.x, door.y, turned ? door.on : door.off);
            }
        });
    };
    mansion("POKEMON_MANSION_1F", {{12, 6, 0x0e, 0x2d}, {8, 3, 0x2d, 0x0e}, {10, 8, 0x2d, 0x0e}, {13, 13, 0x2d, 0x0e}});
    mansion("POKEMON_MANSION_2F", {{4, 2, 0x0e, 0x5f}, {9, 4, 0x54, 0x0e}, {3, 11, 0x5f, 0x0e}});
    mansion("POKEMON_MANSION_B1F", {{13, 8, 0x0e, 0x2d}, {6, 11, 0x0e, 0x5f}, {4, 3, 0x5f, 0x0e}, {8, 8, 0x54, 0x0e}});
    on_map_script("POKEMON_MANSION_3F", [this]{
        if (just_loaded()){
            const bool turned = event("EVENT_MANSION_SWITCH_ON");
            replace_block(7, 2, turned ? 0x5f : 0x0e);
            replace_block(7, 5, turned ? 0x0e : 0x5f);
        }
        //  Where the floor of the balcony is missing.
        if (falls_down("POKEMON_MANSION_1F", Spot{16, 14}, 1) || falls_down("POKEMON_MANSION_1F", Spot{17, 14}, 2) ||
            falls_down("POKEMON_MANSION_2F", Spot{19, 14}, 3)
        ){
            no_trainers();
        }
    });
    const auto lever = [this](const char* routine, const char* number, const char* text, const char* asks, const char* pressed, const char* not_pressed){
        on_hidden(routine, [this, number]{
            if (facing() == FACE_UP){
                tell(number);
            }
        });
        on_text(text, [this, asks, pressed, not_pressed]{
            print(asks);
            if (!yes()){
                print(not_pressed);
                return;
            }
            m_no_wait = true;
            set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
            print(pressed);
            wait_for_button();
            const bool was = event("EVENT_MANSION_SWITCH_ON");
            change_event(c("EVENT_MANSION_SWITCH_ON"), !was);
            note(was ? "The switch of the mansion is off" : "The switch of the mansion is on");
        });
    };
    lever("Mansion1Script_Switches", "TEXT_POKEMONMANSION1F_SWITCH", "PokemonMansion1FSwitchText",
        "_PokemonMansion1FSwitchText", "_PokemonMansion1FSwitchPressedText", "_PokemonMansion1FSwitchNotPressedText");
    lever("Mansion2Script_Switches", "TEXT_POKEMONMANSION2F_SWITCH", "PokemonMansion2FSwitchText",
        "_PokemonMansion2FSwitchText", "_PokemonMansion2FSwitchPressedText", "_PokemonMansion2FSwitchNotPressedText");
    //  (The third floor and the cellar say the same as the second one.)
    lever("Mansion3Script_Switches", "TEXT_POKEMONMANSION3F_SWITCH", "PokemonMansion2FSwitchText",
        "_PokemonMansion2FSwitchText", "_PokemonMansion2FSwitchPressedText", "_PokemonMansion2FSwitchNotPressedText");
    lever("Mansion4Script_Switches", "TEXT_POKEMONMANSIONB1F_SWITCH", "PokemonMansion2FSwitchText",
        "_PokemonMansion2FSwitchText", "_PokemonMansion2FSwitchPressedText", "_PokemonMansion2FSwitchNotPressedText");

    on_text("CinnabarLabFossilRoomScientist1Text", [this]{
        if (event("EVENT_GAVE_FOSSIL_TO_LAB")){
            if (event("EVENT_LAB_STILL_REVIVING_FOSSIL")){
                print("_CinnabarLabFossilRoomScientist1GoForAWalkText");
                return;
            }
            set_buffer(wStringBuffer, species_name(ram(wFossilMon)));
            print("_CinnabarLabFossilRoomScientist1FossilIsBackToLifeText");
            set("EVENT_LAB_HANDING_OVER_FOSSIL_MON");
            if (give_mon(ram(wFossilMon), 30)){
                reset("EVENT_GAVE_FOSSIL_TO_LAB");
                reset("EVENT_LAB_STILL_REVIVING_FOSSIL");
                reset("EVENT_LAB_HANDING_OVER_FOSSIL_MON");
            }
            return;
        }
        print("_CinnabarLabFossilRoomScientist1Text");
        std::vector<std::pair<int, int>> fossils;
        const std::pair<const char*, const char*> kinds[3] = {{"DOME_FOSSIL", "KABUTO"}, {"HELIX_FOSSIL", "OMANYTE"}, {"OLD_AMBER", "AERODACTYL"}};
        for (const auto& kind : kinds){
            if (has(kind.first)){
                fossils.emplace_back(c(kind.first), c(kind.second));
            }
        }
        if (fossils.empty()){
            print("_CinnabarLabFossilRoomScientist1NoFossilsText");
            return;
        }
        const int count = (int)fossils.size();
        frame_box(0, 0, 14, count * 2);
        for (int row = 0; row < count; row++){
            write(2, 2 + row * 2, item_name(fossils[(size_t)row].first));
        }
        menu_at(1, 2, count - 1, 0, KEY_A | KEY_B);
        if (menu() & KEY_B){
            print("_CinnabarLabFossilRoomScientist1ComeAgainText");
            return;
        }
        const std::pair<int, int> chosen = fossils[ram(wCurrentMenuItem)];
        ram(wFossilItem) = (uint8_t)chosen.first;
        ram(wFossilMon) = (uint8_t)chosen.second;
        set_buffer(wStringBuffer, species_name(chosen.second));
        set_buffer(wNameBuffer, item_name(chosen.first));
        print("_CinnabarLabFossilRoomScientist1SeesFossilText");
        if (!yes()){
            print("_CinnabarLabFossilRoomScientist1ComeAgainText");
            return;
        }
        print("_CinnabarLabFossilRoomScientist1TakesFossilText");
        take(chosen.first);
        print("_CinnabarLabFossilRoomScientist1GoForAWalkText2");
        set("EVENT_GAVE_FOSSIL_TO_LAB");
        set("EVENT_LAB_STILL_REVIVING_FOSSIL");
    });
    on_text("CinnabarLabMetronomeRoomScientist1Text", [this]{
        present("EVENT_GOT_TM35", "TM_METRONOME", "_CinnabarLabMetronomeRoomScientist1Text", "_CinnabarLabMetronomeRoomScientist1ReceivedTM35Text",
            "_CinnabarLabMetronomeRoomScientist1TM35NoRoomText", "_CinnabarLabMetronomeRoomScientist1TM35ExplanationText");
    });

    on_hidden("PrintCinnabarQuiz", [this]{
        if (facing() != FACE_UP){
            return;
        }
        const int argument = ram(wHiddenEventFunctionArgument);
        say([&]{ quiz(argument & 15, (argument >> 4) == 0); });
    });
    on_map_script("CINNABAR_GYM", [this]{
        (void)just_loaded_again();
        if (just_loaded()){
            cinnabar_gates();
        }
        reset("EVENT_2A7");
        const int angry = ram(wOpponentAfterWrongAnswer);
        if (!angry){
            return;
        }
        const bool third = angry == c("CINNABARGYM_SUPER_NERD3");
        set_player_facing(third ? FACE_DOWN : FACE_RIGHT);
        person_walks(angry, third ? "LU" : "L");
        unlock();
        ram(wOpponentAfterWrongAnswer) = 0;
        display_text(angry);
    });
    static const char* const NERDS[7] = {
        "CinnabarGymSuperNerd1", "CinnabarGymSuperNerd2", "CinnabarGymSuperNerd3", "CinnabarGymSuperNerd4",
        "CinnabarGymSuperNerd5", "CinnabarGymSuperNerd6", "CinnabarGymSuperNerd7"
    };
    for (int number = 0; number < 7; number++){
        on_text(NERDS[number], [this, number]{ cinnabar_trainer(number + 2); });
    }
    on_text("CinnabarGymBlaineText", [this]{
        leader(Leader{
            "OPP_BLAINE", 1, 6, "EVENT_BEAT_BLAINE", "EVENT_GOT_TM38", "TM_FIRE_BLAST", "_CinnabarGymBlainePreBattleText",
            "_CinnabarGymBlaineReceivedVolcanoBadgeText", "_CinnabarGymBlaineVolcanoBadgeInfoText", "_CinnabarGymBlaineReceivedTM38Text",
            "_CinnabarGymBlaineTM38NoRoomText", "_CinnabarGymBlainePostBattleAdviceText"
        }, [this]{
            for (int number = c("EVENT_BEAT_CINNABAR_GYM_TRAINER_0"); number <= c("EVENT_BEAT_CINNABAR_GYM_TRAINER_6"); number++){
                change_event(number, true);
            }
            set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
        });
    });
    on_text("CinnabarGymGymGuideText", [this]{
        guide(6, [this]{ print("_CinnabarGymGymGuideChampInMakingText"); }, "_CinnabarGymGymGuideBeatBlaineText");
    });
}


}
}
