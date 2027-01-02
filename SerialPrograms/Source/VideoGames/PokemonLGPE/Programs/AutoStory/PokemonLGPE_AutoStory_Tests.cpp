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
        const std::string next = checkpoint_after_load(game.checkpoint(), player.lost_battle());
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
    {"Diglett's Cave",              "06.03", "06.03", "",      17},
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
    };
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
    database.add<Test>("made-up game: the teacher", check_lesson);
    database.add<Test>("made-up game: a user with a save", check_has_save);
    database.add<Test>("made-up game: a player that does not move", check_frozen);
    database.add<Test>("made-up game: a lost battle", check_lost);
}


}
}
}
