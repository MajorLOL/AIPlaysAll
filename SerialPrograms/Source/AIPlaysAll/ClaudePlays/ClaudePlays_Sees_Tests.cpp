/*  AIPlaysAll AI Plays: what the program's own readers see, tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  game_sees() puts the answers of the readers into words, so these tests do
 *  not measure the readers again: they hold the words to the answers the
 *  readers' own tests (PokemonLZA_DialogDetector.cpp,
 *  PokemonLZA_MainMenuDetector.cpp) already pin on the same stored pictures:
 *    - a picture a reader recognizes has its phrase in the words,
 *    - a picture it does not recognize does not have it,
 *    - the words of the other readers are not asserted either way, as nothing
 *      measured says whether two readers may both answer on one picture,
 *    - the words themselves are tested for every mix of answers,
 *    - a game without readers says nothing, on any picture.
 *  Like the readers' tests, these run again on the pictures re-colored like
 *  other capture cards (ImageUnitTest).
 *
 */

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_Calibrate.h"
#include "ClaudePlays_Consoles.h"
#include "ClaudePlays_KnownGames.h"
#include "ClaudePlays_Measure.h"
#include "ClaudePlays_Program.h"
#include "ClaudePlays_Sees.h"
#include "ClaudePlays_Sees_Tests.h"
#include "ClaudePlays_Takeover.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{


const char* const MAIN_MENU = "the main menu";
const char* const WHITE = "a white dialog box";
const char* const BATTLE = "a transparent battle dialog box";
const char* const BLUE = "a blue message box";


//  The words for each mix of answers.
class Test_LegendsZaWords : public UnitTest{
public:
    Test_LegendsZaWords()
        : UnitTest("ClaudePlays::SeesWords - Legends Z-A, every mix of answers")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        for (int mix = 0; mix < 16; mix++){
            LegendsZaFindings findings;
            findings.main_menu = (mix & 1) != 0;
            findings.white_dialog = (mix & 2) != 0;
            findings.battle_dialog = (mix & 4) != 0;
            findings.blue_dialog = (mix & 8) != 0;

            //  What the words must hold, in this order.
            std::vector<std::string> expected;
            if (findings.main_menu){
                expected.emplace_back(MAIN_MENU);
            }
            if (findings.white_dialog){
                expected.emplace_back(WHITE);
            }
            if (findings.battle_dialog){
                expected.emplace_back(BATTLE);
            }
            if (findings.blue_dialog){
                expected.emplace_back(BLUE);
            }
            std::string words;
            for (size_t c = 0; c < expected.size(); c++){
                if (c != 0){
                    words += c + 1 == expected.size() ? " and " : ", ";
                }
                words += expected[c];
            }

            const std::string got = legends_za_words(findings);
            if (got != words){
                failures += "mix " + std::to_string(mix) + ": expected \"" + words + "\", received \"" + got + "\". ";
            }
        }

        //  A few of them by hand, so that the loop above is not only the
        //  code over again.
        LegendsZaFindings one;
        one.white_dialog = true;
        if (legends_za_words(one) != "a white dialog box"){
            failures += "one answer: \"" + legends_za_words(one) + "\". ";
        }
        one.blue_dialog = true;
        if (legends_za_words(one) != "a white dialog box and a blue message box"){
            failures += "two answers: \"" + legends_za_words(one) + "\". ";
        }
        LegendsZaFindings all;
        all.main_menu = all.white_dialog = all.battle_dialog = all.blue_dialog = true;
        if (legends_za_words(all) !=
            "the main menu, a white dialog box, a transparent battle dialog box and a blue message box"
        ){
            failures += "all four: \"" + legends_za_words(all) + "\". ";
        }
        if (!legends_za_words(LegendsZaFindings()).empty()){
            failures += "no answer: not empty. ";
        }

