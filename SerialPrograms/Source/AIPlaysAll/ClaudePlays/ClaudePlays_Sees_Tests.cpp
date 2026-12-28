/*  AIPlaysAll AI Plays: what the program's own readers see, tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  game_sees() puts the answers of the readers into words. Of Legends: Z-A
 *  these tests hold the words to the answers the readers' own tests
 *  (PokemonLZA_DialogDetector.cpp, PokemonLZA_MainMenuDetector.cpp) already
 *  pin on the same stored pictures:
 *    - a picture a reader recognizes has its phrase in the words,
 *    - a picture it does not recognize does not have it,
 *    - the words of the other readers are not asserted either way, as nothing
 *      measured says whether two readers may both answer on one picture,
 *    - the words themselves are tested for every mix of answers.
 *  Of the other games all readers together were measured on every stored
 *  picture of the game, so there the tests ask for the exact words: of single
 *  pictures, and of whole folders that show one kind of screen (nothing, where
 *  no reader knows it).
 *  A game without readers says nothing, on any picture.
 *  Like the readers' tests, those of single pictures run again on the pictures
 *  re-colored like other capture cards (ImageUnitTest).
 *
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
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
#include "ClaudePlays_Tries.h"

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

        for (GameId game : all_games()){
            const bool measured =
                game == GameId::SWORD_SHIELD || game == GameId::BRILLIANT_DIAMOND_SHINING_PEARL ||
                game == GameId::LEGENDS_ARCEUS || game == GameId::SCARLET_VIOLET || game == GameId::LEGENDS_ZA ||
                game == GameId::RUBY_SAPPHIRE_EMERALD;
            if (game_has_readers(game) != measured){
                failures += "game_has_readers() is wrong about " + game_profile(game).identifier + ". ";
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

//  What was tried and changed nothing: when the AI is told, when it is not
//  because nobody can be sure, and what is remembered of a screen that was left.
class Test_Tries : public UnitTest{
public:
    Test_Tries()
        : UnitTest("ClaudePlays::Tries - the same action again and again without a change")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  A screen of 1920 x 1080 in one color, with a row of its menu lit, or
        //  a small number on it that has one stroke more, or a small spot.
        auto draw = [](uint32_t color, int row = -1, int strokes = 0, uint32_t spot = 0){
            const size_t WIDTH = 1920;
            const size_t HEIGHT = 1080;
            std::vector<uint32_t> pixels(WIDTH * HEIGHT, 0xff000000 | color * 0x010101);
            auto fill = [&](size_t x0, size_t y0, size_t width, size_t height, uint32_t with){
                for (size_t y = y0; y < y0 + height; y++){
                    std::fill_n(pixels.begin() + (std::ptrdiff_t)(y * WIDTH + x0), width, with);
                }
            };
            if (row >= 0){
                fill(200, 100 + (size_t)row * 60, 400, 50, 0xff202020);
            }
            if (strokes >= 1){
                fill(1000, 500, 5, 28, 0xff101010);
            }
            if (strokes >= 2){
                fill(1000, 512, 10, 4, 0xff101010);
            }
            if (spot != 0){
                fill(1000, 500, 20, 20, 0xff000000 | spot * 0x010101);
            }
            return screen_sight(ImageViewRGB32(pixels.data(), WIDTH * sizeof(uint32_t), WIDTH, HEIGHT));
        };
        const ScreenSight wall = draw(200);
        const ScreenSight hall = draw(120);
        std::string failures;
        auto check = [&](bool good, const std::string& what){
            if (!good){
                failures += what + ". ";
            }
        };
        const std::string TOLD = "actions left this screen as it was, as far as it can tell: ";
        //  An AI takes a few seconds for an answer.
        Tries::Time now{};
        const std::chrono::milliseconds SHORT(100);
        const std::chrono::milliseconds SOON(1000);
        const std::chrono::milliseconds LONG(3000);

        {
            Tries tries;
            check(tries.empty(), "nothing at the start");
            std::vector<std::string> told;
            for (int time = 0; time < 10; time++){
                tries.before(wall, true, now += LONG);
                told.push_back(tries.after("press A", true, now += SHORT));
            }
            for (int time = 0; time < 10; time++){
                check(told[time].empty() == (time != 2 && time != 4 && time != 9), "told at " + std::to_string(time + 1));
            }
            check(
                told[2].rfind("\nThe program: 3 " + TOLD + "press A (3 times). ", 0) == 0,
                "the third time: \"" + told[2] + "\""
            );
            check(told[9].find("may not get them") == std::string::npos, "one button says nothing of the others");
            check(tries.here(wall) == "press A (10 times)", "what goes along into a new conversation");
            check(tries.here(hall).empty() && tries.here(ScreenSight()).empty(), "nothing was tried on another screen");
        }
        {
            //  Another room and back: it is still known.
            Tries tries;
            for (int time = 0; time < 2; time++){
                tries.before(wall, true, now += LONG);
                check(tries.after("press A", true, now += SHORT).empty(), "told too early");
            }
            tries.before(wall, true, now += LONG);
            check(tries.after("walk left", false, now += SHORT).empty(), "a step that worked");
            tries.before(hall, true, now += LONG);
            tries.after("walk right", false, now += SHORT);
            check(tries.here(wall) == "press A (2 times)" && tries.here(hall).empty(), "remembered by the screen");
            tries.before(wall, true, now += LONG);
            check(
                tries.after("press A", true, now += SHORT).find("press A (3 times)") != std::string::npos,
                "back on the screen where it did nothing"
            );
            //  Now it works: it is forgotten.
            tries.before(wall, true, now += LONG);
            check(tries.after("press A", false, now += SHORT).empty() && tries.here(wall).empty(), "it works now");
            //  A game that is played round after round: B does nothing, A
            //  works. That is told once, and not that nothing works.
            size_t told = 0;
            for (int time = 0; time < 30; time++){
                tries.before(wall, true, now += LONG);
                told += tries.after("press B", true, now += SHORT).empty() ? 0 : 1;
                tries.before(wall, true, now += LONG);
                tries.after("press A", false, now += SHORT);
                tries.before(hall, true, now += LONG);
                tries.after("press A", false, now += SHORT);
            }
            check(told == 1, "round after round: told " + std::to_string(told) + " times");
        }
        {
            //  Different actions, none of which does anything.
            Tries tries;
            std::string told;
            const char* const WORDS[] = {"press A", "press B", "press START", "hold up", "press A"};
            for (int time = 0; time < 5; time++){
                check(told.empty(), "different actions: told too early");
                tries.before(wall, true, now += LONG);
                told = tries.after(WORDS[time], true, now += SHORT);
            }
            check(
                told.find("5 " + TOLD + "press A (2 times), hold up, press START, press B. ") != std::string::npos &&
                told.find("may not get them") == std::string::npos,
                "five actions: \"" + told + "\""
            );
            for (int time = 0; time < 5; time++){
                tries.before(wall, true, now += LONG);
                told = tries.after("mash " + std::to_string(time), true, now += SHORT);
            }
            check(told.find("the game may not get them: say so and call done.") != std::string::npos, "ten actions");
            check(told.find(", press START and 1 other.") != std::string::npos, "the list has an end: \"" + told + "\"");
        }
        {
            //  A cursor one line lower is another screen, also when the player
            //  moved it.
            Tries tries;
            for (int row = 0; row < 8; row++){
                tries.before(draw(200, row), true, now += LONG);
                check(tries.after("press A", true, now += SHORT).empty(), "a menu, line by line");
            }
            //  What an action did comes late, and shows at the next call: it is
            //  not counted, however often that is.
            for (int time = 0; time < 6; time++){
                tries.before(wall, true, now += LONG);
                check(tries.after("press A", true, now += SHORT).empty(), "a menu that loads slowly");
                tries.before(hall, false, now += LONG);
                check(tries.here(hall).empty() && tries.here(wall).empty(), "the slow action is taken back");
            }
            //  It shows only during the next action of the same answer, or
            //  after it: neither of the two is counted.
            for (int time = 0; time < 6; time++){
                tries.before(wall, true, now += LONG);
                tries.after("press A", true, now += SHORT);
                tries.before(wall, true, now += SHORT);
                check(tries.after("press X", false, now += SHORT).empty(), "a slow action, and one behind it");
                check(tries.here(wall).empty(), "the slow one is taken back: " + tries.here(wall));

                tries.before(wall, true, now += LONG);
                tries.after("press A", true, now += SHORT);
                tries.before(wall, true, now += SHORT);
                check(tries.after("press X", true, now += SHORT).empty(), "two actions, and nothing yet");
                tries.before(hall, true, now += LONG);
                check(tries.here(wall).empty(), "both are taken back: " + tries.here(wall));
            }
            //  Not what was done long before: the screen has shown that it did
            //  nothing.
            tries.before(wall, true, now += LONG);
            tries.after("press A", true, now += SHORT);
            tries.before(wall, true, now += LONG);
            tries.after("press X", false, now += SHORT);
            check(tries.here(wall) == "press A", "an old action stays: " + tries.here(wall));
        }
        {
            //  Touches: what they did shows in the next picture that comes late
            //  enough.
            Tries tries;
            const std::string TOUCH = "touch 10 20";
            tries.seen(wall, now);
            std::string told;
            for (int time = 0; time < 3; time++){
                check(told.empty(), "touches: told too early");
                tries.done(TOUCH, now += LONG);
                told = tries.before(wall, false, now += SOON);
                told += tries.seen(wall, now += SHORT);
            }
            check(told.find("3 " + TOLD + "touch 10 20 (3 times)") != std::string::npos, "three touches: \"" + told + "\"");
            //  On the next screen, which came by itself: once is once. (The last
            //  touch may have done that: it is no longer counted.)
            tries.before(wall, false, now += LONG);
            tries.seen(hall, now += LONG);
            tries.done(TOUCH, now += LONG);
            check(tries.before(hall, false, now += LONG).empty() && tries.here(hall) == TOUCH, "a touch on another screen");
            tries.seen(hall, now);
            tries.done(TOUCH, now += LONG);
            check(tries.before(draw(120, 3), false, now += LONG).empty() && tries.here(hall).empty(), "a touch that did something");
            check(tries.shows_at() < now, "no touch is waited for");
            tries.done(TOUCH, now);
            check(tries.shows_at() > now + SHORT && tries.shows_at() < now + LONG, "when a picture tells of a touch");
            tries.not_seen();

            //  The look comes in the same answer, before anything can show: the
            //  picture after that one tells.
            for (int time = 0; time < 5; time++){
                tries.seen(wall, now += LONG);
                tries.done("touch map", now += LONG);
                check(
                    tries.before(wall, false, now += SHORT).empty() && tries.seen(hall, now += SHORT).empty() &&
                    tries.before(hall, true, now += LONG).empty() && tries.after("press B", false, now += SHORT).empty(),
                    "a touch that works, and a look right behind it"
                );
            }
            check(tries.here(wall) == "touch 10 20 (2 times)", "a touch that works is not in the list: " + tries.here(wall));

            //  Open and close: each did something.
            for (int time = 0; time < 5; time++){
                tries.seen(wall, now += LONG);
                tries.done("touch open", now += LONG);
                tries.done("touch close", now += LONG);
                check(tries.before(wall, false, now += LONG).empty(), "two touches between two pictures");
            }
            //  A touch, and a press right behind it.
            tries.seen(wall, now += LONG);
            tries.done("touch open", now += LONG);
            tries.before(wall, true, now += SHORT);
            tries.after("press B", true, now += SHORT);
            check(tries.here(wall) == "press B, touch 10 20 (2 times)", "a touch and a press: " + tries.here(wall));

            //  A touch that works, but only after the look behind it, and then
            //  one more without a look in between.
            Tries slow;
            for (int time = 0; time < 5; time++){
                slow.before(wall, false, now += LONG);
                slow.seen(wall, now);
                slow.done(TOUCH, now += LONG);
                check(slow.before(wall, false, now += SOON).empty() && slow.seen(wall, now).empty(), "a slow touch");
                slow.done("touch next", now += LONG);
                check(slow.before(hall, false, now += LONG).empty() && slow.here(wall).empty(), "it is taken back");
            }
            //  A touch that did nothing for a long time, and one that works
            //  behind it, round after round.
            for (int time = 0; time < 3; time++){
                slow.before(wall, false, now += LONG);
                slow.seen(wall, now);
                slow.done(TOUCH, now += LONG);
                told = slow.before(wall, false, now += LONG);
                slow.seen(wall, now);
                slow.done("touch next", now += LONG);
                slow.before(hall, false, now += LONG);
                check(
                    slow.here(wall) == TOUCH + (time == 0 ? "" : " (" + std::to_string(time + 1) + " times)"),
                    "the dead one stays: " + slow.here(wall)
                );
            }
            check(told.find("touch 10 20 (3 times)") != std::string::npos, "the dead one is told: \"" + told + "\"");

            //  No picture before it, or a stream that stands still.
            Tries blind;
            blind.done(TOUCH, now += LONG);
            check(blind.before(wall, false, now += LONG).empty() && blind.empty(), "a touch without a picture before it");
            blind.seen(wall, now);
            blind.done(TOUCH, now += LONG);
            blind.not_seen();
            check(blind.before(wall, false, now += LONG).empty() && blind.empty(), "a touch while no picture comes in");
            blind.before(wall, true, now += LONG);
            blind.after("press A", true, now += SHORT);
            blind.not_seen();
            check(blind.here(wall).empty(), "a press, and then no picture comes in");
            blind.before(wall, true, now += LONG);
            blind.after("press A", true, now += SHORT);
            blind.before(wall, false, now += SHORT);
            blind.take_back();
            check(blind.here(wall).empty(), "a press, and then the screen changed for a moment");
        }

        PlayCall call;
        call.name = "press";
        call.input = R"({"read": "bottom", "buttons": ["A", "B"], "look": "full"})";
        check(action_words(call) == R"(press {"buttons":["A","B"]})", "the words of a press: " + action_words(call));
        call.name = "save_game";
        call.input = "{}";
        check(action_words(call) == "save_game", "the words of a call without input");
        call.name = "press";
        std::string buttons;
        for (int button = 0; button < 19; button++){
            buttons += "\"RIGHT\",";
        }
        call.input = "{\"buttons\":[" + buttons + "\"A\"]}";
        const std::string ends_with_a = action_words(call);
        call.input = "{\"buttons\":[" + buttons + "\"B\"]}";
        check(action_words(call) != ends_with_a, "two long presses");

        //  The same screen is the same in every cell.
        check(screen_stayed(wall, wall, wall), "the same screen");
        check(!screen_stayed(wall, draw(200, 2), draw(200, 2)), "a cursor that moved");
        check(!screen_stayed(wall, wall, draw(200, 2)), "a cursor that moves late, or something that moves by itself");
        check(!screen_stayed(wall, hall, hall), "another screen");
        check(!screen_stayed(draw(0), draw(0), draw(0)), "a black screen");
        check(!screen_stayed(wall, wall, ScreenSight()), "no video");
        const ScreenSight one = draw(230, -1, 1);
        const ScreenSight two = draw(230, -1, 2);
        check(thumb_difference(one.thumb, two.thumb) == 0, "a small number is too small for the Screen line");
        check(screen_stayed(one, one, one) && !screen_stayed(one, two, two), "a small number that changed");
        //  Between the noise of a video (8 steps) and what a change is (30).
        check(screen_stayed(draw(200), draw(213), draw(187)), "the noise of the video");
        const ScreenSight spot = draw(200, -1, 0, 170);
        check(!screen_stayed(draw(200), spot, spot), "a small spot that is a little darker");
        check(
            is_recent(current_time()) && !is_recent(current_time() - std::chrono::seconds(3)) && !is_recent(WallClock::min()),
            "a capture card that stands still"
        );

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

//  A picture of another game: game_sees() says exactly this.
class Test_SeesExactly : public ImageUnitTest{
public:
    Test_SeesExactly(GameId game, const std::string& image, const std::string& words)
        : ImageUnitTest("ClaudePlays::SeesExactly - " + image, {image})
        , m_game(game)
        , m_words(words)
    {}
private:
    UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        const std::string seen = game_sees(m_game, images[0]);
        if (seen == m_words){
            return true;
        }
        return "Expected \"" + m_words + "\", received \"" + seen + "\".";
    }
    GameId m_game;
    std::string m_words;
};

//  Every picture of a folder (and the folders in it) shows this, or nothing
//  that a reader knows.
class Test_SeesFolder : public UnitTest{
public:
    Test_SeesFolder(GameId game, const std::string& folder, const std::string& words)
        : UnitTest("ClaudePlays::SeesFolder - " + folder)
        , m_game(game)
        , m_folder(folder)
        , m_words(words)
    {
        m_memory = MAX_TEST_IMAGE_RGB32_BYTES;
    }
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        const std::filesystem::path folder = UNIT_TEST_RESOURCE_PATH() + m_folder;
        std::string failures;
        size_t pictures = 0;
        if (std::filesystem::exists(folder)){
            for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)){
                const std::string type = entry.path().extension().string();
                if (type != ".png" && type != ".jpg" && type != ".jpeg"){
                    continue;
                }
                scope.throw_if_cancelled();
                pictures++;
                const std::string seen = game_sees(m_game, ImageRGB32(entry.path().string()));
                if (seen != m_words){
                    failures += entry.path().filename().string() + ": \"" + seen + "\". ";
                }
            }
        }
        if (pictures == 0){
            return "There are no pictures in " + m_folder + ".";
        }
        if (failures.empty()){
            return true;
        }
        return "Expected \"" + m_words + "\". " + failures;
    }
private:
    GameId m_game;
    std::string m_folder;
    std::string m_words;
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


struct SeenPicture{
    const char* image;
    const char* words;
};

void add_sword_shield(UnitTestDatabase& database){
    const SeenPicture PICTURES[] = {
        {"PokemonSwSh/AutoStoryScreens/menus/battle-menu.jpg", "the battle menu"},
        {"PokemonSwSh/AutoStoryScreens/menus/door-iris-wipe.jpg", ""},
        {"PokemonSwSh/AutoStoryScreens/menus/living-room.jpg", ""},
        {"PokemonSwSh/AutoStoryScreens/menus/main-menu.jpg", "the X menu"},
        {"PokemonSwSh/AutoStoryScreens/menus/menu-on-options.jpg", "the X menu"},
        {"PokemonSwSh/AutoStoryScreens/menus/motostoke-dome.jpg", ""},
        {"PokemonSwSh/AutoStoryScreens/menus/motostoke-dome-above-200.jpg", ""},
        {"PokemonSwSh/AutoStoryScreens/menus/new_game_confirm.jpg", "a question of a new game"},
        {"PokemonSwSh/AutoStoryScreens/menus/new_game_language.jpg", "a question of a new game"},
        {"PokemonSwSh/AutoStoryScreens/menus/new_game_look.jpg", "a question of a new game"},
        {"PokemonSwSh/AutoStoryScreens/menus/options-mid.jpg", "the Options"},
        {"PokemonSwSh/AutoStoryScreens/menus/options-top.jpg", "the Options"},
        {"PokemonSwSh/AutoStoryScreens/menus/save-prompt.jpg", "the question whether to save"},
        {"PokemonSwSh/AutoStoryScreens/menus/saved.jpg", "the save screen, saving or saved"},
        {"PokemonSwSh/AutoStoryScreens/menus/saving.jpg", "the save screen, saving or saved"},
        {"PokemonSwSh/AutoStoryScreens/menus/station-crown-tundra.jpg", "a white dialog box"},
        {"PokemonSwSh/AutoStoryScreens/menus/station-crown-tundra-gate.jpg", "a dark dialog box"},
        {"PokemonSwSh/AutoStoryScreens/menus/uniform-number-dialog.jpg", "a white dialog box"},
        {"PokemonSwSh/AutoStoryScreens/menus/white-dialog.jpg", "a white dialog box"},
        //  White ground at the bottom is not a dialog box.
        {"PokemonSwSh/AutoStoryScreens/y_comm/free-white-glow.jpg", "the Y-Comm icon, so the player can walk"},
        {"PokemonSwSh/AutoStoryScreens/y_comm/free-wild-area-grass.jpg", "the Y-Comm icon, so the player can walk"},
        {"PokemonSwSh/AutoStoryScreens/y_comm/not-town-map.jpg", ""},
        {"PokemonSwSh/AutoStoryScreens/y_comm/not-white-fade.jpg", ""},
        {"PokemonSwSh/MaxLair_BattleMenuDetector/MyPin_Q6g_BattleMenuDA_True.jpg", ""},
        {"PokemonSwSh/MaxLair_SummaryOpponentReader/English_Persian.jpg", ""},
        {"PokemonSwSh/PartyMenuDetector/party-menu-1.png", "the party"},
        {"PokemonSwSh/RetrieveEggArrowFinder/JPN_True.png", "a white dialog box"},
        {"PokemonSwSh/RetrieveEggArrowFinder/macOS_bright/Take_Egg_True.png", "a white dialog box"},
        {"PokemonSwSh/YCommIconDetector/Front_Door_True.png", "the Y-Comm icon, so the player can walk"},
        {"PokemonSwSh/YCommIconDetector/macOS_bright/Nursery_False.png", "a white dialog box"},
        {"PokemonSwSh/YCommIconDetector/macOS_bright/Nursery_True.png", "the Y-Comm icon, so the player can walk"},
    };
    for (const SeenPicture& picture : PICTURES){
        database.add<Test_SeesExactly>(GameId::SWORD_SHIELD, picture.image, picture.words);
    }
    const SeenPicture FOLDERS[] = {
        {"PokemonSwSh/AutoStoryScreens/board", ""},
        {"PokemonSwSh/AutoStoryScreens/cup_lane", ""},
        {"PokemonSwSh/AutoStoryScreens/pens", ""},
        {"PokemonSwSh/AutoStoryScreens/wooloo", ""},
        {"PokemonSwSh/BlackDialogBoxDetector2", "a dark dialog box"},
        {"PokemonSwSh/BoxGenderDetector", "the boxes"},
        {"PokemonSwSh/BoxShinySymbolDetector", "the boxes"},
        {"PokemonSwSh/RotomPhoneMenuArrowFinder", "the X menu"},
        {"PokemonSwSh/YCommMenuDetector", "the Y-Comm"},
    };
    for (const SeenPicture& folder : FOLDERS){
        database.add<Test_SeesFolder>(GameId::SWORD_SHIELD, folder.image, folder.words);
    }
}

void add_brilliant_diamond_shining_pearl(UnitTestDatabase& database){
    const SeenPicture PICTURES[] = {
        {"PokemonBDSP/DialogDetector/FloaromaCloudShadows_False.png", ""},
        {"PokemonBDSP/DialogDetector/FloaromaOldManOneLine_True.png", "a dialog box"},
        {"PokemonBDSP/DialogDetector/IntroRowanNameTab_True.png", "a dialog box"},
        {"PokemonBDSP/DialogDetector/IntroRowanNoArrow_True.png", "a dialog box"},
        {"PokemonBDSP/DialogDetector/IntroRowanShortLine_True.png", "a dialog box"},
        {"PokemonBDSP/DialogDetector/JubilifeUnknownNameTab_True.png", "a dialog box"},
        {"PokemonBDSP/DexListDetector/Middle_075.png", "the list of the Pokedex"},
        {"PokemonBDSP/ItemWheelDetector/Route209OnBike_True.png", "the wheel of registered items"},
        {"PokemonBDSP/MenuDetector/Bag_2.png", "the X menu"},
        {"PokemonBDSP/MenuDetector/Bag_6_01.png", "the X menu"},
        {"PokemonBDSP/MenuDetector/Capsules_8.png", "the X menu"},
        {"PokemonBDSP/MenuDetector/FloaromaMenuThreeNew_True.png", "the X menu"},
        {"PokemonBDSP/MenuDetector/Options_4.png", "the X menu"},
        {"PokemonBDSP/MenuDetector/Home_False.png", ""},
        {"PokemonBDSP/MenuDetector/IntroBarry_False.png", ""},
        {"PokemonBDSP/MenuDetector/NotMenu_Bag.png", ""},
        {"PokemonBDSP/MenuDetector/NotMenu_Battle.png", "the battle menu"},
        {"PokemonBDSP/MenuDetector/OverworldOreburghMine_False.png", ""},
        {"PokemonBDSP/MenuDetector/OverworldSandgemMart_False.png", ""},
    };
    for (const SeenPicture& picture : PICTURES){
        database.add<Test_SeesExactly>(GameId::BRILLIANT_DIAMOND_SHINING_PEARL, picture.image, picture.words);
    }
    const SeenPicture FOLDERS[] = {
        {"PokemonBDSP/DexListDetector", "the list of the Pokedex"},
        {"PokemonBDSP/ItemWheelDetector", "the wheel of registered items"},
        {"PokemonBDSP/SummaryReader", ""},
    };
    for (const SeenPicture& folder : FOLDERS){
        database.add<Test_SeesFolder>(GameId::BRILLIANT_DIAMOND_SHINING_PEARL, folder.image, folder.words);
    }
}

void add_legends_arceus(UnitTestDatabase& database){
    const SeenPicture PICTURES[] = {
        {"PokemonLA/BattleMenuDetector/CoastlandsMidday_True.png", "the battle menu"},
        {"PokemonLA/BattleMenuDetector/CoastlandsSeaMidday_True.jpg", "the battle menu"},
        {"PokemonLA/BattlePokemonSwitchDetector/IngoBattle_1_True.png", "the choice of a Pokemon in a battle"},
        {"PokemonLA/BlackOutDetector/WinPowcxy/BlackOut_True.png", "the text after the player blacked out"},
        {"PokemonLA/BlackOutDetector/macOS_bright/BlackOut1_True.png", "the text after the player blacked out"},
        {"PokemonLA/BlackOutDetector/macOS_bright/BlackOut2_True.png", "the text after the player blacked out"},
        {"PokemonLA/BlackOutDetector/macOS_bright/Coastlands_False.png", ""},
        {"PokemonLA/BlackOutDetector/macOS_bright/Fieldlands_False.jpg", ""},
        {"PokemonLA/BlackOutDetector/macOS_bright/Mirelands_False.png", ""},
        {"PokemonLA/BlackOutDetector/macOS_bright/Village_False.png", ""},
        {"PokemonLA/DialogueYellowArrowDetector/WinMyPin/ProfessorNight_True.png", "a light dialog box"},
        {"PokemonLA/DialogueYellowArrowDetector/WinShadowCast/ProfessorNight_True.png", "a light dialog box"},
        {"PokemonLA/DialogueYellowArrowDetector/macOS_bright/MirelandsMai_True.png", "a dark dialog box"},
        {"PokemonLA/EventDialogDetector/French_Fieldlands_720P_True.jpeg", "a dark dialog box"},
        {"PokemonLA/EventDialogDetector/WinShadowCast/Icelands_True.png", "a dark dialog box"},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/Avalugg_1_False.png", ""},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/Avalugg_2_False.png", ""},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/BrenDay_True.png", "a transparent dialog box"},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/BrenNight_True.png", "a transparent dialog box"},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/FieldlandsCoinDay_True.png", "a transparent dialog box"},
        {"PokemonLA/TransparentDialogueDetector/macOS_bright/WendyNight_True.png", "a transparent dialog box"},
    };
    for (const SeenPicture& picture : PICTURES){
        database.add<Test_SeesExactly>(GameId::LEGENDS_ARCEUS, picture.image, picture.words);
    }
    const SeenPicture FOLDERS[] = {
        {"PokemonLA/BattlePokemonSwitchDetector", "the choice of a Pokemon in a battle"},
        {"PokemonLA/DroppedItemsDetector", ""},
        {"PokemonLA/EventDialogDetector", "a dark dialog box"},
        {"PokemonLA/MMOQuestionMarkDetector", ""},
        {"PokemonLA/MapZoomLevelReader", ""},
        {"PokemonLA/StatusInfoScreenDetector", ""},
    };
    for (const SeenPicture& folder : FOLDERS){
        database.add<Test_SeesFolder>(GameId::LEGENDS_ARCEUS, folder.image, folder.words);
    }
}

void add_scarlet_violet(UnitTestDatabase& database){
    const char* const MAP = "the map";
    const char* const FLY = "the map, with the question whether to fly there";
    const char* const DESTINATION = "the map, with the question whether to make this the destination";
    const char* const WORLD = "the minimap, so the player is out in the world";
    const char* const MOVES = "the moves of a battle";
    const char* const TERA = "the moves of a battle, with the Tera Orb ready";
    const SeenPicture PICTURES[] = {
        {"PokemonSV/DialogBoxDetector/French_True.png", "a dialog box"},
        {"PokemonSV/FastTravelDetector/fastTravel_blueberry2_True.png", WORLD},
        {"PokemonSV/FastTravelDetector/fastTravel_map2_blueberry_True.png", MAP},
        {"PokemonSV/MapDetector/PortoMarinada_True_False.png", MAP},
        {"PokemonSV/MapDetector/ZeroGate_True_True.png", MAP},
        {"PokemonSV/MapFlyMenuDetector/ABitOutsideSouthGate_True.png", FLY},
        {"PokemonSV/MapFlyMenuDetector/AtSouthGate_True.png", FLY},
        {"PokemonSV/MapFlyMenuDetector/FraKitakamiForest_False.png", DESTINATION},
        {"PokemonSV/MapFlyMenuDetector/FraKitakamiTown_True.png", FLY},
        {"PokemonSV/MapFlyMenuDetector/SouthGate_False.png", DESTINATION},
        {"PokemonSV/MapFlyMenuDetector/SouthGate_True.png", FLY},
        {"PokemonSV/MapFlyMenuDetector/WestOfSouthGate_False.png", DESTINATION},
        {"PokemonSV/OverworldDetector/ZeroGateDay_True.png", WORLD},
        {"PokemonSV/OverworldDetector/ZeroGateNight_True.png", WORLD},
        {"PokemonSV/PicnicDetector/macOS/Picinic_1_True.png", "a picnic and a dialog box"},
        {"PokemonSV/PicnicDetector/macOS/Picnic_0_True.png", "a picnic"},
        {"PokemonSV/TerastallizingDetector/720p_tera_eleTerrainOverlap2_True.png", TERA},
        {"PokemonSV/TerastallizingDetector/French_Already_Did_False.jpg", MOVES},
        {"PokemonSV/TerastallizingDetector/French_Not_Ready_False.jpg", MOVES},
        {"PokemonSV/TerastallizingDetector/French_True.jpg", TERA},
        {"PokemonSV/TerastallizingDetector/tera_eleTerrainOverlap_Sandstorm_True.png", TERA},
        {"PokemonSV/TerastallizingDetector/tera_eleTerrainOverlap1_False.png", MOVES},
        {"PokemonSV/TerastallizingDetector/tera_eleTerrainOverlap2_False.png", MOVES},
    };
    for (const SeenPicture& picture : PICTURES){
        database.add<Test_SeesExactly>(GameId::SCARLET_VIOLET, picture.image, picture.words);
    }
    const SeenPicture FOLDERS[] = {
        {"PokemonSV/BlueberryPoints", ""},
        {"PokemonSV/BoxBottomButtonDetector", ""},
        {"PokemonSV/BoxPartyEggDetector", ""},
        {"PokemonSV/BoxPokemonInfoDetector", ""},
        {"PokemonSV/DestinationMarkerDetector", WORLD},
        {"PokemonSV/ItemPrinterJobsDetector", ""},
        {"PokemonSV/MapDetector", MAP},
        {"PokemonSV/MapPokeCenterIconDetector", MAP},
        {"PokemonSV/OverworldDetector", WORLD},
        {"PokemonSV/RecentlyBattledDetector", ""},
        {"PokemonSV/SandwichHandDetector", ""},
        {"PokemonSV/SandwichIngredientReader", ""},
        {"PokemonSV/SandwichIngredientsDetector", ""},
        {"PokemonSV/SandwichRecipeDetector", ""},
        {"PokemonSV/TeraSilhouetteReader", ""},
        {"PokemonSV/TeraTypeReader", ""},
    };
    for (const SeenPicture& folder : FOLDERS){
        database.add<Test_SeesFolder>(GameId::SCARLET_VIOLET, folder.image, folder.words);
    }
}


}


void add_tests_Sees(UnitTestDatabase& database){
    database.add<Test_LegendsZaWords>();
    database.add<Test_ConsoleDifferences>();
    database.add<Test_ScreenLine>();
    database.add<Test_Tries>();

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

    //  A game without readers.
    database.add<Test_SeesNothing>("PokemonLZA/MainMenuDetector/mac_main_menu_True.png", GameId::POKOPIA);
    database.add<Test_SeesNothing>("PokemonLZA/FlatWhiteDialogDetector/chao_fossil_True.png", GameId::OTHER_GAMES);

    //  The other games with readers, in all their stored pictures.
    add_sword_shield(database);
    add_brilliant_diamond_shining_pearl(database);
    add_legends_arceus(database);
    add_scarlet_violet(database);
}


}
}
}
