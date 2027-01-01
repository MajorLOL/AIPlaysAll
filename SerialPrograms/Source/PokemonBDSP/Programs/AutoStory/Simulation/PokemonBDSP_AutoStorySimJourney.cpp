/*  BDSP AutoStory - Story simulation, the journey
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The steps from 02.01 on that are no plain walk, on the grid simulation:
 *  hidden moves, pushes, floors that carry the player, Fly, the Cycling Road and
 *  the Poke Mart. Each looks at the ground whether it can be done there (a tree
 *  in front of Cut), and moves the player as the game would. What it does to the
 *  ground shows on the ground of the walk after it, which is checked: a tree
 *  that is gone there must have been cut.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <ranges>
#include "PokemonBDSP/Programs/AutoStory/Actions/PokemonBDSP_AutoStoryBicycle.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryWalkRules.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryPlaces.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryTable.h"
#include "PokemonBDSP_AutoStorySim.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{
using namespace detail;

using namespace std::chrono_literals;
using Pokemon::Direction;
using Pokemon::GridPose;
using Pokemon::StoryFailure;
using Pokemon::TileKind;
using Pokemon::TilePos;


namespace{

StoryFailure refused(const BdspStep& step, const std::string& why){
    return {.code = "sim_refused", .detail = step.name + ": " + why};
}

const char* thing_name(SinnohThing thing){
    switch (thing){
    case SinnohThing::TREE:
        return "tree";
    case SinnohThing::ROCK:
        return "rock";
    case SinnohThing::BOULDER:
        return "boulder";
    }
    return "thing";
}

//  How many tiles `to` is from `from` straight toward `direction`; 0 if it is not.
int straight(const TilePos& from, const TilePos& to, Direction direction){
    const TilePos next = from.next(direction);
    const int dx = next.x - from.x;
    const int dy = next.y - from.y;
    const int tiles = (to.x - from.x) * dx + (to.y - from.y) * dy;
    return tiles > 0 && from.x + dx * tiles == to.x && from.y + dy * tiles == to.y ? tiles : 0;
}

bool outdoors(const std::string& map){
    const SinnohMap* found = sinnoh_map(map);
    return found != nullptr && (found->kind == SinnohMapKind::CITY || found->kind == SinnohMapKind::ROUTE);
}

} // namespace


const SinnohGround* SimExecutor::ground_with(const std::string& map, bool now) const{
    if (now && m_ground != nullptr && m_ground->holds(map)){
        return m_ground;
    }
    for (size_t c = m_number + 1; c < m_steps.size(); c++){
        const SinnohGround* ground = sinnoh_ground(m_row, c);
        if (ground != nullptr && ground->holds(map)){
            return ground;
        }
    }
    for (size_t c = std::min(m_number + 1, m_steps.size()); c-- > 0;){
        const SinnohGround* ground = sinnoh_ground(m_row, c);
        if (ground != nullptr && ground->holds(map)){
            return ground;
        }
    }
    //  The row ends there: the first walk of the next one.
    const auto here = std::find(m_row_ids.begin(), m_row_ids.end(), m_row);
    for (auto row = here == m_row_ids.end() ? here : here + 1; row != m_row_ids.end(); ++row){
        for (const StoryCheckpoint& checkpoint : story_checkpoints()){
            for (size_t c = 0; checkpoint.id == *row && c < checkpoint.steps.size(); c++){
                const SinnohGround* ground = sinnoh_ground(*row, c);
                if (ground != nullptr && ground->holds(map)){
                    return ground;
                }
            }
        }
    }
    return nullptr;
}

std::string SimExecutor::changed_ground(){
    if (m_ground == nullptr){
        return "";
    }
    //  Coming back to a map, its trees and rocks have grown again.
    std::erase_if(m_obstacles, [&](const Obstacle& old){ return !m_ground->holds(old.map); });
    std::erase_if(m_cleared, [&](const Obstacle& old){ return !m_ground->holds(old.map); });
    const auto same = [](const Obstacle& a, const Obstacle& b){
        return a.thing == b.thing && a.map == b.map && a.pos == b.pos;
    };
    for (const Obstacle& old : m_obstacles){
        const TilePos pos = m_ground->to_world(old.map, old.pos);
        const bool cleared = std::ranges::any_of(m_cleared, [&](const Obstacle& other){ return same(old, other); });
        const std::optional<MapTile> here = m_ground->to_local(pos);
        const bool there = m_ground->thing_at(old.thing, pos);
        if (here && here->map == old.map && standable(m_ground->world(), pos) && !there && !cleared){
            return std::format("the {} at {} {} is gone, and nothing was done to it", thing_name(old.thing), old.map, Pokemon::to_string(old.pos));
        }
        if (there && cleared){
            return std::format("the {} at {} {} is still there", thing_name(old.thing), old.map, Pokemon::to_string(old.pos));
        }
    }
    for (const auto& [thing, tiles] : m_ground->things()){
        for (const TilePos& pos : tiles){
            const std::optional<MapTile> at = m_ground->to_local(pos);
            const Obstacle add{.thing = thing, .map = at ? at->map : "", .pos = at ? at->pos : pos};
            if (at && std::ranges::none_of(m_obstacles, [&](const Obstacle& old){ return same(old, add); })){
                m_obstacles.push_back(add);
            }
        }
    }
    return "";
}

std::optional<StoryFailure> SimExecutor::in_dialogue(const BdspStep& step){
    if (m_steps.empty() || m_sim.player().dialog){
        return std::nullopt;
    }
    //  One line, question or battle can follow another, and a scene may wait
    //  behind a door. A scene is pressed through to a quiet overworld.
    for (const char* action : {"talk", "answer", "choose", "battle", "step"}){
        if (m_action_before == action){
            return std::nullopt;
        }
    }
    return refused(step, "nobody talks to us");
}

std::optional<StoryFailure> SimExecutor::train(BdspRunState& state, const BdspStep& step){
    if (m_steps.empty()){
        return stub();
    }
    if (!sync(state.pose)){
        return refused(step, "no ground");
    }
    //  It runs up and down three tiles with a wall at the south end. In a cave
    //  they jump out of the floor.
    TilePos at = nearest_tile(m_sim.player().pos);
    const StoryWorld& world = m_sim.world();
    const SinnohMap* map = sinnoh_map(state.pose.map);
    const bool cave = map != nullptr && map->kind == SinnohMapKind::CAVE;
    if (!at_wall(world, at, Direction::SOUTH)){
        return refused(step, "no wall south of " + describe(world, at));
    }
    int wild = 0;
    for (int tiles = 0; tiles < 3; tiles++){
        const std::optional<TilePos> next = PokemonBDSP::step(world, at, Direction::NORTH);
        if (!next){
            return refused(step, "no way north of " + describe(world, at));
        }
        at = *next;
        wild += cave || world.tile(at) == TileKind::TALL_GRASS ? 1 : 0;
    }
    return wild >= 2 ? stub() : refused(step, "nothing wild south of " + describe(world, at));
}

std::optional<StoryFailure> SimExecutor::journey(BdspRunState& state, const BdspStep& step){
    const JourneyStepArgs* args = std::get_if<JourneyStepArgs>(&step.args);
    if (args == nullptr || m_steps.empty()){
        return stub();
    }
    if (std::holds_alternative<ChooseArgs>(*args)){
        const std::optional<StoryFailure> failure = in_dialogue(step);
        return failure ? failure : stub();
    }
    if (m_sim.player().dialog){
        return refused(step, "somebody still talks to us");
    }
    if (const FlyArgs* to = std::get_if<FlyArgs>(args)){
        //  (Its row may start with it: from where the row before ended.)
        return outdoors(state.pose.map) ? fly(step, *to) : refused(step, "no sky over " + state.pose.map);
    }
    if (!sync(state.pose)){
        return refused(step, "no ground for " + format_grid_pose(state.pose));
    }
    if (const FieldMoveArgs* move = std::get_if<FieldMoveArgs>(args)){
        return field_move(step, *move);
    }
    if (const PushArgs* pushes = std::get_if<PushArgs>(args)){
        return push(step, *pushes);
    }
    if (const SlideArgs* floor = std::get_if<SlideArgs>(args)){
        return slide(step, *floor);
    }
    if (const RideArgs* road = std::get_if<RideArgs>(args)){
        return ride(step, *road);
    }
    if (const BikeArgs* bike = std::get_if<BikeArgs>(args)){
        if (bike->on == m_biking){
            return refused(step, m_biking ? "on the Bicycle already" : "not on the Bicycle");
        }
        if (bike->on && !outdoors(state.pose.map) && sinnoh_map(state.pose.map)->kind == SinnohMapKind::BUILDING){
            return refused(step, "no riding in " + state.pose.map);
        }
        m_biking = bike->on;
        return stub();
    }
    //  Buying: the clerk is across the counter.
    if (state.pose.facing){
        m_sim.tap(*state.pose.facing, 50ms, false);
    }
    if (!m_sim.press_a()){
        return refused(step, "no clerk before " + format_grid_pose(state.pose));
    }
    return stub();
}

std::optional<StoryFailure> SimExecutor::field_move(const BdspStep& step, const FieldMoveArgs& args){
    m_sim.tap(args.direction, 50ms, false);
    const TilePos at = nearest_tile(m_sim.player().pos);
    const TilePos ahead = at.next(args.direction);
    const auto clear = [&](SinnohThing thing) -> std::optional<StoryFailure>{
        const std::optional<MapTile> local = m_ground == nullptr ? std::nullopt : m_ground->to_local(ahead);
        if (!local || !m_ground->thing_at(thing, ahead)){
            return refused(step, std::format("no {} at {}", thing_name(thing), describe(m_sim.world(), ahead)));
        }
        //  Strength only makes it move.
        if (thing != SinnohThing::BOULDER){
            m_cleared.push_back({.thing = thing, .map = local->map, .pos = local->pos});
        }
        return stub();
    };
    switch (args.move){
    case FieldMove::CUT:
        return clear(SinnohThing::TREE);
    case FieldMove::ROCK_SMASH:
        return clear(SinnohThing::ROCK);
    case FieldMove::STRENGTH:
        return clear(SinnohThing::BOULDER);
    case FieldMove::SURF:
    case FieldMove::WATERFALL:
    case FieldMove::ROCK_CLIMB:
        break;
    }
    //  The others carry us on, straight ahead.
    const std::optional<TileKind> tile = m_sim.world().tile(ahead);
    const std::optional<TilePos> to = !step.pose_after || step.pose_after->tiles.empty()
        ? std::nullopt : std::optional<TilePos>(story_to_world(m_sim.world(), step.pose_after->map, step.pose_after->tiles.front()));
    const int tiles = to ? straight(at, *to, args.direction) : 0;
    const bool surfing = m_ground != nullptr && m_ground->surfing();
    if (args.move == FieldMove::SURF && (tile != TileKind::WATER || tiles != 1 || surfing)){
        return refused(step, std::format("no water to go on at {}", describe(m_sim.world(), ahead)));
    }
    if (args.move != FieldMove::SURF && (tiles < 2 || standable(m_sim.world(), ahead) || surfing != (args.move == FieldMove::WATERFALL))){
        return refused(step, std::format("no {} at {}", field_move_name(args.move), describe(m_sim.world(), ahead)));
    }
    return cross() ? stub() : refused(step, "no ground after it");
}

std::optional<StoryFailure> SimExecutor::push(const BdspStep& step, const PushArgs& args){
    TilePos at = nearest_tile(m_sim.player().pos);
    const TilePos ahead = at.next(args.direction);
    const std::optional<MapTile> thing = m_ground == nullptr ? std::nullopt : m_ground->to_local(ahead);
    const bool boulder = thing && m_ground->thing_at(SinnohThing::BOULDER, ahead);
    if (!boulder && PokemonBDSP::step(m_sim.world(), at, args.direction)){
        return refused(step, "nothing to push at " + describe(m_sim.world(), ahead));
    }
    for (size_t i = 0; i < args.tiles; i++){
        at = at.next(args.direction);
    }
    const bool there = step.pose_after && step.pose_after->tiles.size() == 1 &&
        story_to_world(m_sim.world(), step.pose_after->map, step.pose_after->tiles.front()) == at;
    if (!there){
        return refused(step, std::format("{} pushes end at {}", args.tiles, describe(m_sim.world(), at)));
    }
    if (boulder){
        m_cleared.push_back({.thing = SinnohThing::BOULDER, .map = thing->map, .pos = thing->pos});
        //  (It may come back to a tile that another push cleared.)
        if (const std::optional<MapTile> lands = m_ground->to_local(at.next(args.direction))){
            std::erase_if(m_cleared, [&](const Obstacle& old){
                return old.thing == SinnohThing::BOULDER && old.map == lands->map && old.pos == lands->pos;
            });
        }
    }
    return cross() ? stub() : refused(step, "no ground after it");
}

std::optional<StoryFailure> SimExecutor::slide(const BdspStep& step, const SlideArgs& args){
    m_sim.tap(args.direction, 50ms, false);
    const TilePos at = nearest_tile(m_sim.player().pos);
    if (at_wall(m_sim.world(), at, args.direction)){
        return refused(step, "a wall at " + describe(m_sim.world(), at.next(args.direction)));
    }
    if (PokemonBDSP::step(m_sim.world(), at, args.direction)){
        return refused(step, "plain floor at " + describe(m_sim.world(), at.next(args.direction)));
    }
    return cross() ? stub() : refused(step, "no ground after it");
}

std::optional<StoryFailure> SimExecutor::fly(const BdspStep& step, const FlyArgs& args){
    const SinnohMap* town = sinnoh_map(args.to);
    if (town == nullptr || town->kind != SinnohMapKind::CITY){
        return refused(step, args.to + " is no town to fly to");
    }
    if (!step.pose_after || step.pose_after->map != args.to){
        return refused(step, "it does not say where we land in " + args.to);
    }
    return cross() ? stub() : refused(step, "no ground after it");
}

//  ride_to_door() (Actions/PokemonBDSP_AutoStoryBicycle.cpp) on the grid.
std::optional<StoryFailure> SimExecutor::ride(const BdspStep& step, const RideArgs& args){
    constexpr size_t MAX_STRETCHES = 60;
    constexpr size_t MAX_SIDESTEPS = 8;
    const bool vertical = args.direction == Direction::NORTH || args.direction == Direction::SOUTH;
    size_t sidesteps = 0;
    for (size_t stretch = 0; stretch < MAX_STRETCHES; stretch++){
        const TilePos before = nearest_tile(m_sim.player().pos);
        const SimMove move = m_sim.hold(args.direction, 8000ms, SimPace::RUN);
        if (move.stop == SimStop::DIALOG){
            m_sim.end_dialogue();
            sidesteps = 0;
            continue;
        }
        if (move.stop == SimStop::WARP){
            //  Which of the doors side by side it is: the poses behind them have the same order.
            //  (Some lead to one tile. The plan does not say which: they are shared out evenly.)
            const TilePos door = nearest_tile(m_sim.player().pos);
            const auto doors_beside = [&](Direction beside){
                size_t doors = 0;
                for (TilePos next = door.next(beside); m_sim.world().tile(next) == TileKind::DOOR; next = next.next(beside)){
                    doors++;
                }
                return doors;
            };
            const size_t before_it = doors_beside(vertical ? Direction::WEST : Direction::NORTH);
            const size_t doors = before_it + 1 + doors_beside(vertical ? Direction::EAST : Direction::SOUTH);
            GridPose ends = step.pose_after ? *step.pose_after : GridPose{};
            std::sort(ends.tiles.begin(), ends.tiles.end(), [&](const TilePos& a, const TilePos& b){
                return vertical ? a.x < b.x : a.y < b.y;
            });
            if (doors < ends.tiles.size()){
                return refused(step, std::format("{} doors at {} lead to {}", doors, describe(m_sim.world(), door), format_grid_pose(ends)));
            }
            ends.tiles = {ends.tiles[before_it * ends.tiles.size() / doors]};
            return cross_to(ends) ? stub() : refused(step, "no ground after it");
        }
        if (nearest_tile(m_sim.player().pos) != before){
            sidesteps = 0;
        }
        if (move.stop != SimStop::BLOCKED){
            continue;
        }
        if (sidesteps >= MAX_SIDESTEPS){
            break;
        }
        const int aside = ride_sidestep(sidesteps++);
        const Direction side = vertical ? (aside > 0 ? Direction::EAST : Direction::WEST) : (aside > 0 ? Direction::SOUTH : Direction::NORTH);
        for (int i = 0; i < std::abs(aside); i++){
            if (m_sim.tap(side, ROUTE_MS_PER_TILE_ACROSS, false).stop == SimStop::DIALOG){
                m_sim.end_dialogue();
            }
        }
    }
    return refused(step, "stuck at " + describe(m_sim.world(), nearest_tile(m_sim.player().pos)));
}



}
}
}
