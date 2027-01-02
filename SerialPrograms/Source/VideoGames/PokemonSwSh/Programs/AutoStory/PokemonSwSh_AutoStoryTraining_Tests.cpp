/*  PokemonSwSh AutoStory: tests: training
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonSwSh_AutoStoryPartyScreen.h"
#include "PokemonSwSh_AutoStoryTraining.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


namespace{


//
//  A game with grass
//

//  A wild Pokemon comes after some time in the grass, never the same.
class GrassGame : public MadeUpGame{
public:
    GrassGame(CancellableScope& scope)
        : MadeUpGame(scope)
    {
        lead_level = 68;
        battle_over = [this](bool lost){
            if (lost){
                return;
            }
            won++;
            if (won % battles_for_a_level == 0){
                lead_level++;
            }
            lead_hp = std::max(0.0, lead_hp - hp_of_a_battle);
        };
    }

    //  Around the place that the legs into it lead to.
    double grass_x = 0;
    double grass_y = 1500;
    double grass_size = 2200;
    //  How long until the next one, in milliseconds of walking, over and over.
    std::vector<double> gaps = {500, 1700, 300, 2600, 900, 200, 1300};
    size_t pokemon = 1000;

    size_t battles_for_a_level = 4;
    double hp_of_a_battle = 0;
    //  Turns of each battle. 0: one or two.
    size_t long_battles = 0;
    //  The level is read so much too low after these numbers of battles.
    size_t levels_too_low = 10;
    std::vector<size_t> misread_after;
    //  Times the timeouts.
    int slow = 1;

    size_t met = 0;
    size_t won = 0;
    //  The farthest from the middle of the grass.
    double farthest = 0;

    virtual std::optional<size_t> read_lead_level() override{
        std::optional<size_t> ret = MadeUpGame::read_lead_level();
        if (ret && std::find(misread_after.begin(), misread_after.end(), won) != misread_after.end()){
            *ret -= levels_too_low;
        }
        return ret;
    }
    virtual Milliseconds fitted_timeout(Milliseconds timeout) override{
        return timeout * slow;
    }

    bool in_grass() const{
        return std::hypot(x - grass_x, y - grass_y) <= grass_size;
    }
    virtual bool hold_stick(
        double degrees, Milliseconds duration,
        const std::function<bool(const StoryWalkFrame& frame)>& stop
    ) override{
        constexpr Milliseconds STEP = 50ms;
        for (Milliseconds done = 0ms; done < duration; done += STEP){
            if (MadeUpGame::hold_stick(degrees, STEP, stop)){
                return true;
            }
            if (met > 0){
                farthest = std::max(farthest, std::hypot(x - grass_x, y - grass_y));
            }
            if (showing != Showing::WORLD || !in_grass()){
                continue;
            }
            m_walked += (double)STEP.count();
            if (m_walked >= gaps[met % gaps.size()] && met < pokemon){
                m_walked = 0;
                met++;
                start_battle(long_battles > 0 ? long_battles : 1 + met % 2);
            }
        }
        return false;
    }

private:
    double m_walked = 0;
};

StoryTraining training_to(size_t level, size_t max_battles = 50){
    return StoryTraining{
        .level = level,
        .max_battles = max_battles,
        .grass = {.enter = {.degrees = 0, .duration = 1500ms}, .sweep = {90, 270}},
    };
}
std::string state_of(const GrassGame& game, const StoryResult& result){
    return std::format(
        "{}; level {}, {} met, {} won, at ({:.0f}, {:.0f}), at most {:.0f} away: {}",
        text_of(result), game.lead_level, game.met, game.won, game.x, game.y, game.farthest,
        game.lines.empty() ? std::string() : game.lines.back()
    );
}


//
//  The step
//

UnitTestResult check_training(CancellableScope& scope){
    struct Case{
        const char* name;
        std::function<void(GrassGame& game, StoryTraining& training)> change;
        std::string code;
        size_t won;
        const char* says;
    };
    for (const Case& test : std::vector<Case>{
        //  Eight battles are two levels, and it looks after each third one.
        {"to the level", [](GrassGame&, StoryTraining&){}, "done", 9, "the level is reached"},
        {"the level is there", [](GrassGame& game, StoryTraining&){ game.lead_level = 70; }, "done", 0, "at level 70 already"},
        {"more than the level", [](GrassGame& game, StoryTraining&){ game.lead_level = 100; }, "done", 0, "at level 100 already"},
        {"battles run out", [](GrassGame&, StoryTraining& training){ training.max_battles = 5; }, "done", 5, "the last battle"},
        {"little HP", [](GrassGame& game, StoryTraining&){ game.hp_of_a_battle = 0.12; game.battles_for_a_level = 100; }, "done", 6, "little HP"},
        {"it fainted", [](GrassGame& game, StoryTraining&){ game.hp_of_a_battle = 0.4; }, "done", 3, "little HP"},
        {"no PP", [](GrassGame& game, StoryTraining&){ game.empty_move = 0; }, "done", 1, "no PP"},
        {"no level to read", [](GrassGame& game, StoryTraining&){ game.lead_level = 0; game.battles_for_a_level = 100; }, "done", 50, "level not read"},
        {"a wrong first look", [](GrassGame& game, StoryTraining&){ game.misread_after = {0}; }, "done", 9, "the level is reached"},
        {"a wrong look later", [](GrassGame& game, StoryTraining&){ game.misread_after = {3}; }, "done", 9, "the level is reached"},
        {"two wrong looks", [](GrassGame& game, StoryTraining&){ game.misread_after = {3, 6}; }, "done", 12, "the level is reached"},
        {"a slow console", [](GrassGame& game, StoryTraining& training){
            game.slow = 3;
            game.long_battles = 200;
            training.max_battles = 1;
        }, "done", 1, "the last battle"},
        {"no more Pokemon", [](GrassGame& game, StoryTraining&){ game.pokemon = 4; }, "done", 4, "no more wild Pokemon"},
        {"no Pokemon", [](GrassGame& game, StoryTraining&){ game.pokemon = 0; }, "no_battle", 0, ""},
        {"lost", [](GrassGame& game, StoryTraining&){ game.loses = true; }, "battle_lost", 0, ""},
    }){
        GrassGame game(scope);
        //  A lead whose moves are not known, as from 02.01 on.
        game.battle_plan = {.move = 0, .change_move = true};
        StoryTraining training = training_to(70);
        test.change(game, training);
        const StoryResult result = train_in_story_grass(game, training);
        const bool said = game.lines.empty() ? *test.says == 0 : game.lines.back().find(test.says) != std::string::npos;
        if (code_of(result) != test.code || game.won != test.won || !said || game.showing != Showing::WORLD ||
            game.last_taxi_bad != (test.code == "no_battle")
        ){
            return std::format("{}: {}", test.name, state_of(game, result));
        }
        //  Who has the level stays where they are.
        if (test.won == 0 && test.code == "done" && (game.met > 0 || game.x != 0 || game.y != 0)){
            return std::format("{}: it moved: {}", test.name, state_of(game, result));
        }
    }
    return true;
}

//  Many battles in a small patch, and the first of them on the way into it.
UnitTestResult check_stay_in_grass(CancellableScope& scope){
    for (const std::vector<double>& sweep : {std::vector<double>{90, 270}, {0, 180}, {0, 90, 180, 270}, {45, 225}}){
        for (const double first : {100.0, 700.0, 2000.0}){
            GrassGame game(scope);
            game.gaps.front() = first;
            game.battles_for_a_level = 1000;
            StoryTraining training = training_to(100, 60);
            training.grass.sweep = sweep;
            const StoryResult result = train_in_story_grass(game, training);
            if (result || game.won != 60 || !game.in_grass() || game.farthest > 1700){
                return std::format("{} directions from {}, first after {}: {}", sweep.size(), sweep[0], first, state_of(game, result));
            }
        }
    }
    return true;
}

//  The grass is not where the step says.
UnitTestResult check_find_grass(CancellableScope& scope){
    struct Place{
        double x, y, size;
    };
    for (const Place& place : {
        Place{0, 5000, 1200}, Place{3000, 1500, 1200}, Place{-3000, 1500, 1200}, Place{2600, 4000, 1000},
        Place{-2600, 4000, 1000}, Place{0, 6500, 1000}, Place{0, -1500, 1200},
    }){
        for (const double heading : {0.0, 90.0}){
            GrassGame game(scope);
            StoryTraining training = training_to(100, 20);
            training.grass.enter.degrees = heading;
            game.grass_x = heading == 0 ? place.x : place.y;
            game.grass_y = heading == 0 ? place.y : -place.x;
            game.grass_size = place.size;
            const StoryResult result = train_in_story_grass(game, training);
            if (result || game.won != 20 || !game.in_grass()){
                return std::format("({}, {}), heading {}: {}", place.x, place.y, heading, state_of(game, result));
            }
        }
    }
    return true;
}

UnitTestResult check_skip(CancellableScope& scope){
    for (const size_t level : std::vector<size_t>{0, 69, 70, 100}){
        GrassGame game(scope);
        game.lead_level = level;
        const StoryResult result = skip_if_story_level(game, 70, "heal_at_center");
        const std::string to = result && result->resume_at_action ? *result->resume_at_action : "";
        if (to != (level >= 70 ? "heal_at_center" : "") || (level < 70 && result) || game.showing != Showing::WORLD){
            return std::format("level {}: to \"{}\": {}", level, to, text_of(result));
        }
    }
    return true;
}

UnitTestResult check_look(CancellableScope& scope){
    GrassGame game(scope);
    //  The cursor of the menu is on another tile.
    game.tile = 8;
    if (look_at_story_lead_level(game) != 68 || game.showing != Showing::WORLD){
        return "the level is not seen";
    }
    game.lead_level = 0;
    if (look_at_story_lead_level(game) || game.showing != Showing::WORLD){
        return "a level that is not there is seen";
    }
    return true;
}


//
//  The list of the party
//

void put(ImageRGB32& frame, const ImageRGB32& piece, size_t at_x, size_t at_y){
    for (size_t y = 0; y < piece.height(); y++){
        for (size_t x = 0; x < piece.width(); x++){
            frame.pixel(at_x + x, at_y + y) = piece.pixel(x, y);
        }
    }
}

//  "307/307" and "Lv. 99" of a real picture: other levels are made of its digits.
UnitTestResult check_level(CancellableScope&){
    //  Nobody noted how it was captured. Its colors are those of a screenshot of the
    //  console, so the ones of the capture cards are tried from there.
    const ImageRGB32 real = load_test_image_file(
        UNIT_TEST_RESOURCE_PATH() + "PokemonSwSh/PartyMenuDetector/party-menu-1.png",
        "PokemonSwSh/BoxGenderDetector/Switch/Claydol_3.jpg"
    );
    if (!real || real.width() != 1920 || real.height() != 1080){
        return "no picture";
    }
    constexpr size_t TOP = 248;
    constexpr size_t HEIGHT = 40;
    constexpr size_t WIDTH = 24;
    const ImageRGB32 digits[] = {
        real.sub_image(217, TOP, WIDTH, HEIGHT).copy(),   //  3
        real.sub_image(241, TOP, WIDTH, HEIGHT).copy(),   //  0
        real.sub_image(350, TOP, WIDTH, HEIGHT).copy(),   //  7
        real.sub_image(588, TOP, WIDTH, HEIGHT).copy(),   //  9
        real.sub_image(440, TOP, WIDTH, HEIGHT).copy(),   //  nothing
    };
    enum{ THREE, ZERO, SEVEN, NINE, NOTHING };
    struct Case{
        std::vector<int> digits;
        std::optional<size_t> level;
    };
    std::string wrong;
    for (const Case& test : std::vector<Case>{
        {{NINE, NINE}, 99}, {{SEVEN, THREE}, 73}, {{SEVEN, ZERO}, 70}, {{SEVEN, NINE}, 79}, {{NINE, SEVEN}, 97}, {{THREE, ZERO}, 30},
        {{SEVEN, NOTHING}, 7}, {{NOTHING, NOTHING}, std::nullopt},
        {{THREE, ZERO, ZERO}, std::nullopt},    //  There is no such level.
    }){
        ImageRGB32 frame = real.copy();
        for (size_t c = 0; c < test.digits.size(); c++){
            put(frame, digits[test.digits[c]], 588 + WIDTH * c, TOP);
        }
        for (const bool selected : {true, false}){
            if (!selected){
                //  Black on white, as the rows without the cursor are.
                for (size_t y = 245; y < 296; y++){
                    for (size_t x = 222; x < 672; x++){
                        frame.pixel(x, y) ^= 0x00ffffff;
                    }
                }
            }
            const std::optional<size_t> level = read_story_lead_level(frame);
            if (level != test.level){
                wrong += std::format(
                    "{}{}: {}\n", test.level ? std::to_string(*test.level) : "nothing", selected ? "" : " on white",
                    level ? std::to_string(*level) : "nothing"
                );
            }
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


}   //  namespace


void add_tests_AutoStoryTraining(UnitTestDatabase& database){
    database.add<Test>("training in the grass", check_training);
    database.add<Test>("training: staying in the grass", check_stay_in_grass);
    database.add<Test>("training: finding the grass", check_find_grass);
    database.add<Test>("training: the level is there", check_skip);
    database.add<Test>("the level of the first one", check_look);
    database.add<Test>("the list of the party", check_level);
}



}
}
}