        if (!game_has_readers(GameId::LEGENDS_ZA)){
            failures += "Legends Z-A has readers, but game_has_readers() says no. ";
        }
        for (GameId game : all_games()){
            if (game != GameId::LEGENDS_ZA && game_has_readers(game)){
                failures += "A game without measured readers claims to have them: " + game_profile(game).identifier + ". ";
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  What differs from console to console (ClaudePlays_Consoles.h): the
//  table, the box of the game in a capture, and what Claude is told of it.
class Test_ConsoleDifferences : public UnitTest{
public:
    Test_ConsoleDifferences()
        : UnitTest("ClaudePlays::Consoles - timing, its measuring, picture box and yes or no per console")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        console_traits_tests(failures);
        calibration_tests(failures);
        measure_tests(failures);
        known_games_tests(failures);
        //  The player takes the controller with the keyboard.
        {
            const std::string takeover = takeover_self_test();
            if (!takeover.empty()){
                failures += takeover + " ";
            }
        }
        //  The games of the built-in mGBA: a Game Boy's buttons, each of
        //  which the program can press, and no word of a capture card.
        for (GameId id : all_games()){
            const GameProfile& profile = game_profile(id);
            if (!profile.built_in_mgba){
                continue;
            }
            const PadLayout& pad = pad_layout(profile.pad);
            NintendoSwitch::Button button = NintendoSwitch::BUTTON_NONE;
            if (!pad.has_button("START") || !pad.has_button("SELECT") || pad.has_button("PLUS") || pad.has_button("X") ||
                pad.has_home || !button_of_pad(profile.pad, "START", button) || button != NintendoSwitch::BUTTON_PLUS ||
                !button_of_pad(profile.pad, "SELECT", button) || button != NintendoSwitch::BUTTON_MINUS
            ){
                failures += "The buttons of " + profile.identifier + " are not a Game Boy's. ";
            }
            GameFacts facts;
            facts.name = profile.name;
            facts.notes = profile.notes;
            const std::string told = any_game_instructions(pad, AnyGameOptions(), facts, profile.save_routine);
            if (told.find("capture card") != std::string::npos || told.find("PLUS") != std::string::npos ||
                told.find("Switch") != std::string::npos || told.find("emulator") == std::string::npos
            ){
                failures += "The AI is told of a console for " + profile.identifier + ". ";
            }
        }
        //  The buttons a known game's notes name (the words in capitals)
        //  are those of its list's pad.
        for (GameId list : all_games()){
            const PadLayout& layout = pad_layout(game_profile(list).pad);
            for (const KnownGame* game : known_games(list)){
                for (const std::string* text : {&game->notes, &game->yes_no}){
                    size_t at = 0;
                    while (at < text->size()){
                        //  To the start of the next word; one that does not start
                        //  with a capital ("3D") is skipped whole.
                        while (at < text->size() && !std::isalnum((unsigned char)(*text)[at])){
                            at++;
                        }
                        if (at < text->size() && !((*text)[at] >= 'A' && (*text)[at] <= 'Z')){
                            while (at < text->size() && std::isalnum((unsigned char)(*text)[at])){
                                at++;
                            }
                            continue;
                        }
                        size_t end = at;
                        bool capitals = true;
                        while (end < text->size() && (std::isalnum((unsigned char)(*text)[end]) || (*text)[end] == '_')){
                            capitals = capitals && !((*text)[end] >= 'a' && (*text)[end] <= 'z');
                            end++;
                        }
                        const std::string word = text->substr(at, end - at);
                        //  ("While the AI thinks": the one word in capitals that is not a button.)
                        if (capitals && !word.empty() && word != "AI" && !layout.has_button(word)){
                            failures += "The notes of " + game->slug + " name " + word + ", not a button of the pad. ";
                        }
                        at = end;
                    }
                }
            }
        }
        if (!failures.empty()){
            failures += ". ";
        }

        //  The black around a 4:3 game is left out, and Claude is told so,
        //  only where a console has such games.
        const char* const BARS = "the black around it is left out";
        for (GameId id : all_games()){
            const GameProfile& profile = game_profile(id);
            const std::string traits_of = traits_code(profile);
            const ConsoleTraits& traits = console_traits(traits_of);
            AnyGameOptions options;
            options.timing = traits.timing;
            options.picture_aspects = traits.picture_aspects;
            GameFacts facts;
            facts.name = profile.name;
            facts.notes = profile.notes;
            const PadLayout& layout = pad_layout(profile.pad);
            const std::string plain = any_game_instructions(layout, options, facts, profile.save_routine);
            if ((plain.find(BARS) != std::string::npos) == traits.picture_aspects.empty()){
                failures += "The black bars told wrong for " + profile.identifier + ". ";
            }
            if (plain.find(layout.yes_no) == std::string::npos){
                failures += "The controller's yes and no missing for " + profile.identifier + ". ";
            }
            //  A Japanese PlayStation game: CIRCLE is yes, instead of the
            //  controller's usual words.
            facts.yes_no = japanese_yes_no(profile.pad);
            if (!facts.yes_no.empty()){
                const std::string japanese = any_game_instructions(layout, options, facts, profile.save_routine);
                if (japanese.find(facts.yes_no) == std::string::npos ||
                    japanese.find(layout.yes_no) != std::string::npos
                ){
                    failures += "Japanese yes and no not told for " + profile.identifier + ". ";
                }
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  What the end of a result says of the screen: a cursor that moved is not
//  "the same".
class Test_ScreenLine : public UnitTest{
public:
    Test_ScreenLine()
        : UnitTest("ClaudePlays::ScreenLine - what changed on the screen, in words")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        ScreenThumb before;
        before.cells.assign((size_t)ScreenThumb::WIDTH * ScreenThumb::HEIGHT * 3, 200);
        auto with = [&](int left, int top, int width, int height){
            ScreenThumb thumb = before;
            for (int row = top; row < top + height; row++){
                for (int column = left; column < left + width; column++){
                    for (size_t channel = 0; channel < 3; channel++){
                        thumb.cells[((size_t)row * ScreenThumb::WIDTH + (size_t)column) * 3 + channel] = 90;
                    }
                }
            }
            return thumb;
        };
        ScreenThumb corners = with(1, 1, 2, 2);
        const ScreenThumb corner = with(60, 33, 2, 2);
        for (size_t c = 0; c < corners.cells.size(); c++){
            corners.cells[c] = std::min(corners.cells[c], corner.cells[c]);
        }
        const std::string SAME = "Screen: the same as before the action; still now.";
        auto small = [](const std::string& where){
            return "Screen: only a small spot changed, " + where + " (a cursor or a number, say); still now.";
        };
        struct Case{
            const char* name;
            ScreenThumb after;
            ScreenThumb later;
            bool acted;
            std::string expected;
        };
        const std::vector<Case> cases{
            {"nothing", before, before, true, SAME},
            {"one cell, in one of the two pictures", before, with(9, 9, 1, 1), true, SAME},
            {"a cursor at the top right", with(50, 4, 2, 3), with(50, 4, 2, 3), true, small("near the top right")},
            {"a cursor at the left", with(3, 17, 2, 2), with(3, 17, 2, 2), true, small("near the left edge")},
            {"a number at the bottom", with(30, 33, 4, 2), with(30, 33, 4, 2), true, small("near the bottom edge")},
            {"a cursor in the middle", with(31, 17, 2, 2), with(31, 17, 2, 2), true, small("near the middle")},
            {"two corners", corners, corners, true, small("in more than one place")},
            {
                "a quarter", with(0, 0, 32, 18), with(0, 0, 32, 18), true,
                "Screen: 25% of the picture differs from before the action; still now."
            },
            {"a look", with(50, 4, 2, 3), with(50, 4, 2, 3), false, "Screen: still now."},
            {"no video", before, ScreenThumb(), true, "Screen: no video comes in."},
        };
        std::string failures;
        for (const Case& item : cases){
            const std::string got = screen_line(before, item.after, item.later, item.acted);
            if (got != item.expected){
                failures += std::string(item.name) + ": \"" + got + "\", expected \"" + item.expected + "\". ";
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

//  A picture of Legends Z-A: does game_sees() have this phrase?
class Test_Sees : public ImageUnitTest{
public:
    Test_Sees(const std::string& image, const char* phrase, bool expected)
        : ImageUnitTest(
            std::string("ClaudePlays::Sees - ") + image + (expected ? " has \"" : " has not \"") + phrase + "\"",
            {image}
        )
        , m_phrase(phrase)
        , m_expected(expected)
    {}
private:
    UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        const std::string seen = game_sees(GameId::LEGENDS_ZA, images[0]);
        const bool has = seen.find(m_phrase) != std::string::npos;
        if (has == m_expected){
            return true;
        }
        return std::string(m_expected ? "Expected" : "Not expected") + " \"" + m_phrase + "\" in \"" + seen + "\".";
    }
    std::string m_phrase;
    bool m_expected;
};

//  A game without readers says nothing on a picture the readers of
//  Legends Z-A recognize.
class Test_SeesNothing : public ImageUnitTest{
public:
    Test_SeesNothing(const std::string& image, GameId game)
        : ImageUnitTest(
            "ClaudePlays::SeesNothing - " + game_profile(game).identifier + " on " + image,
            {image}
        )
        , m_game(game)
    {}
private:
    UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        const std::string seen = game_sees(m_game, images[0]);
        if (seen.empty()){
            return true;
        }
        return "Expected nothing, received \"" + seen + "\".";
    }
    GameId m_game;
};


}


void add_tests_Sees(UnitTestDatabase& database){
    database.add<Test_LegendsZaWords>();
    database.add<Test_ConsoleDifferences>();
    database.add<Test_ScreenLine>();

    //  The main menu (PokemonLZA_MainMenuDetector.cpp).
    database.add<Test_Sees>("PokemonLZA/MainMenuDetector/french_main_menu_True.png", MAIN_MENU, true);
    database.add<Test_Sees>("PokemonLZA/MainMenuDetector/mac_main_menu_True.png", MAIN_MENU, true);

    //  The white dialog box (PokemonLZA_DialogDetector.cpp).
    const char* const WHITE_DIALOGS[] = {
        "ansha_donuts_welcome_True", "chao_fossil_True", "french_fossil_1_True", "french_fossil_2_True",
        "french_fossil_3_True", "french_fossil_4_True", "french_fossil_5_True", "french_fossil_6_True",
        "french_jacinthe_2_True", "french_jacinthe_3_True", "french_jacinthe_True", "mac_fossil_True",
        "mac_jacinthe_excited_True", "mac_restaurant_True", "mac_seven_wonder_leftout_True",
    };
    for (const char* name : WHITE_DIALOGS){
        database.add<Test_Sees>(std::string("PokemonLZA/FlatWhiteDialogDetector/") + name + ".png", WHITE, true);
    }
    database.add<Test_Sees>(
        "PokemonLZA/FlatWhiteDialogDetector/mac_jacinthe_pre_battle_transparent_False.png", WHITE, false
    );

    //  The transparent dialog box of a battle.
    database.add<Test_Sees>("PokemonLZA/TransparentBattleDialogDetector/french_jacinthe_True.png", BATTLE, true);
    database.add<Test_Sees>("PokemonLZA/TransparentBattleDialogDetector/mac_jacinthe_True.png", BATTLE, true);
    database.add<Test_Sees>("PokemonLZA/TransparentBattleDialogDetector/mac_jacinthe_False.png", BATTLE, false);
    database.add<Test_Sees>("PokemonLZA/TransparentBattleDialogDetector/mac_jacinthe_overworld_False.png", BATTLE, false);

    //  The blue message box.
    database.add<Test_Sees>("PokemonLZA/BlueDialogDetector/mac_cannotFastTravel_True.png", BLUE, true);
    database.add<Test_Sees>("PokemonLZA/BlueDialogDetector/mac_receive_tyrunt_True.png", BLUE, true);
    database.add<Test_Sees>("PokemonLZA/BlueDialogDetector/mac_canFastTravel_False.png", BLUE, false);

    //  The other games have no readers here.
    database.add<Test_SeesNothing>("PokemonLZA/MainMenuDetector/mac_main_menu_True.png", GameId::SCARLET_VIOLET);
    database.add<Test_SeesNothing>("PokemonLZA/FlatWhiteDialogDetector/chao_fossil_True.png", GameId::OTHER_GAMES);
}


}
}
}
