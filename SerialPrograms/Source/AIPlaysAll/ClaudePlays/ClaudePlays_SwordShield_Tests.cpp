/*  AIPlaysAll AI Plays: tests of the tools for Sword and Shield
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Without the game: what the tools take and refuse, what they make of what
 *  the game says, and what they see in the pictures of the Story program's
 *  readers. (The routines themselves need the game.)
 *
 */

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Pokemon/Resources/Pokemon_PokeballNames.h"
#include "Tests/ImageUnitTest.h"
#include "ClaudePlays_SwordShield.h"
#include "ClaudePlays_ToolTests.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

using SwordShield::Shows;


class Test_SwordShieldTools : public UnitTest{
public:
    Test_SwordShieldTools()
        : UnitTest("AIPlaysAll::ClaudePlays Sword and Shield - what the tools take")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::vector<std::string>& known = Pokemon::POKEBALL_SLUGS();
        for (const std::string& ball : SwordShield::balls()){
            if (ball == "master-ball" || std::find(known.begin(), known.end(), ball) == known.end()){
                return "the ball " + ball;
            }
        }

        const ToolCase cases[] = {
            {"fight", R"({"moves":[1]})", true},
            {"fight", R"({"moves":[4,2,2,1],"dynamax":true,"send_next":false,"max_turns":3})", true},
            {"fight", R"({"moves":[2],"max_turns":1000})", true},
            {"fight", R"({"moves":[5]})", false},
            {"fight", R"({"moves":[0]})", false},
            {"fight", R"({"moves":["Ember"]})", false},
            {"fight", R"({"moves":[]})", false},
            {"fight", "{}", false},
            {"run_away", "{}", true},
            {"catch_pokemon", R"({"ball":"great-ball","max_balls":3})", true},
            {"catch_pokemon", R"({"ball":"master-ball"})", false},
            {"catch_pokemon", R"({"ball":"Master Ball"})", false},
            {"catch_pokemon", "{}", false},
            {"next_text", "{}", true},
            {"next_text", R"({"max_texts":100000})", true},
            {"close_menus", "{}", true},
            {"heal_at_pokemon_center", "{}", true},
            {"walk", R"({"direction":"up-right","seconds":20})", true},
            {"walk", R"({"direction":" Down ","seconds":100000})", true},
            {"walk", R"({"direction":"up","seconds":0,"wild_area":true,"turn_camera":-90})", true},
            {"walk", R"({"direction":"north"})", false},
            {"walk", "{}", false},
        };
        const std::string failure = tool_cases_failure(
            GameId::SWORD_SHIELD, std::vector<ToolCase>(std::begin(cases), std::end(cases))
        );
        if (!failure.empty()){
            return failure;
        }
        return true;
    }
};


class Test_SwordShieldWords : public UnitTest{
public:
    Test_SwordShieldWords()
        : UnitTest("AIPlaysAll::ClaudePlays Sword and Shield - what the game asks")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace SwordShield;
        if (degrees_of("up") != 0. || degrees_of("right") != 90. || degrees_of("down-left") != 225. ||
            degrees_of("up-left") != 315. || degrees_of("north") || degrees_of("")
        ){
            return "the directions";
        }

        const struct{
            const char* text;
            BattleQuestion asks;
        } QUESTIONS[] = {
            {"Hop is about to send in Corvisquire. Will you switch your Pokemon?", BattleQuestion::CHANGE},
            {"Will you switch your Pok\xc3\xa9mon?", BattleQuestion::CHANGE},
            {"Use next Pok\xc3\xa9mon?", BattleQuestion::NEXT},
            //  These the AI answers.
            {"Should another move be forgotten and replaced with Double Kick?", BattleQuestion::OTHER},
            {"Stop trying to teach Double Kick?", BattleQuestion::OTHER},
            {"Do you want to forfeit the match and quit now?", BattleQuestion::OTHER},
            {"Would you like to switch it with a Pokemon in your party?", BattleQuestion::OTHER},
            {"", BattleQuestion::OTHER},
        };
        for (const auto& question : QUESTIONS){
            if (battle_question(question.text) != question.asks){
                return std::string("the question ") + question.text;
            }
        }

        if (!asks_to_heal("Would you like to rest your Pokemon?") || !asks_to_heal("Shall we heal your Pokemon?") ||
            asks_to_heal("Would you like to buy a Repel?") || asks_to_heal("Do you want to register your League Card?") ||
            asks_to_heal("Are you interested in the Battle Tower?") || asks_to_heal("")
        ){
            return "the question of the nurse";
        }
        if (!says_no_running("No! There's no running from a Trainer battle!") || says_no_running("You couldn't get away!")){
            return "a trainer";
        }
        return true;
    }
};


