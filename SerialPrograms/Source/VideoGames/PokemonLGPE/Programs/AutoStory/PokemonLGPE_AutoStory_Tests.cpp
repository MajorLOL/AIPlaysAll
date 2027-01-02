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
    if (tried < 100 || lost * 7 > tried){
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
        const std::string next = checkpoint_after_load(game.checkpoint(), player.needs_training());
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
    {"Giovanni",                    "09.03", "09.03", "",      27},
};
UnitTestResult check_part(const Part& part, CancellableScope& scope){
    MadeUpLetsGo::Settings settings;
    settings.seed = part.seed;
    settings.throw_way = part.seed % LgpeStoryBackend::THROW_WAYS;
    settings.speed = 3.2 + 0.3 * (part.seed % 7);
    settings.eevee = part.seed % 2 == 0;
    settings.starts_on_back = part.seed % 4 == 0;
    MadeUpLetsGo game(scope, settings);
    const std::string from = part.from;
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
    size_t battles_of_two = 0;
    for (const SegmentData& segment : AutoStoryData::SEGMENTS){
        for (size_t c = 0; c < segment.count && from <= segment.id && std::string(part.to) >= segment.id; c++){
            const StepData& step = segment.steps[c];
            nurses += step.type == StepType::HEAL ? 1 : 0;
            lesson |= step.type == StepType::LESSON;
            battles_of_two += std::string(step.label).find("double battle") != std::string::npos ? 1 : 0;
        }
    }
    if (game.knows_lesson() != lesson){
        return lesson ? "the partner did not learn the move of the teacher" : "the partner learnt a move without a teacher";
    }
    if (game.battles_of_two() != battles_of_two){
        return std::format("{} battles of two against two, not {}", game.battles_of_two(), battles_of_two);
    }
    if (game.healed() != nurses){
        return std::format("healed {} times, not {}", game.healed(), nurses);
    }
    if (game.wrong_tiles() > 0 || game.wrong_floors() > 0){
        return std::format("{} times beside the arrows on the floor, {} times to another floor", game.wrong_tiles(), game.wrong_floors());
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
        size_t skip;
        const WalkData& next;
        size_t row;
    };
    for (const Ride& ride : {
        Ride{0, AutoStoryData::HideoutB4F_ToJessie, 1},
        Ride{1, AutoStoryData::HideoutB1F_LiftToStairs, 0},
    }){
        for (bool wants_a : {false, true}){
            MadeUpLetsGo::Settings settings;
            settings.lift_wants_a = wants_a;
            MadeUpLetsGo game(scope, settings);
            game.start_at_step("09.03", StepType::LIFT, ride.skip);
            StoryPlayer player(game);
            if (const StoryResult failure = player.lift(route_of(ride.next), 0, ride.row)){
                return std::format("row {}{}: {}: {}", ride.row, wants_a ? ", with an A" : "", failure->code, failure->detail);
            }
            if (game.wrong_floors() > 0){
                return std::format("row {}{}: another floor", ride.row, wants_a ? ", with an A" : "");
            }
        }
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
UnitTestResult check_lesson(CancellableScope& scope){
    struct Case{
        const char* name;
        bool eevee;
        bool no_lesson;
    };
    for (const Case& c : {Case{"Pikachu", false, false}, Case{"Eevee", true, false}, Case{"nothing to learn", false, true}}){
        MadeUpLetsGo::Settings settings;
        settings.eevee = c.eevee;
        settings.no_lesson = c.no_lesson;
        MadeUpLetsGo game(scope, settings);
        game.start_at_step("03.01", StepType::LESSON);
        StoryPlayer player(game);
        if (const StoryResult failure = player.lesson(70)){
            return std::format("{}: {}: {}", c.name, failure->code, failure->detail);
        }
        if (game.knows_lesson() == c.no_lesson){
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
        for (size_t c = 0; c < 3; c++){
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
        {"the partner at play", LightScreen(206, 206).partner().read(), StoryShows::PAGE, false},
        {"a question with the cursor on No", LightScreen(206, 206).talk().answers()
            .box(0.845, 0.625, 0.100, 0.060, Color(253, 253, 250)).box(0.845, 0.710, 0.100, 0.060, Color(255, 245, 130))
            .read(), StoryShows::CHOICE, false},
    };
    for (size_t row = 0; row < 3; row++){
        for (double arrow : {0.604, 0.614, 0.624, 0.634}){
            const StoryScreen screen = LightScreen(150, 110).floors(row, arrow).read();
            if (screen.shows != StoryShows::LESSON || screen.cursor != row){
                return std::format("the floors of a lift, row {}, arrow at {}: {}", row, arrow, name_of(screen.shows));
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
        std::pair<const char*, const char*>{"06.02", "06.01"}, {"06.01", "06.01"}, {"03.02", "03.02"}, {"00.01", "00.01"},
    }){
        if (checkpoint_after_load(failed, true) != next || checkpoint_after_load(failed, false) != failed){
            return std::format("after {}: {}", failed, checkpoint_after_load(failed, true));
        }
    }
    return true;
}

//  Somebody with too few kinds of Pokemon gets no further than the aide of
//  Professor Oak, and catches more of them first.
UnitTestResult check_kinds(CancellableScope& scope){
    for (size_t kinds : {9, 10}){
        MadeUpLetsGo::Settings settings;
        settings.picture_ms = 150;
        settings.kinds = kinds;
        MadeUpLetsGo game(scope, settings);
        StoryPlayer player(game);
        LgpeStoryHooks hooks;
        hooks.player = &player;
        std::vector<Pokemon::StoryCheckpoint> story = load_lgpe_story(hooks);
        const auto light = std::find_if(story.begin(), story.end(), [](const auto& c){ return c.id == "07.02"; });
        //  The last step is what comes for somebody with enough of them.
        size_t scenes = 0;
        for (const Pokemon::StoryStep& step : light->steps){
            scenes += step.action == "scene" ? 1 : 0;
        }
        game.start_at_step(light->id, StepType::SCENE, scenes - 1);
        Pokemon::RunState state;
        const std::optional<Pokemon::StoryFailure> failure = light->steps.back().run(game, state);
        if (kinds < 10 ? !failure || failure->code != "too_few_kinds" : failure.has_value()){
            return std::format("{} kinds: {}", kinds, failure ? failure->code : "it went on");
        }
        if (checkpoint_after_load(light->id, player.needs_training()) != (kinds < 10 ? "07.01" : "07.02")){
            return std::format("{} kinds: goes on at {}", kinds, checkpoint_after_load(light->id, player.needs_training()));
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
    //  What was caught after the last save is gone.
    player.loaded();
    player.catch_kinds(route_of(AutoStoryData::Route6_Grass), 3);
    if (game.caught() != 6){
        return std::format("after going back to the save: {} catches, not 6", game.caught());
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
    for (const Part& part : PARTS){
        database.add<Test>(
            std::string("made-up game: ") + part.name,
            [&part](CancellableScope& scope){ return check_part(part, scope); }
        );
    }
    database.add<Test>("made-up game: a nurse to one side", check_nurse);
    database.add<Test>("made-up game: a lift", check_lift);
    database.add<Test>("made-up game: the teacher", check_lesson);
    database.add<Test>("made-up game: a user with a save", check_has_save);
    database.add<Test>("made-up game: a player that does not move", check_frozen);
    database.add<Test>("made-up game: a lost battle", check_lost);
    database.add<Test>("made-up game: too few kinds", check_kinds);
}


}
}
}
