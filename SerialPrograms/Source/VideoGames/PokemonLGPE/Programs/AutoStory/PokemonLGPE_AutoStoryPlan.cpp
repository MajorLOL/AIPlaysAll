/*  Pokemon LGPE AutoStory: the checkpoints
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <map>
#include <mutex>
#include <optional>
#include <string_view>
#include <utility>
#include "PokemonLGPE_AutoStoryData.h"
#include "PokemonLGPE_AutoStoryPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{

using namespace Pokemon;


const Route& route_of(const WalkData& walk){
    static std::mutex lock;
    static std::map<const WalkData*, Route> routes;
    std::lock_guard<std::mutex> lg(lock);
    auto iter = routes.find(&walk);
    if (iter == routes.end()){
        std::vector<RoutePlace> places;
        places.reserve(walk.count);
        for (size_t c = 0; c < walk.count; c++){
            const WalkPlaceData& place = walk.places[c];
            places.push_back(RoutePlace{
                .at = {place.x / 100., place.y / 100.},
                .view = GroundView::from_text(place.view),
                .slide = place.slide,
            });
        }
        iter = routes.emplace(&walk, Route(std::move(places), walk.water)).first;
    }
    return iter->second;
}


namespace{

//  "oddish|bellsprout"
std::vector<std::string> names_of(const std::string& text){
    std::vector<std::string> ret;
    size_t from = 0;
    while (from < text.size()){
        const size_t to = std::min(text.find('|', from), text.size());
        ret.emplace_back(text.substr(from, to - from));
        from = to + 1;
    }
    return ret;
}

const char* action_of(StepType type){
    switch (type){
    case StepType::NEW_GAME:    return "new_game";
    case StepType::WALK:        return "walk";
    case StepType::SCENE:       return "scene";
    case StepType::SCENE_CATCH: return "scene_catch";
    case StepType::OPTIONS:     return "options";
    case StepType::CATCH:       return "catch";
    case StepType::TRAIN:       return "train";
    case StepType::KINDS:       return "kinds";
    case StepType::LESSON:      return "lesson";
    case StepType::LIFT:        return "lift";
    case StepType::FLY:         return "fly";
    case StepType::SHOP:        return "shop";
    case StepType::HEAL:        return "heal";
    case StepType::PUSH:        return "push";
    case StepType::ITEMS:       return "items";
    case StepType::THE_END:     return "the_end";
    }
    return "?";
}

//  "next": the step after it, or null.
StoryResult play_step(const LgpeStoryHooks& hooks, const StepData& step, const StepData* next){
    if (hooks.player == nullptr){
        return StoryFailure{.code = "no_player", .detail = "", .repeats = true};
    }
    StoryPlayer& player = *hooks.player;
    using MoveKind = StoryPlayer::MoveKind;
    const std::string_view text = step.text;
    const MoveKind kind =
        text == "fighting" ? MoveKind::FIGHTING :
        text == "grass" ? MoveKind::AGAINST_GRASS :
        MoveKind::ELECTRIC;
    player.starts_battles_with(kind);
    player.shows_a_pokemon(text == "show" || text == "level");
    player.has_a_quiz(text == "quiz");
    switch (step.type){
    case StepType::NEW_GAME:
        if (hooks.start_game){
            if (StoryResult failure = hooks.start_game()){
                return failure;
            }
        }
        return player.new_game(hooks.new_game, route_of(*step.walk));
    case StepType::WALK:{
        //  The walk of HEAL starts outside, at the door that this one goes in by.
        const bool known = next != nullptr && next->walk != nullptr && next->type != StepType::HEAL;
        StoryResult failure = player.walk(
            route_of(*step.walk), step.end,
            step.degrees < 0 ? std::nullopt : std::optional<double>(step.degrees),
            known ? &route_of(*next->walk) : nullptr,
            next != nullptr && next->type == StepType::PUSH
        );
        if (failure && text == "level"){
            //  Who asked for a strong Pokemon stands in the way.
            player.too_weak();
            failure->code = "too_weak";
            failure->detail = "the player does not get past, probably because no Pokemon has the level for it. " + failure->detail;
        }
        return failure;
    }
    case StepType::SCENE:{
        StoryResult failure = player.scene(route_of(*step.walk));
        if (failure && std::string_view(step.text) == "kinds"){
            player.too_few_kinds();
            failure->code = "too_few_kinds";
            failure->detail = "the story does not go on, probably because too few kinds of Pokemon are caught";
        }
        return failure;
    }
    case StepType::SCENE_CATCH:
        return player.scene(route_of(*step.walk), /*catches=*/true);
    case StepType::OPTIONS:
        return player.set_options();
    case StepType::CATCH:
        return player.catch_wild(route_of(*step.walk), names_of(step.text), step.count);
    case StepType::TRAIN:
        return player.train(route_of(*step.walk), step.count);
    case StepType::KINDS:
        return player.catch_kinds(route_of(*step.walk), step.count, std::string_view(step.text) == "a while");
    case StepType::LESSON:
        return player.lesson(step.degrees, kind);
    case StepType::LIFT:
        return player.lift(route_of(*step.walk), step.degrees, step.count, std::string_view(step.text) == "end");
    case StepType::FLY:{
        const std::optional<StoryMapSquare> town = square_of_town(step.text);
        if (!town){
            return StoryFailure{.code = "no_such_town", .detail = step.text, .repeats = true};
        }
        return player.fly(*town, route_of(*step.walk));
    }
    case StepType::SHOP:{
        const std::optional<size_t> row = row_of_ware(text);
        if (!row){
            return StoryFailure{.code = "no_such_ware", .detail = step.text, .repeats = true};
        }
        return player.shop(step.degrees, *row, step.count);
    }
    case StepType::HEAL:
        return player.heal(route_of(*step.walk));
    case StepType::PUSH:
        return player.push(step.degrees, text == "switch" ? std::nullopt : std::optional<size_t>(step.count));
    case StepType::ITEMS:
        return player.use_medicine();
    case StepType::THE_END:
        return player.the_end();
    }
    return StoryFailure{.code = "no_such_step", .detail = "", .repeats = true};
}

}   //  namespace