//  A picture: what the tools take it for, and whether A may be pressed on it
//  without reading what it says.
class Test_SwordShieldShows : public ImageUnitTest{
public:
    Test_SwordShieldShows(const std::string& image, Shows shows, bool asks_nothing)
        : ImageUnitTest("ClaudePlays::SwordShieldShows - " + image, {"PokemonSwSh/" + image})
        , m_shows(shows)
        , m_asks_nothing(asks_nothing)
    {}
private:
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&,
        const std::vector<ImageRGB32>& images
    ) const override{
        const Shows shows = SwordShield::what_shows(images[0]);
        if (shows != m_shows){
            return "Expected " + std::to_string((int)m_shows) + ", received " + std::to_string((int)shows) + ".";
        }
        if (SwordShield::asks_nothing(images[0]) != m_asks_nothing){
            return m_asks_nothing ? "A is not free on it." : "A is free on it.";
        }
        return true;
    }
    const Shows m_shows;
    const bool m_asks_nothing;
};


}   //  namespace


void add_tests_SwordShield(UnitTestDatabase& database){
    database.add<Test_SwordShieldTools>();
    database.add<Test_SwordShieldWords>();

    const struct{
        const char* image;
        Shows shows;
        bool asks_nothing;
    } PICTURES[] = {
        //  A is free: the player can walk, the battle menu, and a text that waits.
        {"AutoStoryScreens/y_comm/free-white-glow.jpg", Shows::WALKS, true},
        {"AutoStoryScreens/y_comm/free-wild-area-grass.jpg", Shows::WALKS, true},
        {"YCommIconDetector/Front_Door_True.png", Shows::WALKS, true},
        {"YCommIconDetector/macOS_bright/Nursery_True.png", Shows::WALKS, true},
        {"AutoStoryScreens/menus/battle-menu.jpg", Shows::BATTLE_MENU, true},
        {"AutoStoryScreens/y_comm/not-battle-menu.jpg", Shows::BATTLE_MENU, true},
        {"MaxLair_BattleMenuDetector/MyPin_Q6g_BattleMenuDA_True.jpg", Shows::BATTLE_MENU, true},
        {"AutoStoryScreens/menus/white-dialog.jpg", Shows::TEXT, true},
        {"AutoStoryScreens/menus/uniform-number-dialog.jpg", Shows::TEXT, true},
        {"YCommIconDetector/macOS_bright/Nursery_False.png", Shows::TEXT, true},

        //  Questions.
        {"AutoStoryScreens/menus/station-crown-tundra.jpg", Shows::QUESTION, false},
        {"AutoStoryScreens/menus/station-crown-tundra-gate.jpg", Shows::QUESTION, false},
        {"RetrieveEggArrowFinder/JPN_True.png", Shows::QUESTION, false},
        {"RetrieveEggArrowFinder/macOS_bright/Take_Egg_True.png", Shows::QUESTION, false},
        {"AutoStoryScreens/menus/save-prompt.jpg", Shows::OTHER, false},
        {"AutoStoryScreens/menus/saving.jpg", Shows::OTHER, false},
        {"AutoStoryScreens/menus/new_game_confirm.jpg", Shows::OTHER, false},

        //  Menus.
        {"AutoStoryScreens/menus/main-menu.jpg", Shows::MAIN_MENU, false},
        {"AutoStoryScreens/menus/menu-on-options.jpg", Shows::MAIN_MENU, false},
        {"AutoStoryScreens/menus/options-top.jpg", Shows::OTHER, false},
        {"AutoStoryScreens/menus/options-mid.jpg", Shows::OTHER, false},
        {"AutoStoryScreens/y_comm/not-town-map.jpg", Shows::OTHER, false},
        {"PartyMenuDetector/party-menu-1.png", Shows::PARTY, false},

        //  Nothing to go by.
        {"AutoStoryScreens/menus/door-iris-wipe.jpg", Shows::FADE, false},
        {"AutoStoryScreens/y_comm/not-white-fade.jpg", Shows::OTHER, false},
        {"AutoStoryScreens/menus/living-room.jpg", Shows::OTHER, false},
    };
    for (const auto& picture : PICTURES){
        database.add<Test_SwordShieldShows>(picture.image, picture.shows, picture.asks_nothing);
    }
}


}
}
}
