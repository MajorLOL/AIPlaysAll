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
#include <format>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryEngine.h"
#include "PokemonLGPE_AutoStoryConsoleBackend.h"
#include "PokemonLGPE_AutoStoryData.h"
#include "PokemonLGPE_AutoStoryPlan.h"
#include "PokemonLGPE_AutoStoryPlay.h"
#include "PokemonLGPE_AutoStoryRoute.h"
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
UnitTestResult check_places(CancellableScope&){
    for (const WalkData* walk : all_walks()){
        const Route& route = route_of(*walk);
        size_t tried = 0;
        size_t found = 0;
        for (size_t c = 0; c < route.places().size(); c += 4){
            const RoutePlace& place = route.places()[c];
            const std::optional<RoutePosition> position = find_on_route(route, place.view);
            tried++;
            if (!position){
                //  It looks like another place.
                continue;
            }
            found++;
            const double off = (position->at - place.at).length();
            if (off > 0.6){
                return std::format("{}: {:.1f} tiles off at {:.1f}", walk->name, off, route.along(c));
            }
        }
        if (found * 10 < tried * 7){
            return std::format("{}: {} of {} places found", walk->name, found, tried);
        }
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
        return game.load_save() ? std::optional<std::string>(game.checkpoint()) : std::nullopt;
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
    {"Brock",                       "01.05", "01.06", "",      5},
};
UnitTestResult check_part(const Part& part, CancellableScope& scope){
    MadeUpLetsGo::Settings settings;
    settings.seed = part.seed;
    settings.throw_way = part.seed % LgpeStoryBackend::THROW_WAYS;
    settings.speed = 3.2 + 0.3 * part.seed;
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
    database.add<Test>("the plan", check_plan);
    database.add<Test>("names", check_names);
    for (const Part& part : PARTS){
        database.add<Test>(
            std::string("made-up game: ") + part.name,
            [&part](CancellableScope& scope){ return check_part(part, scope); }
        );
    }
    database.add<Test>("made-up game: a user with a save", check_has_save);
    database.add<Test>("made-up game: a player that does not move", check_frozen);
}


}
}
}