std::optional<size_t> row_of_ware(std::string_view ware){
    //  The list of a Poke Mart starts with these. (The last ones only in the later
    //  towns: Full Restores were seen at Indigo Plateau.)
    static constexpr std::string_view WARES[] = {
        "Poke Ball", "Great Ball", "Ultra Ball", "Potion", "Super Potion", "Hyper Potion", "Max Potion", "Full Restore",
    };
    const auto found = std::find(std::begin(WARES), std::end(WARES), ware);
    return found == std::end(WARES) ? std::nullopt : std::optional<size_t>(found - std::begin(WARES));
}

std::optional<StoryMapSquare> square_of_town(std::string_view town){
    //  Measured on the map of a recording.
    static constexpr std::pair<std::string_view, StoryMapSquare> TOWNS[] = {
        {"Celadon City",    {.column = 9,   .row = 6}},
        {"Cerulean City",   {.column = 12,  .row = 3}},
        {"Cinnabar Island", {.column = 4,   .row = 16}},
        {"Fuchsia City",    {.column = 10,  .row = 14}},
        {"Lavender Town",   {.column = 16,  .row = 6}},
        {"Pallet Town",     {.column = 4,   .row = 12}},
        {"Saffron City",    {.column = 12,  .row = 6}},
        {"Vermilion City",  {.column = 12,  .row = 10}},
        {"Viridian City",   {.column = 4,   .row = 9}},
    };
    for (const auto& [name, square] : TOWNS){
        if (name == town){
            return square;
        }
    }
    return std::nullopt;
}

std::vector<StoryCheckpoint> load_lgpe_story(const LgpeStoryHooks& hooks){
    std::vector<StoryCheckpoint> ret;
    for (const SegmentData& segment : AutoStoryData::SEGMENTS){
        StoryCheckpoint checkpoint;
        checkpoint.id = segment.id;
        checkpoint.title = segment.name;
        for (size_t c = 0; c < segment.count; c++){
            const StepData& step = segment.steps[c];
            const StepData* next = c + 1 < segment.count ? &segment.steps[c + 1] : nullptr;
            checkpoint.steps.push_back(StoryStep{
                .name = step.label,
                .why = step.label,
                .action = action_of(step.type),
                .run = [&hooks, &step, next](StoryBackend&, RunState&) -> std::optional<StoryFailure>{
                    return play_step(hooks, step, next);
                },
            });
        }
        ret.emplace_back(std::move(checkpoint));
    }
    return ret;
}

bool starts_new_game(const StoryCheckpoint& checkpoint){
    return !checkpoint.steps.empty() && checkpoint.steps.front().action == "new_game";
}
bool ends_the_story(const StoryCheckpoint& checkpoint){
    return !checkpoint.steps.empty() && checkpoint.steps.back().action == "the_end";
}

const std::vector<std::string>& lgpe_story_badges(){
    static const std::vector<std::string> BADGES{
        //  In the order of the story.
        "Boulder", "Cascade", "Thunder", "Rainbow", "Marsh", "Volcano", "Soul", "Earth",
    };
    return BADGES;
}
size_t badges_before(const std::string& checkpoint_id){
    size_t ret = 0;
    for (const SegmentData& segment : AutoStoryData::SEGMENTS){
        if (segment.id == checkpoint_id){
            break;
        }
        ret += segment.badge[0] != 0 ? 1 : 0;
    }
    return ret;
}
std::string badge_of(const std::string& checkpoint_id){
    for (const SegmentData& segment : AutoStoryData::SEGMENTS){
        if (segment.id == checkpoint_id){
            return segment.badge;
        }
    }
    return "";
}
std::string checkpoint_after_load(const std::string& checkpoint_id, bool needs_training, bool of_kinds){
    const SegmentData* before = nullptr;
    const SegmentData* first = nullptr;     //  Of the trainings right before it.
    for (const SegmentData& segment : AutoStoryData::SEGMENTS){
        if (segment.id == checkpoint_id){
            break;
        }
        before = &segment;
        if (!segment.training){
            first = nullptr;
        }else if (first == nullptr){
            first = &segment;
        }
    }
    if (!needs_training || before == nullptr || !before->training){
        return checkpoint_id;
    }
    return of_kinds ? first->id : before->id;
}



}
}
}
