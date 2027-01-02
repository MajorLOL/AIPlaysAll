/*  Pokemon LGPE AutoStory: tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The story plays a made-up Let's Go here (PokemonLGPE_AutoStory_MadeUpGame.h):
 *  the walks of the data, with walls, talks, battles, wild Pokemon and menus.
 *  There is no picture of the game in it.
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryEngine.h"
#include "PokemonLGPE_AutoStory.h"
#include "PokemonLGPE_AutoStoryConsoleBackend.h"
#include "PokemonLGPE_AutoStoryData.h"
#include "PokemonLGPE_AutoStoryPlan.h"
#include "PokemonLGPE_AutoStoryPlay.h"
#include "PokemonLGPE_AutoStoryRoute.h"
#include "PokemonLGPE_AutoStoryScreens.h"
#include "PokemonLGPE_AutoStory_MadeUpGame.h"
#include "PokemonLGPE_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{

namespace{


class Test : public UnitTest{
public:
    using Check = std::function<UnitTestResult(CancellableScope& scope)>;
    Test(const std::string& name, Check check)
        : UnitTest("PokemonLGPE::AutoStory - " + name)
        , m_check(std::move(check))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        return m_check(scope);
    }
private:
    Check m_check;
};


//
//  The data
//

std::vector<const WalkData*> all_walks(){
    std::vector<const WalkData*> ret;
    for (const SegmentData& segment : AutoStoryData::SEGMENTS){
        for (size_t c = 0; c < segment.count; c++){
            const WalkData* walk = segment.steps[c].walk;
            if (walk != nullptr && std::find(ret.begin(), ret.end(), walk) == ret.end()){
                ret.emplace_back(walk);
            }
        }
    }
    return ret;
}

UnitTestResult check_walks(CancellableScope&){
    const std::vector<const WalkData*> walks = all_walks();
    if (walks.size() < 15){
        return std::format("only {} walks", walks.size());
    }
    for (const WalkData* walk : walks){
        const Route& route = route_of(*walk);
        if (route.places().size() != walk->count || walk->count < 2){
            return std::format("{}: {} places", walk->name, walk->count);
        }
        for (size_t c = 1; c < walk->count; c++){
            const double step = (route.places()[c].at - route.places()[c - 1].at).length();
            if (step > 2.5){
                return std::format("{}: {:.1f} tiles between two places at {:.1f}", walk->name, step, route.along(c));
            }
        }
        for (const RoutePlace& place : route.places()){
            if (!place.view.has_ground()){
                return std::format("{}: an empty place", walk->name);
            }
        }
    }
    return true;
}

//  The player is found at the place where the picture is from, or not at all.
//  Where the walk looks alike in two places, such as in a tunnel, it is found by
//  who knows about where it was.
UnitTestResult check_places(CancellableScope&){
    for (const WalkData* walk : all_walks()){
        const Route& route = route_of(*walk);
        size_t tried = 0;
        size_t found = 0;
        for (size_t c = 0; c < route.places().size(); c += 4){
            const RoutePlace& place = route.places()[c];
            std::optional<RoutePosition> position = find_on_route(route, place.view);
            if (!position && c == 0){
                return std::string(walk->name) + ": its start is not found";
            }
            if (!position){
                RouteTracker tracker(route, route.along(c));
                tracker.update(place.view, {});
                position = tracker.position();
            }
            tried++;
            if (!position){
                continue;
            }
            found++;
            const double off = (position->at - place.at).length();
            if (off > 0.6){
                return std::format("{}: {:.1f} tiles off at {:.1f}", walk->name, off, route.along(c));
            }
        }
        if (found < tried){
            return std::format("{}: {} of {} places found", walk->name, found, tried);
        }
    }
    return true;
}


//  After a battle the player stands between two places that were measured, also in
//  a tunnel that looks alike every few tiles. So each place is looked for on a
//  walk that does not have it. It may be not found, as the player then looks
//  around, but seldom; and it must not be taken for another place.
UnitTestResult check_between_places(CancellableScope&){
    size_t tried = 0;
    size_t lost = 0;
    for (const WalkData* walk : all_walks()){
        const Route& route = route_of(*walk);
        for (size_t c = 2; c + 1 < route.places().size(); c++){
            if (route.along(c + 1) - route.along(c - 1) > 1.6){
                continue;
            }
            const RoutePlace& place = route.places()[c];
            std::vector<RoutePlace> others = route.places();
            others.erase(others.begin() + (ptrdiff_t)c);
            const Route without(std::move(others));
            RouteTracker tracker(without, without.nearest(place.at, route.along(c) - 1, route.along(c) + 1));
            tracker.update(place.view, {});
            tried++;
            if (!tracker.position()){
                lost++;
                continue;
            }
            const double off = (tracker.position()->at - place.at).length();
            if (off > 1.5){
                return std::format("{}: {:.1f} tiles off at {:.1f}", walk->name, off, route.along(c));
            }
        }
    }
    //  Twice as far apart as they are in play. The bare floors of Victory Road and the
    //  tall grass have the least to go by.
    if (tried < 100 || lost * 6 > tried){
        return std::format("{} of {} places lost", lost, tried);
    }
    return true;
}

//  A nurse or a scene is over once the player is seen at the start of a walk. That
//  has to be where the next walk starts, also if it is another one: with a third of
//  a tile between the two, one in four was not seen (Route 10, 2 January 2027).
UnitTestResult check_starts(CancellableScope&){
    size_t tried = 0;
    const WalkData* ended = nullptr;
    for (const SegmentData& segment : AutoStoryData::SEGMENTS){
        for (size_t c = 0; c < segment.count; c++){
            const StepData& step = segment.steps[c];
            if (ended != nullptr && step.type == StepType::WALK && step.walk != ended){
                tried++;
                RouteTracker tracker(route_of(*ended), 0);
                tracker.update(route_of(*step.walk).places().front().view, {});
                if (!tracker.position() || tracker.position()->at.length() > 0.25){
                    return std::format("{} does not start where {} does", step.walk->name, ended->name);
                }
            }
            //  A training too: what comes after it starts from the same grass.
            ended = step.type == StepType::HEAL || step.type == StepType::SCENE
                || step.type == StepType::CATCH || step.type == StepType::TRAIN || step.type == StepType::KINDS
                ? step.walk : nullptr;
        }
    }
    if (tried < 3){
        return std::format("only {} of them", tried);
    }
    return true;
}

UnitTestResult check_plan(CancellableScope&){
    const std::vector<Pokemon::StoryCheckpoint> checkpoints = load_lgpe_story({});
    if (checkpoints.empty() || !starts_new_game(checkpoints.front())){
        return "it does not begin with a new game";
    }
    std::string last;
    size_t badges = 0;
    for (const Pokemon::StoryCheckpoint& checkpoint : checkpoints){
        if (checkpoint.id <= last){
            return checkpoint.id + " comes after " + last;
        }
        last = checkpoint.id;
        if (checkpoint.id != checkpoints.front().id && starts_new_game(checkpoint)){
            return checkpoint.id + " makes a new game too";
        }
        if (badges_before(checkpoint.id) != badges){
            return std::format("{}: {} badges before it, not {}", checkpoint.id, badges_before(checkpoint.id), badges);
        }
        const std::string badge = badge_of(checkpoint.id);
        if (!badge.empty()){
            if (badges >= lgpe_story_badges().size() || lgpe_story_badges()[badges] != badge){
                return checkpoint.id + " wins " + badge + " too early or too late";
            }
            badges++;
        }
    }
    if (badges == 0){
        return "it wins no badge";
    }
    if (SingleSwitchProgramWrapper<AutoStory>().description().find("through " + last + ")") == std::string::npos){
        return "the text of the program does not say that it ends with " + last;
    }
    for (const SegmentData& segment : AutoStoryData::SEGMENTS){
        for (size_t c = 0; c < segment.count; c++){
            const StepData& step = segment.steps[c];
            if (step.type == StepType::FLY && !square_of_town(step.text)){
                return std::format("{}: nobody knows where {} is on the map", segment.id, step.text);
            }
        }
    }
    return true;
}

UnitTestResult check_names(CancellableScope&){
    for (const char* good : {"Red", "Trace", "ab", "A"}){
        if (!why_no_story_name(good).empty()){
            return std::string(good) + ": " + why_no_story_name(good);
        }
    }
    for (const char* bad : {"", " ", "ABCDEFGHIJKLMNOPQRST", "\xe3\x82\xb5\xe3\x83\x88\xe3\x82\xb7"}){
        if (why_no_story_name(bad).empty()){
            return std::string("this name is no good: ") + bad;
        }
    }
    return true;
}


//
//  The made-up game
//

struct Played{
    std::optional<Pokemon::CheckpointFailure> failure;
    size_t reloads = 0;
};
Played play(MadeUpLetsGo& game, const std::string& from, const std::string& to, size_t attempts = 2){
    StoryPlayer player(game);
    LgpeStoryHooks hooks;
    hooks.player = &player;
    hooks.start_game = [&]() -> StoryResult{
        game.start_new_game();
        return std::nullopt;
    };
    hooks.new_game = {.language = 2, .player = "Red", .rival = "Trace"};
    std::vector<Pokemon::StoryCheckpoint> checkpoints = load_lgpe_story(hooks);
    size_t first = 0;
    size_t last = 0;
    for (size_t c = 0; c < checkpoints.size(); c++){
        first = checkpoints[c].id == from ? c : first;
        last = checkpoints[c].id == to ? c : last;
    }

    Played ret;
    Pokemon::StoryGame story;
    story.attempts_per_checkpoint = attempts;
    story.save = [&](Pokemon::StoryBackend&, const Pokemon::StoryCheckpoint&){
        return player.save();
    };
    story.reload = [&](Pokemon::StoryBackend&, const Pokemon::StoryCheckpoint&) -> std::optional<std::string>{
        ret.reloads++;
        if (!game.load_save()){
            return std::nullopt;
        }
        player.loaded();
        const std::string next = checkpoint_after_load(game.checkpoint(), player.needs_training(), player.needs_kinds());
        if (next != game.checkpoint()){
            //  The same place, and another way from there.
            game.start_at(next);
        }
        return next;
    };
    Pokemon::RunState state;
    ret.failure = run_checkpoints(
        game, std::span<Pokemon::StoryCheckpoint>(checkpoints).subspan(first, last + 1 - first), story, state
    );
    return ret;
}
std::string text_of(const Pokemon::CheckpointFailure& failure){
    return failure.checkpoint_id + ": " + failure.failure.code + ": " + failure.failure.detail;
}

struct Part{
    const char* name;
    const char* from;
    const char* to;
    //  Where the player is after it.
    const char* next;
    uint32_t seed;
};
constexpr Part PARTS[] = {
    {"a new game",                  "00.01", "00.02", "01.01", 1},
    {"to Viridian City and back",   "01.01", "01.02", "01.03", 2},
    {"through Viridian Forest",     "01.03", "01.03", "01.04", 3},
    {"the catches of Route 2",      "01.04", "01.04", "01.05", 4},
    {"Brock",                       "01.05", "01.06", "02.01", 5},
    {"over Route 3",                "02.01", "02.01", "02.02", 6},
    {"into Mt. Moon",               "02.02", "02.03", "02.04", 7},
    {"two against two",             "02.04", "02.05", "03.01", 8},
    {"to Cerulean City",            "03.01", "03.01", "03.02", 9},
    {"Misty",                       "03.02", "03.02", "04.01", 10},
    {"the rival and Nugget Bridge", "04.01", "04.02", "04.03", 11},
    {"Bill",                        "04.03", "04.04", "05.01", 12},
    {"the Underground Path",        "05.01", "05.01", "05.02", 13},
    {"to Vermilion City",           "05.02", "05.02", "05.03", 14},
    {"the S.S. Anne",               "05.03", "05.04", "06.01", 15},
    {"Lt. Surge",                   "06.01", "06.02", "06.03", 16},
    {"Diglett's Cave",              "06.03", "06.03", "07.01", 17},
    {"ten kinds",                   "07.01", "07.01", "07.02", 20},
    {"Light Up",                    "07.02", "07.02", "07.03", 18},
    {"to Route 10",                 "07.03", "07.03", "07.04", 19},
    {"the grass of Route 10",       "07.04", "07.04", "07.05", 21},
    {"Rock Tunnel",                 "07.05", "07.05", "08.01", 22},
    {"the Pokemon Tower",           "08.01", "08.01", "08.02", 23},
    {"to Celadon City",             "08.02", "08.02", "08.03", 24},
    {"the grass of Route 7",        "08.03", "08.03", "09.01", 25},
    {"the Lift Key",                "09.01", "09.01", "09.02", 26},
    {"Giovanni",                    "09.03", "09.03", "10.01", 27},
    {"Mr. Fuji",                    "10.01", "10.02", "11.01", 28},
    {"Erika",                       "11.01", "11.03", "12.01", 29},
    {"Saffron City",                "12.01", "12.01", "12.02", 30},
    {"Blue",                        "12.02", "12.03", "12.04", 31},
    {"Silph Co.",                   "12.04", "12.05", "13.01", 32},
    {"Snorlax",                     "13.01", "13.01", "13.02", 33},
    {"Fuchsia City",                "13.02", "13.03", "14.01", 34},
    {"Great Balls",                 "14.01", "14.01", "14.02", 35},
    {"Sabrina",                     "14.03", "14.03", "15.01", 36},
    {"over the sea",                "15.01", "15.01", "15.02", 37},
    {"the Secret Key",              "15.02", "15.02", "15.03", 38},
    {"Blaine",                      "15.04", "15.04", "16.01", 40},
    {"kinds in the Pokemon Tower",  "16.02", "16.02", "16.03", 39},
    {"kinds on the sea",            "16.06", "16.06", "16.07", 41},
    {"Koga",                        "16.08", "16.09", "17.01", 42},
    {"the Mega Stones",             "17.01", "17.01", "17.02", 43},
    {"Giovanni in Viridian City",   "17.03", "17.03", "18.01", 44},
    {"to Victory Road",             "18.01", "18.02", "18.03", 45},
    {"the blocks of Victory Road",  "18.03", "18.05", "18.06", 46},
    {"to Indigo Plateau",           "18.06", "18.07", "19.01", 47},
    {"the Pokemon League",          "19.01", "19.02", "19.02", 48},
};
UnitTestResult check_part(const Part& part, CancellableScope& scope){
    MadeUpLetsGo::Settings settings;
    settings.seed = part.seed;
    settings.throw_way = part.seed % LgpeStoryBackend::THROW_WAYS;
    settings.speed = 3.2 + 0.3 * (part.seed % 7);
    settings.eevee = part.seed % 2 == 0;
    settings.starts_on_back = part.seed % 4 == 0;
    const std::string from = part.from;
    //  A fast and a slow computer: all of them fast takes GitHub minutes more. The
    //  arrows on a floor need a fast one.
    const bool arrows = from == "09.01" || from == "09.03" || from == "17.03";
    settings.picture_ms = arrows || part.seed % 4 == 1 ? 80 : 150;
    if (from > "16.07"){
        //  The gym of Koga asks for them.
        settings.kinds = 50;
    }
    MadeUpLetsGo game(scope, settings);
    if (from != "00.01"){
        game.start_at(from);
    }
    const Played played = play(game, from, part.to);
    if (played.failure){
        return text_of(*played.failure);
    }
    if (game.checkpoint() != part.next){
        return "the player is in \"" + game.checkpoint() + "\"";
    }
    if (from == "00.01"){
        if (game.names() != std::vector<std::string>{"Red", "Trace"}){
            return "the names are not right";
        }
        if (!game.options_set()){
            return "the options are not set";
        }
    }
    size_t nurses = 0;
    bool lesson = false;
    bool second_lesson = false;
    size_t battles_of_two = 0;
    size_t flights = 0;
    size_t quizzes = 0;
    for (const SegmentData& segment : AutoStoryData::SEGMENTS){
        for (size_t c = 0; c < segment.count && from <= segment.id && std::string(part.to) >= segment.id; c++){
            const StepData& step = segment.steps[c];
            nurses += step.type == StepType::HEAL
                || (step.type == StepType::SCENE && std::string(step.label).find("heals the party") != std::string::npos) ? 1 : 0;
            if (step.type == StepType::LESSON){
                (std::string(step.text) == "grass" ? second_lesson : lesson) = true;
            }
            flights += step.type == StepType::FLY ? 1 : 0;
            quizzes += std::string(step.text) == "quiz" ? 1 : 0;
            battles_of_two += std::string(step.label).find("double battle") != std::string::npos ? 1 : 0;
        }
    }
    if (game.knows_lesson() != lesson){
        return lesson ? "the partner did not learn the move of the teacher" : "the partner learnt a move without a teacher";
    }
    if (game.knows_move_against_grass() != second_lesson){
        return second_lesson ? "the partner did not learn the move of the second teacher" : "the partner learnt a move without the second teacher";
    }
    if (game.showed_nothing() != 0){
        return std::format("closed the page of the party {} times, for somebody who wants to see a Pokemon", game.showed_nothing());
    }
    if (game.quiz_questions() != 5 * quizzes || game.wrong_answers() > 0){
        return std::format("{} questions of a quiz, and {} wrong answers", game.quiz_questions(), game.wrong_answers());
    }
    if (game.battles_of_two() != battles_of_two){
        return std::format("{} battles of two against two, not {}", game.battles_of_two(), battles_of_two);
    }
    if (game.healed() != nurses){
        return std::format("healed {} times, not {}", game.healed(), nurses);
    }
    if (game.flights() != flights || game.wrong_flights() > 0){
        return std::format("{} flights, not {}, and {} of them to another town", game.flights(), flights, game.wrong_flights());
    }
    if (game.wrong_tiles() > 0 || game.wrong_floors() > 0){
        return std::format("{} times beside the arrows on the floor, {} times to another floor", game.wrong_tiles(), game.wrong_floors());
    }
    if (game.wrong_pushes() > 0){
        return std::format("pushed a block {} times too far", game.wrong_pushes());
    }
    if (game.ended() != (std::string(part.next) == part.to)){
        return game.ended() ? "the credits came too early" : "the credits did not come";
    }
    return true;
}

//  A nurse who does not stand straight ahead of the door.
UnitTestResult check_nurse(CancellableScope& scope){
    const Route& outside = route_of(AutoStoryData::Route4_ToMtMoon);
    for (double nurse : {-0.8, -0.3, 0.3, 0.8}){
        MadeUpLetsGo::Settings settings;
        settings.nurse = nurse;
        MadeUpLetsGo game(scope, settings);
        game.start_at_step("02.01", StepType::HEAL);
        StoryPlayer player(game);
        if (const StoryResult failure = player.heal(outside)){
            return std::format("{:.1f} to the right: {}: {}", nurse, failure->code, failure->detail);
        }
        if (game.healed() != 1){
            return std::format("{:.1f} to the right: healed {} times", nurse, game.healed());
        }
    }
    return true;
}

//  The doors of a lift may open for the player, or only for an A.
UnitTestResult check_lift(CancellableScope& scope){
    struct Ride{
        const char* checkpoint;
        size_t skip;
        const WalkData& next;
        size_t row;
        bool from_end;
    };
    for (const Ride& ride : {
        Ride{"09.03", 0, AutoStoryData::HideoutB4F_ToJessie, 1, false},
        Ride{"09.03", 1, AutoStoryData::HideoutB1F_LiftToStairs, 0, false},
        Ride{"12.05", 0, AutoStoryData::Silph5F_ToArcher, 4, true},
        Ride{"12.05", 1, AutoStoryData::Silph1F_Out, 1, true},
    }){
        for (bool wants_a : {false, true}){
            MadeUpLetsGo::Settings settings;
            settings.lift_wants_a = wants_a;
            MadeUpLetsGo game(scope, settings);
            game.start_at_step(ride.checkpoint, StepType::LIFT, ride.skip);
            StoryPlayer player(game);
            if (const StoryResult failure = player.lift(route_of(ride.next), 0, ride.row, ride.from_end)){
                return std::format("{}, row {}{}: {}: {}", ride.checkpoint, ride.row, wants_a ? ", with an A" : "", failure->code, failure->detail);
            }
            if (game.wrong_floors() > 0){
                return std::format("{}, row {}{}: another floor", ride.checkpoint, ride.row, wants_a ? ", with an A" : "");
            }
        }
    }
    return true;
}

//  The partner flies to a town, wherever its map was left, and also where nothing
//  shows which icon the cursor is on.
UnitTestResult check_fly(CancellableScope& scope){
    for (bool light : {false, true}){
        for (size_t technique = 0; technique < 5; technique++){
            MadeUpLetsGo::Settings settings;
            settings.technique = technique;
            settings.light_partner = light;
            settings.eevee = technique % 2 == 1;
            MadeUpLetsGo game(scope, settings);
            game.start_at_step("10.02", StepType::FLY);
            StoryPlayer player(game);
            const std::string name = std::format("technique {}{}", technique, light ? ", on light ground" : "");
            if (const StoryResult failure = player.fly({.column = 16, .row = 6}, route_of(AutoStoryData::Lavender_SkyDashToTower))){
                return std::format("{}: {}: {}", name, failure->code, failure->detail);
            }
            if (game.flights() != 1 || game.wrong_flights() > 0){
                return std::format("{}: {} flights, {} to another town", name, game.flights(), game.wrong_flights());
            }
        }
    }
    //  A place without a town: nobody can fly there.
    MadeUpLetsGo game(scope, {});
    game.start_at_step("10.02", StepType::FLY);
    StoryPlayer player(game);
    const StoryResult failure = player.fly({.column = 12, .row = 9}, route_of(AutoStoryData::Lavender_SkyDashToTower));
    if (!failure || failure->code != "no_flight" || game.flights() > 0){
        return std::format("to the sea: {}, {} flights", failure ? failure->code : "it flew", game.flights());
    }
    return true;
}

//  The floor of a gym looks alike every few tiles: the player still sees that the
//  scene is over, and where the walk after it begins.
UnitTestResult check_scene_end(CancellableScope& scope){
    //  The player stands a bit aside in each: nobody saw the start of the walk there
    //  (2 January 2027).
    for (uint32_t seed : {8u, 13u, 18u, 21u, 23u}){
        MadeUpLetsGo::Settings settings;
        settings.seed = seed;
        MadeUpLetsGo game(scope, settings);
        game.start_at_step("06.02", StepType::SCENE, 4);
        StoryPlayer player(game);
        if (const StoryResult failure = player.scene(route_of(AutoStoryData::VermilionGym_ToSurge))){
            return std::format("seed {}: {}: {}", seed, failure->code, failure->detail);
        }
    }
    return true;
}

//  A tunnel looks alike every few tiles, and the player is not where the program
//  thinks (2 January 2027: it stood still there until it gave up).
UnitTestResult check_wrong_place(CancellableScope& scope){
    for (double along : {7., 30., 55., 90.}){
        MadeUpLetsGo game(scope, {});
        game.start_at_step("08.02", StepType::WALK, 5);
        game.carry_player(along);
        StoryPlayer player(game);
        if (const StoryResult failure = player.walk(
            route_of(AutoStoryData::Underground_EastWest), WalkEnd::DOOR,
            std::nullopt, &route_of(AutoStoryData::Underground7_ToDoor)
        )){
            return std::format("{} tiles along the walk: {}: {}", along, failure->code, failure->detail);
        }
    }
    return true;
}

//  The teacher in Cerulean City: one move for Pikachu, three for Eevee, or none.
//  The one in Celadon City has those too, and one or two more.
UnitTestResult check_lesson(CancellableScope& scope){
    struct Case{
        const char* name;
        bool eevee;
        bool no_lesson;
        bool second = false;
    };
    for (const Case& c : {
        Case{"Pikachu", false, false}, Case{"Eevee", true, false}, Case{"nothing to learn", false, true},
        Case{"Pikachu in Celadon City", false, false, true}, Case{"Eevee in Celadon City", true, false, true},
        Case{"nothing to learn in Celadon City", true, true, true},
    }){
        MadeUpLetsGo::Settings settings;
        settings.eevee = c.eevee;
        settings.no_lesson = c.no_lesson;
        MadeUpLetsGo game(scope, settings);
        game.start_at_step(c.second ? "11.01" : "03.01", StepType::LESSON);
        StoryPlayer player(game);
        if (const StoryResult failure = player.lesson(
            70, c.second ? StoryPlayer::MoveKind::AGAINST_GRASS : StoryPlayer::MoveKind::ELECTRIC
        )){
            return std::format("{}: {}: {}", c.name, failure->code, failure->detail);
        }
        if (c.second ? game.knows_lesson() : game.knows_move_against_grass()){
            return std::format("{}: the partner learnt the move of the other teacher", c.name);
        }
        if ((c.second ? game.knows_move_against_grass() : game.knows_lesson()) == c.no_lesson){
            return std::format("{}: the partner {} the move", c.name, c.no_lesson ? "knows" : "does not know");
        }
    }
    return true;
}

UnitTestResult check_has_save(CancellableScope& scope){
    MadeUpLetsGo::Settings settings;
    settings.has_save = true;
    MadeUpLetsGo game(scope, settings);
    const Played played = play(game, "00.01", "00.02");
    if (!played.failure){
        return "it made a new game over a save";
    }
    if (game.saves() != 0){
        return "it saved over the save";
    }
    if (played.reloads != 0){
        return "it tried it again";
    }
    return true;
}

//  A text in front of something that is nearly as white as its box: the floor of
//  the lab, the pavement of a city, the counter of a Pokemon Center.
class LightScreen{
public:
    LightScreen(double floor, double around)
        : m_image(480, 270)
    {
        for (size_t r = 0; r < m_image.height(); r++){
            for (size_t c = 0; c < m_image.width(); c++){
                const double wave = std::sin((double)c / 19) + std::sin((double)r / 9 + (double)c / 37);
                const bool counter = c > 90 && c < 390;
                const double value = (counter ? floor : around) + 4 * wave;
                m_image.pixel(c, r) = (uint32_t)Color((uint8_t)value, (uint8_t)value, (uint8_t)value);
            }
        }
    }
    LightScreen& box(double x, double y, double width, double height, Color color){
        if (y >= 1){
            return *this;
        }
        const ImageFloatBox place(x, y, width, std::min(height, 1 - y));
        const ImagePixelBox dots = floatbox_to_pixelbox(m_image.width(), m_image.height(), place);
        for (size_t r = dots.min_y; r < dots.max_y; r++){
            for (size_t c = dots.min_x; c < dots.max_x; c++){
                m_image.pixel(c, r) = (uint32_t)color;
            }
        }
        return *this;
    }
    LightScreen& words(double x, double y){
        for (size_t c = 0; c < 15; c++){
            box(x + 0.02 * (double)c, y, 0.005, 0.030, Color(70, 70, 80));
        }
        return *this;
    }
    LightScreen& talk(){
        return box(0.195, 0.800, 0.610, 0.160, Color(244, 246, 243)).words(0.215, 0.840);
    }
    //  Its thin dark line, where the floor has the brightness of the box.
    LightScreen& talk_with_line(){
        return box(0.193, 0.792, 0.614, 0.192, Color(150, 155, 125)).box(0.196, 0.797, 0.608, 0.182, Color(246, 247, 244))
            .words(0.215, 0.840);
    }
    LightScreen& answers(){
        return box(0.840, 0.600, 0.110, 0.190, Color(244, 246, 243)).box(0.845, 0.625, 0.100, 0.060, Color(255, 245, 130));
    }
    //  A question of the quiz, with more answers.
    LightScreen& answers(size_t rows, size_t cursor){
        const double top = 0.702 - 0.0605 * (double)(rows - 1);
        return box(0.790, top - 0.012, 0.165, 0.784 - top, Color(250, 236, 90))
            .box(0.796, top, 0.147, 0.762 - top, Color(253, 253, 250))
            .box(0.796, top + 0.0605 * (double)cursor, 0.147, 0.060, Color(255, 250, 140))
            .words(0.815, top + 0.015);
    }
    //  What the player gets.
    LightScreen& present(){
        return box(0.195, 0.800, 0.610, 0.160, Color(214, 236, 226))
            .box(0.440, 0.800, 0.365, 0.060, Color(204, 242, 208))
            .box(0.680, 0.880, 0.125, 0.080, Color(214, 208, 245))
            .words(0.215, 0.840);
    }
    LightScreen& battle(){
        return box(0, 0.825, 0.750, 0.175, Color(232, 240, 246))
            .box(0.460, 0.825, 0.290, 0.070, Color(206, 244, 210))
            .words(0.010, 0.870);
    }
    //  The pavement of Vermilion City along the water: bricks, and stones with a
    //  wall below them and a white strip at the foot of that.
    LightScreen& quay(double down){
        return box(0, 0.740 + down, 1, 0.090, Color(205, 130, 82))
            .box(0, 0.830 + down, 1, 0.065, Color(225, 227, 228))
            .box(0, 0.895 + down, 1, 0.025, Color(130, 135, 142))
            .box(0, 0.920 + down, 1, 0.026, Color(251, 252, 253))
            .box(0, 0.946 + down, 1, 0.054, Color(60, 120, 190));
    }
    LightScreen& opponents(){
        return box(0.776, 0.745, 0.088, 0.095, Color(235, 120, 60)).box(0.889, 0.745, 0.088, 0.095, Color(235, 120, 60))
            .box(0.874, 0.780, 0.012, 0.035, Color(250, 250, 250));
    }
    //  "Which floor would you like to go to?", and the floors. The arrow moves to
    //  and fro.
    LightScreen& floors(size_t cursor, double arrow){
        for (size_t c = 0; c < (cursor < 3 ? 3u : 10u); c++){
            const double y = 0.099 + 0.084 * (double)c;
            box(0.620, y - 0.030, 0.325, 0.060, c == cursor ? Color(252, 246, 130) : Color(253, 253, 250));
        }
        const double y = 0.099 + 0.084 * (double)cursor;
        return box(0.600, y - 0.030, 0.050, 0.060, Color(110, 110, 110))
            .box(arrow, y - 0.020, 0.017, 0.040, Color(240, 240, 240))
            .box(0, 0.955, 1, 0.045, Color(252, 252, 252))
            .words(0.005, 0.965);
    }
    //  The menu of X. An icon is a white drawing on its color, and that of the
    //  cursor a drawing in its color on a light tile. What a new game does not have
    //  yet is a white drawing without a color.
    LightScreen& menu(size_t cursor, size_t locked = 0){
        struct Icon{
            double x;
            Color color;
            Color light;
        };
        const Icon icons[] = {
            {0.170, Color(238, 72, 62), Color(243, 212, 200)},
            {0.334, Color(244, 168, 48), Color(250, 238, 165)},
            {0.497, Color(62, 178, 82), Color(200, 238, 160)},
            {0.661, Color(48, 150, 230), Color(185, 232, 250)},
            {0.825, Color(128, 72, 222), Color(208, 198, 250)},
        };
        for (size_t c = 0; c < 5; c++){
            const Icon& icon = icons[c];
            const Color drawing = c == cursor ? icon.color : Color(250, 250, 250);
            if (c >= locked){
                box(icon.x - 0.045, 0.590, 0.090, 0.140, c == cursor ? icon.light : icon.color);
            }
            if (c != 3){
                box(icon.x - 0.026, 0.655, 0.014, 0.055, drawing);
            }
            box(icon.x + 0.004, 0.676, 0.036, 0.040, drawing);
        }
        return box(0, 0.955, 1, 0.045, Color(252, 252, 252));
    }
    LightScreen& options(size_t cursor, bool asks){
        box(0, 0, 1, 1, Color(200, 232, 80)).box(0.190, 0.030, 0.620, 0.175, Color(222, 250, 215))
            .box(0.650, 0.100, 0.160, 0.105, Color(219, 221, 251)).words(0.205, 0.060);
        for (size_t c = 0; c < 8; c++){
            const double y = 0.246 + 0.0833 * (double)c;
            box(0.195, y, 0.610, 0.060, c == cursor ? Color(248, 250, 120) : Color(254, 254, 252))
                .box(0.205, y + 0.015, 0.140, 0.030, Color(70, 70, 80));
        }
        if (asks){
            box(0.823, 0.227, 0.130, 0.155, Color(254, 254, 252)).box(0.828, 0.240, 0.120, 0.060, Color(254, 254, 143));
        }
        return *this;
    }
    //  The card of the player, and the two answers.
    LightScreen& save_page(size_t cursor){
        for (size_t c = 0; c < 2; c++){
            box(0.225, c == 0 ? 0.755 : 0.837, 0.550, 0.052, c == cursor ? Color(249, 240, 121) : Color(253, 253, 250))
                .box(0.410, c == 0 ? 0.768 : 0.850, 0.170, 0.026, Color(70, 70, 80));
        }
        return box(0.285, 0.025, 0.700, 0.670, Color(253, 253, 250))
            .box(0, 0.955, 1, 0.045, Color(252, 252, 252));
    }
    //  The first catch of the game: only its first row can be chosen.
    LightScreen& first_catch(){
        box(0, 0.620, 0.550, 0.380, Color(140, 205, 90));
        for (size_t c = 0; c < 4; c++){
            box(0.025, 0.667 + 0.0833 * (double)c, 0.170, 0.060, c == 0 ? Color(245, 175, 70) : Color(125, 145, 120));
        }
        return *this;
    }
    //  The panel with the name of a wild Pokemon.
    LightScreen& wild_panel(bool caught){
        box(0.790, 0.060, 0.205, 0.095, Color(50, 175, 150));
        return caught
            ? box(0.792, 0.066, 0.023, 0.054, Color(40, 110, 220)).box(0.797, 0.080, 0.013, 0.027, Color(250, 250, 250))
            : *this;
    }
    //  A Poke Mart: the card with the money, and its list or how many to buy.
    LightScreen& money(){
        return box(0, 0.955, 1, 0.045, Color(252, 252, 252)).box(0, 0.010, 0.255, 0.210, Color(254, 252, 225))
            .box(0.022, 0.040, 0.030, 0.055, Color(27, 66, 145));
    }
    LightScreen& shop(size_t cursor, const Color& color){
        money();
        for (size_t c = 0; c < 9; c++){
            box(0.578, 0.039 + 0.1033 * (double)c, 0.390, 0.072, c == cursor ? color : Color(249, 250, 249));
        }
        return *this;
    }
    LightScreen& amount(){
        return money().box(0, 0.350, 1, 0.290, Color(205, 222, 250));
    }
    //  The way back to the menu, in the corner.
    LightScreen& ball(){
        return box(0, 0.913, 0.078, 0.063, Color(55, 102, 228)).box(0.012, 0.936, 0.011, 0.018, Color(205, 230, 255));
    }
    LightScreen& moves(size_t cursor, size_t rows){
        for (size_t c = 0; c < rows; c++){
            const double y = 0.743 + 0.0705 * (double)c;
            box(0.715, y - 0.030, 0.205, 0.060, Color(160, 170, 165)).box(0.920, y - 0.030, 0.070, 0.060, Color(90, 95, 92))
                .box(0.935, y - 0.015, 0.006, 0.030, Color(240, 240, 240)).box(0.955, y - 0.015, 0.006, 0.030, Color(240, 240, 240));
        }
        const double y = 0.743 + 0.0705 * (double)cursor;
        return box(0.695, y - 0.028, 0.020, 0.056, Color(100, 110, 110)).box(0.697, y - 0.020, 0.016, 0.040, Color(250, 250, 250));
    }
    LightScreen& experience(){
        return box(0, 0.300, 1, 0.410, Color(215, 235, 225));
    }
    LightScreen& bonus(){
        return box(0.255, 0.300, 0.490, 0.400, Color(60, 215, 180)).box(0.290, 0.400, 0.420, 0.250, Color(150, 235, 210));
    }
    //  The partner above the icons of the menu of X, with the cursor left of it.
    LightScreen& above_the_icons(double arrow){
        return box(0.440, 0.280, 0.120, 0.180, Color(252, 220, 60)).box(arrow, 0.380, 0.018, 0.040, Color(240, 240, 240));
    }
    //  The partner up close, with what it can do on the right: Partner Play and
    //  Secret Techniques, or the five techniques.
    LightScreen& up_close(size_t cursor, size_t rows, double arrow){
        struct Icon{
            double y;
            Color color;
        };
        const std::vector<Icon> icons = rows == 2
            ? std::vector<Icon>{{0.2856, Color(30, 108, 242)}, {0.6140, Color(246, 110, 140)}}
            : std::vector<Icon>{
                {0.1105, Color(143, 186, 158)}, {0.293, Color(124, 210, 230)}, {0.475, Color(210, 240, 198)},
                {0.660, Color(210, 240, 198)}, {0.835, Color(238, 214, 120)},
            };
        box(0.330, 0.150, 0.300, 0.700, Color(250, 205, 70)).box(0, 0.955, 1, 0.045, Color(252, 252, 252));
        for (const Icon& icon : icons){
            box(0.905, icon.y - 0.040, 0.065, 0.080, icon.color);
        }
        if (rows == 2){
            box(0.955, 0.035, 0.026, 0.045, Color(238, 240, 236));
        }
        const double y = rows == 2 && cursor == 1 ? 0.651 : icons[cursor].y;
        return box(arrow, y - 0.020, 0.014, 0.040, Color(225, 225, 222));
    }
    LightScreen& map(StoryMapSquare square, bool can_fly){
        box(0, 0, 1, 1, Color(0, 158, 222)).box(0.020, 0.030, 0.600, 0.900, Color(44, 154, 234))
            .box(0.080, 0.100, 0.460, 0.800, Color(46, 164, 76)).box(0.220, 0.400, 0.110, 0.260, Color(66, 172, 246))
            .box(0, 0.955, 1, 0.045, Color(252, 252, 252));
        const double x = 0.0141 + 0.03125 * square.column;
        const double y = 0.05556 * square.row;
        for (double side : {-1., 1.}){
            for (double end : {-1., 1.}){
                box(x + side * 0.0155 - 0.0045, y + end * 0.0270 - 0.0110, 0.009, 0.022, Color(230, 130, 35));
            }
        }
        return can_fly ? box(0.818, 0.962, 0.016, 0.026, Color(220, 105, 135)) : *this;
    }
    LightScreen& flight(size_t cursor){
        box(0, 0.305, 1, 0.380, Color(192, 225, 240));
        for (size_t c = 0; c < 2; c++){
            box(0.225, c == 0 ? 0.507 : 0.590, 0.550, 0.054, c == cursor ? Color(252, 242, 122) : Color(250, 253, 250));
        }
        return *this;
    }
    LightScreen& partner(){
        return box(0.900, 0.820, 0.090, 0.130, Color(240, 245, 240)).box(0.928, 0.860, 0.026, 0.055, Color(235, 85, 120));
    }
    StoryScreen read() const{ return read_story_screen(m_image); }
private:
    ImageRGB32 m_image;
};

UnitTestResult check_light_floor(CancellableScope&){
    struct Case{
        const char* name;
        StoryScreen screen;
        StoryShows shows;
        bool battle;
    };
    const std::vector<Case> cases{
        {"a floor", LightScreen(206, 206).read(), StoryShows::OTHER, false},
        {"a floor with light on it", LightScreen(206, 206)
            .box(0.205, 0.800, 0.400, 0.160, Color(222, 222, 222))
            .box(0.605, 0.800, 0.200, 0.160, Color(246, 246, 246)).read(), StoryShows::OTHER, false},
        {"a text", LightScreen(206, 206).talk().read(), StoryShows::TEXT, false},
        {"a text at a counter", LightScreen(222, 120).talk().read(), StoryShows::TEXT, false},
        {"a text on a white floor", LightScreen(240, 175).talk_with_line().read(), StoryShows::TEXT, false},
        {"a question", LightScreen(206, 206).talk().answers().read(), StoryShows::CHOICE, false},
        {"a present", LightScreen(224, 224).present().read(), StoryShows::TEXT, false},
        {"a battle", LightScreen(206, 206).battle().read(), StoryShows::TEXT, true},
        {"a battle on dark ground", LightScreen(110, 110).battle().read(), StoryShows::TEXT, true},
        {"a text on dark ground", LightScreen(110, 110).talk().read(), StoryShows::TEXT, false},
        {"the quay of a harbor", LightScreen(130, 130).quay(0).read(), StoryShows::OTHER, false},
        {"the quay, lower in the picture", LightScreen(130, 130).quay(0.030).read(), StoryShows::OTHER, false},
        {"the quay, lower still", LightScreen(130, 130).quay(0.045).read(), StoryShows::OTHER, false},
        {"two opponents to choose from", LightScreen(110, 110).opponents().read(), StoryShows::TARGETS, false},
        {"a page", LightScreen(110, 110).box(0, 0.955, 1, 0.045, Color(252, 252, 252)).read(), StoryShows::PAGE, false},
        {"the first catch", LightScreen(110, 110).first_catch().read(), StoryShows::CATCH_MENU, false},
        {"a ball in the hand", LightScreen(110, 110).ball().read(), StoryShows::BALL, false},
        {"a ball in the hand, on light ground", LightScreen(206, 206).ball().read(), StoryShows::BALL, false},
        {"how many to buy", LightScreen(160, 110).amount().read(), StoryShows::AMOUNT, false},
        {"a page with the money on it", LightScreen(160, 110).money().read(), StoryShows::PAGE, false},
        {"a light page with the money on it", LightScreen(180, 180).money().read(), StoryShows::PAGE, false},
        {"the partner at play", LightScreen(206, 206).partner().read(), StoryShows::PAGE, false},
        {"a question with the cursor on No", LightScreen(206, 206).talk().answers()
            .box(0.845, 0.625, 0.100, 0.060, Color(253, 253, 250)).box(0.845, 0.710, 0.100, 0.060, Color(255, 245, 130))
            .read(), StoryShows::CHOICE, false},
    };
    for (size_t rows : {2, 3, 6}){
        for (size_t cursor = 0; cursor < rows; cursor++){
            for (double floor : {110, 206}){
                const StoryScreen screen = LightScreen(floor, floor).talk().answers(rows, cursor).read();
                if (screen.shows != StoryShows::CHOICE || screen.answers_below != rows - 1 - cursor){
                    return std::format("answer {} of {} on ground {}: {}", cursor + 1, rows, floor, name_of(screen.shows));
                }
            }
        }
    }
    for (size_t row = 0; row < 10; row++){
        for (double arrow : {0.604, 0.614, 0.624, 0.634}){
            const StoryScreen screen = LightScreen(150, 110).floors(row, arrow).read();
            if (screen.shows != StoryShows::LESSON || screen.cursor != row){
                return std::format("the floors of a lift, row {}, arrow at {}: {}", row, arrow, name_of(screen.shows));
            }
        }
    }
    for (size_t row = 0; row < 10; row++){
        for (const Color& color : {Color(232, 63, 82), Color(70, 200, 120), Color(243, 141, 8)}){
            //  After its last row: while it fades in, no row has a color.
            const StoryScreen screen = LightScreen(160, 110).shop(row, color).read();
            if (screen.shows != StoryShows::SHOP || screen.cursor != (row < 9 ? std::optional<size_t>(row) : std::nullopt)){
                return std::format("the list of a Poke Mart, row {}: {}", row, name_of(screen.shows));
            }
        }
    }
    for (double floor : {110, 206}){
        if (LightScreen(floor, floor).first_catch().read().caught_before.has_value()){
            return "a wild Pokemon without its panel is known";
        }
        for (bool caught : {false, true}){
            if (LightScreen(floor, floor).first_catch().wild_panel(caught).read().caught_before != caught){
                return std::format("a wild Pokemon, caught before: {}", caught);
            }
        }
    }
    for (size_t row = 0; row < 8; row++){
        const StoryScreen screen = LightScreen(110, 110).options(row, false).read();
        if (screen.shows != StoryShows::OPTIONS || screen.cursor != row){
            return std::format("the options, row {}: {}", row, name_of(screen.shows));
        }
        if (LightScreen(110, 110).options(row, true).read().shows != StoryShows::CHOICE){
            return std::format("the options, row {}: no question", row);
        }
    }
    for (double floor : {60, 150, 206, 230}){
        for (size_t icon = 0; icon < 5; icon++){
            const StoryScreen screen = LightScreen(floor, floor).menu(icon).read();
            if (screen.shows != StoryShows::MAIN_MENU || screen.cursor != icon){
                return std::format("the menu, icon {}, on a floor of {}: {}, icon {}",
                    icon, floor, name_of(screen.shows), screen.cursor ? (int)*screen.cursor : -1
                );
            }
        }
        //  A new game has only the last one.
        const StoryScreen first = LightScreen(std::min(floor, 206.), floor).menu(4, 4).read();
        if (first.shows != StoryShows::MAIN_MENU || first.cursor != size_t(4)){
            return std::format("the menu of a new game, on a floor of {}: {}", floor, name_of(first.shows));
        }
        for (size_t answer = 0; answer < 2; answer++){
            const StoryScreen screen = LightScreen(std::min(floor, 180.), floor).save_page(answer).read();
            if (screen.shows != StoryShows::SAVE_PAGE || screen.cursor != answer){
                return std::format("the page to save, answer {}, on a floor of {}: {}", answer, floor, name_of(screen.shows));
            }
        }
    }
    for (size_t row = 0; row < 3; row++){
        for (double floor : {110, 206, 240}){
            const StoryScreen screen = LightScreen(std::min(floor, 206.), floor).moves(row, 3).read();
            if (screen.shows != StoryShows::MOVES || screen.cursor != row || screen.rows != 3){
                return std::format("the moves, row {}, on a floor of {}: {}, {} rows", row, floor, name_of(screen.shows), screen.rows);
            }
        }
    }
    for (const StoryScreen& screen : {LightScreen(110, 110).experience().talk().read(), LightScreen(110, 110).bonus().read()}){
        if (screen.shows != StoryShows::TEXT || !screen.experience){
            return std::format("the experience of a catch: {}", name_of(screen.shows));
        }
    }
    for (const Case& c : cases){
        if (c.screen.shows != c.shows || c.screen.battle != c.battle){
            return std::format(
                "{}: {}{}, not {}{}", c.name,
                name_of(c.screen.shows), c.screen.battle ? " of a battle" : "",
                name_of(c.shows), c.battle ? " of a battle" : ""
            );
        }
    }
    return true;
}

//  The pages between the menu of X and a flight.
UnitTestResult check_flight_pages(CancellableScope&){
    for (double floor : {60, 110, 150}){
        for (double arrow : {0.404, 0.414, 0.424}){
            const StoryScreen screen = LightScreen(floor, floor).menu(5).above_the_icons(arrow).read();
            if (screen.shows != StoryShows::MAIN_MENU || screen.cursor != StoryScreen::THE_PARTNER){
                return std::format("the partner in the menu, arrow at {}, on a floor of {}: {}", arrow, floor, name_of(screen.shows));
            }
        }
        for (size_t rows : {2, 5}){
            for (size_t row = 0; row < rows; row++){
                const StoryScreen screen = LightScreen(floor, floor).up_close(row, rows, 0.867).read();
                if (screen.shows != StoryShows::PARTNER || screen.cursor != row || screen.rows != rows){
                    return std::format("the partner, icon {} of {}, on a floor of {}: {}", row, rows, floor, name_of(screen.shows));
                }
            }
        }
        for (size_t answer = 0; answer < 2; answer++){
            const StoryScreen screen = LightScreen(floor, floor).flight(answer).read();
            if (screen.shows != StoryShows::FLIGHT || screen.cursor != answer){
                return std::format("the flight, answer {}, on a floor of {}: {}", answer, floor, name_of(screen.shows));
            }
        }
    }
    for (int column = 1; column <= 17; column++){
        for (int row = 1; row <= 16; row++){
            const StoryMapSquare square{.column = column, .row = row};
            const bool can_fly = column % 2 == 0;
            const StoryScreen screen = LightScreen(110, 110).map(square, can_fly).read();
            if (screen.shows != StoryShows::MAP || screen.square != square || screen.can_fly != can_fly){
                return std::format("the map, square {}, {}: {}, square {}, {}", column, row, name_of(screen.shows),
                    screen.square ? screen.square->column : -1, screen.square ? screen.square->row : -1
                );
            }
        }
    }
    return true;
}

//  After a lost battle the training comes first, and then the battle again.
UnitTestResult check_lost(CancellableScope& scope){
    const SegmentData& gym = *std::find_if(
        std::begin(AutoStoryData::SEGMENTS), std::end(AutoStoryData::SEGMENTS),
        [](const SegmentData& segment){ return std::string(segment.badge) == "Thunder"; }
    );
    //  The last scene is the battle.
    size_t scenes = 0;
    for (size_t c = 0; c < gym.count; c++){
        scenes += gym.steps[c].type == StepType::SCENE ? 1 : 0;
    }
    for (size_t loses : {1, 0}){
        MadeUpLetsGo::Settings settings;
        settings.picture_ms = 150;
        settings.loses = loses;
        MadeUpLetsGo game(scope, settings);
        game.start_at_step(gym.id, StepType::SCENE, scenes - 1);
        StoryPlayer player(game);
        const StoryResult failure = player.scene(route_of(AutoStoryData::VermilionGym_ToDoor));
        if (loses > 0 ? !failure || failure->code != "battle_lost" : failure.has_value()){
            return std::format("lost {}: {}", loses, failure ? failure->code : "it went on");
        }
        if (player.lost_battle() != (loses > 0)){
            return std::format("lost {}: it takes it for {}", loses, player.lost_battle() ? "lost" : "won");
        }
    }
    for (const auto& [failed, next] : {
        std::pair<const char*, const char*>{"06.02", "06.01"}, {"06.01", "06.01"}, {"10.02", "10.01"}, {"11.03", "11.02"}, {"12.03", "12.02"}, {"12.05", "12.04"}, {"16.08", "16.07"}, {"19.02", "19.01"}, {"03.02", "03.02"}, {"00.01", "00.01"},
    }){
        if (checkpoint_after_load(failed, true) != next || checkpoint_after_load(failed, false) != failed){
            return std::format("after {}: {}", failed, checkpoint_after_load(failed, true));
        }
    }
    return true;
}

//  Somebody with too few kinds of Pokemon gets no further than the aide of
//  Professor Oak or the entrance of Koga's gym, and catches more of them first.
UnitTestResult check_kinds(CancellableScope& scope){
    struct Gate{
        const char* id;
        size_t scene;       //  Which scene of the checkpoint needs them.
        size_t kinds;
        bool enough;
        const char* next;
    };
    for (const Gate& gate : {
        Gate{"07.02", 2, 9, false, "07.01"},
        Gate{"07.02", 2, 10, true, "07.02"},
        Gate{"16.08", 1, 49, false, "16.01"},
        Gate{"16.08", 1, 50, true, "16.08"},
    }){
        MadeUpLetsGo::Settings settings;
        settings.picture_ms = 150;
        settings.kinds = gate.kinds;
        MadeUpLetsGo game(scope, settings);
        StoryPlayer player(game);
        LgpeStoryHooks hooks;
        hooks.player = &player;
        std::vector<Pokemon::StoryCheckpoint> story = load_lgpe_story(hooks);
        const auto checkpoint = std::find_if(story.begin(), story.end(), [&](const auto& c){ return c.id == gate.id; });
        size_t scenes = 0;
        const auto step = std::find_if(checkpoint->steps.begin(), checkpoint->steps.end(), [&](const Pokemon::StoryStep& s){
            return s.action == "scene" && scenes++ == gate.scene;
        });
        game.start_at_step(gate.id, StepType::SCENE, gate.scene);
        Pokemon::RunState state;
        const std::optional<Pokemon::StoryFailure> failure = step->run(game, state);
        if (gate.enough ? failure.has_value() : !failure || failure->code != "too_few_kinds"){
            return std::format("{}, {} kinds: {}", gate.id, gate.kinds, failure ? failure->code : "it went on");
        }
        const std::string next = checkpoint_after_load(gate.id, player.needs_training(), player.needs_kinds());
        if (next != gate.next){
            return std::format("{}, {} kinds: goes on at {}", gate.id, gate.kinds, next);
        }
    }

    MadeUpLetsGo::Settings settings;
    settings.picture_ms = 150;
    settings.kinds = 0;
    MadeUpLetsGo game(scope, settings);
    game.start_at_step("07.01", StepType::KINDS);
    StoryPlayer player(game);
    struct Case{
        const char* name;
        std::function<void()> before;
        size_t kinds;       //  Without the partner.
    };
    for (const Case& c : {
        Case{"three kinds", []{}, 2},
        Case{"enough of them", []{}, 2},
        Case{"and yet too few", [&]{ player.too_few_kinds(); }, 4},
    }){
        c.before();
        if (const StoryResult failure = player.catch_kinds(route_of(AutoStoryData::Route6_Grass), 3)){
            return std::format("{}: {}: {}", c.name, failure->code, failure->detail);
        }
        if (game.kinds() != c.kinds || game.caught() != c.kinds || player.needs_training()){
            return std::format("{}: {} kinds of {} catches, not {}", c.name, game.kinds(), game.caught(), c.kinds);
        }
    }
    //  The program was started anew, and does not know what was caught before. The
    //  game does: it has a mark for it.
    StoryPlayer fresh(game);
    const size_t kinds_before = game.kinds();
    const size_t caught_before = game.caught();
    if (const StoryResult failure = fresh.catch_kinds(route_of(AutoStoryData::Route6_Grass), 5)){
        return std::format("a new start: {}: {}", failure->code, failure->detail);
    }
    if (game.caught() - caught_before != game.kinds() - kinds_before){
        return std::format("a new start: {} catches for {} new kinds", game.caught() - caught_before, game.kinds() - kinds_before);
    }
    //  There are eleven kinds here, and it does not wait for a twelfth.
    if (const StoryResult failure = fresh.catch_kinds(route_of(AutoStoryData::Route6_Grass), 30, true)){
        return std::format("for a while: {}: {}", failure->code, failure->detail);
    }
    if (game.kinds() < 7 || game.kinds() > 11){
        return std::format("for a while: {} kinds", game.kinds());
    }
    //  What was caught after the last save is gone.
    const size_t caught = game.caught();
    game.forget_kinds();
    player.loaded();
    player.catch_kinds(route_of(AutoStoryData::Route6_Grass), 3);
    if (game.caught() != caught + 2){
        return std::format("after going back to the save: {} catches, not 2", game.caught() - caught);
    }
    return true;
}

//  As many balls as there is money for, and on without them where nobody sells any.
UnitTestResult check_shop(CancellableScope& scope){
    using Bought = std::map<size_t, int>;
    struct Case{
        const char* name;
        int money;
        bool no_shop;
        size_t row;
        Bought bought;
        const char* checkpoint = "14.01";
    };
    for (const Case& c : {
        Case{"Great Balls", 30000, false, 1, Bought{{1, 51}}},
        Case{"Poke Balls", 30000, false, 0, Bought{{0, 51}}},
        Case{"too little money for all", 5000, false, 1, Bought{{1, 16}}},
        Case{"too little money for one", 200, false, 1, Bought{}},
        Case{"nobody sells anything", 30000, true, 1, Bought{}},
        //  Further down than the list shows at first.
        Case{"Full Restores", 30000, false, 7, Bought{{7, 10}}, "19.02"},
        Case{"Full Restores, with money for more", 99000, false, 7, Bought{{7, 11}}, "19.02"},
    }){
        MadeUpLetsGo::Settings settings;
        settings.money = c.money;
        settings.no_shop = c.no_shop;
        MadeUpLetsGo game(scope, settings);
        game.start_at_step(c.checkpoint, StepType::SHOP);
        StoryPlayer player(game);
        if (const StoryResult failure = player.shop(0, c.row, c.row == 7 ? 1 : 5)){
            return std::format("{}: {}: {}", c.name, failure->code, failure->detail);
        }
        if (game.bought() != c.bought){
            return std::format("{}: bought {} things, the first {} times", c.name, game.bought().size(),
                game.bought().empty() ? 0 : game.bought().begin()->second
            );
        }
        if (game.look().screen.shows != StoryShows::OTHER){
            return std::format("{}: the clerk still talks", c.name);
        }
    }
    return true;
}

//  Blocks that only move after a question, and wild Pokemon that come while the
//  player leans against one.
UnitTestResult check_blocks(CancellableScope& scope){
    for (bool asks : {false, true}){
        MadeUpLetsGo::Settings settings;
        settings.seed = asks ? 51 : 50;
        settings.block_asks = asks;
        settings.wild_at_block = 0.35;
        MadeUpLetsGo game(scope, settings);
        game.start_at("18.04");
        const Played played = play(game, "18.04", "18.04");
        const char* name = asks ? "with a question" : "without a question";
        if (played.failure){
            return std::string(name) + ": " + text_of(*played.failure);
        }
        if (game.wrong_pushes() > 0 || played.reloads > 0){
            return std::format("{}: {} pushes too far, {} reloads", name, game.wrong_pushes(), played.reloads);
        }
    }
    for (double beside : {0.9, -0.7}){
        MadeUpLetsGo::Settings settings;
        settings.seed = 52;
        settings.picture_ms = 150;
        settings.beside_block = beside;
        MadeUpLetsGo game(scope, settings);
        game.start_at("18.05");
        const Played played = play(game, "18.05", "18.05");
        if (played.failure){
            return std::format("{} beside it: ", beside) + text_of(*played.failure);
        }
        if (game.wrong_pushes() > 0 || played.reloads > 0){
            return std::format("{} beside it: {} pushes too far, {} reloads", beside, game.wrong_pushes(), played.reloads);
        }
    }
    return true;
}

//  The bag between two battles of the Pokemon League.
UnitTestResult check_medicine(CancellableScope& scope){
    using Party = std::array<double, 6>;
    struct Case{
        const char* name;
        //  What lies in the pocket before the Full Restores, and if they are there.
        size_t others;
        bool has_them;
        bool goes_round;
        Party before;
        Party after;
        size_t wasted;
    };
    for (const Case& c : {
        Case{"two are hurt", 4, true, false, Party{0.3, 1, 0.6, 0, 1, 1}, Party{1, 1, 1, 0, 1, 1}, 0},
        Case{"more than it shows at a time", 11, true, false, Party{0.2, 1, 1, 1, 1, 1}, Party{1, 1, 1, 1, 1, 1}, 0},
        Case{"from the first one to the last one", 11, true, true, Party{1, 0.5, 1, 1, 1, 1}, Party{1, 1, 1, 1, 1, 1}, 0},
        Case{"nobody is hurt", 4, true, false, Party{1, 0.9, 0, 0.8, 1, 1}, Party{1, 0.9, 0, 0.8, 1, 1}, 0},
        Case{"nothing that helps", 7, false, false, Party{1, 1, 0.4, 1, 1, 1}, Party{1, 1, 0.4, 1, 1, 1}, 4},
        Case{"nothing at all", 0, false, false, Party{1, 1, 0.4, 1, 1, 1}, Party{1, 1, 0.4, 1, 1, 1}, 0},
    }){
        MadeUpLetsGo::Settings settings;
        settings.medicines = c.others;
        settings.pocket_goes_round = c.goes_round;
        settings.money = c.has_them ? 30000 : 0;
        MadeUpLetsGo game(scope, settings);
        StoryPlayer player(game);
        game.start_at_step("19.02", StepType::SHOP);
        if (const StoryResult failure = player.shop(0, 7, 1)){
            return std::format("{}: {}: {}", c.name, failure->code, failure->detail);
        }
        game.start_at_step("19.02", StepType::ITEMS);
        game.hurt_party(c.before);
        if (const StoryResult failure = player.use_medicine()){
            return std::format("{}: {}: {}", c.name, failure->code, failure->detail);
        }
        if (game.party() != c.after){
            return std::format("{}: the party has {:.2f}, {:.2f} and {:.2f}", c.name, game.party()[0], game.party()[1], game.party()[2]);
        }
        if (game.medicine_wasted() != c.wasted){
            return std::format("{}: {} things did not help, not {}", c.name, game.medicine_wasted(), c.wasted);
        }
        if (game.look().screen.shows != StoryShows::OTHER){
            return std::format("{}: the bag is still open", c.name);
        }
    }
    return true;
}

//  The last battles: after a lost one the story goes back to the training, and only
//  after the last one it is over.
UnitTestResult check_league(CancellableScope& scope){
    //  After the nurse and Lorelei.
    constexpr size_t BRUNO = 2;
    for (bool wins : {false, true}){
        MadeUpLetsGo::Settings settings;
        settings.picture_ms = 150;
        settings.loses = wins ? 0 : 1;
        MadeUpLetsGo bruno(scope, settings);
        StoryPlayer player(bruno);
        bruno.start_at_step("19.02", StepType::SCENE, BRUNO);
        StoryResult failure = player.scene(route_of(AutoStoryData::Bruno_ToDoor));
        if (wins ? failure.has_value() : !failure || failure->code != "battle_lost"){
            return std::format("Bruno, {}: {}", wins ? "won" : "lost", failure ? failure->code : "it went on");
        }
        if (player.needs_training() == wins){
            return std::format("Bruno, {}: it {}", wins ? "won" : "lost", wins ? "wants to train" : "does not want to train");
        }
        MadeUpLetsGo champion(scope, settings);
        StoryPlayer last(champion);
        champion.start_at_step("19.02", StepType::THE_END);
        failure = last.the_end();
        if (wins ? failure.has_value() : !failure || failure->code != "battle_lost"){
            return std::format("the Champion, {}: {}", wins ? "won" : "lost", failure ? failure->code : "it went on");
        }
        if (champion.ended() != wins || last.needs_training() == wins){
            return std::format("the Champion, {}: it takes it for {}", wins ? "won" : "lost", last.needs_training() ? "lost" : "won");
        }
    }
    return true;
}

//  Without a Pokemon of the level that the gym of Sabrina asks for, the man at its
//  entrance stays in the way, and the training comes first.
UnitTestResult check_too_weak(CancellableScope& scope){
    for (size_t too_weak : {1, 0}){
        MadeUpLetsGo::Settings settings;
        settings.picture_ms = 150;
        settings.too_weak = too_weak;
        MadeUpLetsGo game(scope, settings);
        StoryPlayer player(game);
        LgpeStoryHooks hooks;
        hooks.player = &player;
        std::vector<Pokemon::StoryCheckpoint> story = load_lgpe_story(hooks);
        const auto gym = std::find_if(story.begin(), story.end(), [](const auto& c){ return c.id == "14.03"; });
        game.start_at_step(gym->id, StepType::SCENE);
        Pokemon::RunState state;
        std::optional<Pokemon::StoryFailure> failure;
        //  He asks, and then the first platform.
        for (size_t step : {1, 2}){
            if (!failure){
                failure = gym->steps[step].run(game, state);
            }
        }
        if (too_weak > 0 ? !failure || failure->code != "too_weak" : failure.has_value()){
            return std::format("too weak {} times: {}", too_weak, failure ? failure->code : "it went on");
        }
        if (checkpoint_after_load(gym->id, player.needs_training()) != (too_weak > 0 ? "14.02" : "14.03")){
            return std::format("too weak {} times: goes on at {}", too_weak, checkpoint_after_load(gym->id, player.needs_training()));
        }
        if (too_weak > 0){
            game.start_at_step("14.02", StepType::TRAIN);
            if (player.train(route_of(AutoStoryData::Route17_Grass), 1) || player.needs_training()){
                return "after the training it still wants to train";
            }
        }
    }
    return true;
}

UnitTestResult check_frozen(CancellableScope& scope){
    MadeUpLetsGo game(scope, {});
    game.start_at("01.05");
    game.freeze_player(100 * 1000);
    const Played played = play(game, "01.05", "01.05");
    if (played.failure){
        return text_of(*played.failure);
    }
    if (played.reloads != 1){
        return std::format("back to the save {} times", played.reloads);
    }
    return true;
}


}


void add_tests_AutoStory(UnitTestDatabase& database){
    database.add<Test>("the walks", check_walks);
    database.add<Test>("each place of the walks", check_places);
    database.add<Test>("a player between two places of the walks", check_between_places);
    database.add<Test>("the walk after a nurse, a scene or a training", check_starts);
    database.add<Test>("where a scene ends", check_scene_end);
    database.add<Test>("a player who is not where the program thinks", check_wrong_place);
    database.add<Test>("the plan", check_plan);
    database.add<Test>("names", check_names);
    database.add<Test>("texts on a light floor", check_light_floor);
    database.add<Test>("the partner, the map and a flight", check_flight_pages);
    for (const Part& part : PARTS){
        database.add<Test>(
            std::string("made-up game: ") + part.name,
            [&part](CancellableScope& scope){ return check_part(part, scope); }
        );
    }
    database.add<Test>("made-up game: a nurse to one side", check_nurse);
    database.add<Test>("made-up game: a lift", check_lift);
    database.add<Test>("made-up game: a flight", check_fly);
    database.add<Test>("made-up game: the teacher", check_lesson);
    database.add<Test>("made-up game: a user with a save", check_has_save);
    database.add<Test>("made-up game: a player that does not move", check_frozen);
    database.add<Test>("made-up game: a lost battle", check_lost);
    database.add<Test>("made-up game: too few kinds", check_kinds);
    database.add<Test>("made-up game: a Poke Mart", check_shop);
    database.add<Test>("made-up game: too weak for a gym", check_too_weak);
    database.add<Test>("made-up game: blocks of stone", check_blocks);
    database.add<Test>("made-up game: the medicine pocket", check_medicine);
    database.add<Test>("made-up game: the last battles", check_league);
}


}
}
}
