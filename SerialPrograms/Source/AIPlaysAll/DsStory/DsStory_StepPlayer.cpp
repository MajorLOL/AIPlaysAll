/*  AIPlaysAll Auto Story of the DS games: plays one step of the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "DsStory_BattleData.h"
#include "DsStory_StepPlayer.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{

namespace{


//  In pictures, 60 a second.
const uint32_t UNSEEN_PRESS = 10;       //  the game looks at the buttons every second picture
const uint32_t SURELY_FREE = 8;         //  after this nothing starts by itself any more
const uint32_t ROLLS_ON = 24;           //  longer than a step: the Bicycle rolls downhill
const uint32_t TELL_EVERY = 30;
const uint32_t STUCK_AFTER = 90 * 60;

const uint32_t MOST_DETOURS = 200;      //  on one path
const size_t MOST_DETAILS = 40;

const uint16_t ITEM_BICYCLE = 450;
const uint16_t ITEM_SUPER_REPEL = 76;
const uint16_t ITEM_MAX_REPEL = 77;
const uint16_t ITEM_REPEL = 79;

uint16_t button_of(Facing direction){
    switch (direction){
    case Facing::UP:    return BUTTON_UP;
    case Facing::DOWN:  return BUTTON_DOWN;
    case Facing::LEFT:  return BUTTON_LEFT;
    case Facing::RIGHT: return BUTTON_RIGHT;
    }
    return BUTTON_NONE;
}
const char* name_of(Facing direction){
    switch (direction){
    case Facing::UP:    return "north";
    case Facing::DOWN:  return "south";
    case Facing::LEFT:  return "west";
    case Facing::RIGHT: return "east";
    }
    return "?";
}

bool has_event(const Leg& leg, PathKind kind){
    return std::any_of(leg.events.begin(), leg.events.end(), [kind](const PathEntry& event){ return event.kind == kind; });
}
//  One that the story starts, not one that a trainer does who sees the player.
bool has_battle(const Leg& leg){
    return std::any_of(leg.events.begin(), leg.events.end(), [](const PathEntry& event){
        return event.kind == PathKind::BATTLE && !event.battle.seen_by;
    });
}

//  The game's numbers for what people do on their map.
bool walks_about(uint32_t movement){
    return (movement >= 3 && movement <= 5) || (movement >= 20 && movement <= 44);
}
bool looks_around(uint32_t movement){
    return movement == 2 || (movement >= 6 && movement <= 13) || movement == 18 || movement == 19 || movement == 45 || movement == 46;
}

StorySpot end_of(const StoryPath& path, const StorySpot& from){
    PathCursor cursor{from, WorldSide::FLOOR};
    for (const PathEntry& entry : path){
        advance(cursor, entry);
    }
    return cursor.spot;
}

size_t tiles_of(const StoryPath& path){
    size_t ret = 0;
    for (const PathEntry& entry : path){
        for (const StoryRun& run : entry.runs){
            ret += (size_t)std::abs(run.tiles);
        }
    }
    return ret;
}

bool is_healing(const ItemFacts& facts){
    return facts.hp != 0 && !facts.revives();
}


}



//
//  Small things
//

StepError::StepError(const std::string& problem, std::string state)
    : std::runtime_error(problem)
    , m_state(std::move(state))
{}
LostBattle::LostBattle(std::string opponent, std::string state)
    : StepError("The battle against " + opponent + " was lost.", std::move(state))
    , m_opponent(std::move(opponent))
{}

WatchedConsole::WatchedConsole(DsConsole& console, uint32_t every, std::function<void()> tell)
    : m_console(console)
    , m_every(every)
    , m_left(every)
    , m_tell(std::move(tell))
{}
void WatchedConsole::frame(uint16_t buttons, std::optional<Touch> touch){
    m_console.frame(buttons, touch);
    if (--m_left == 0){
        m_left = m_every;
        if (m_tell){
            m_tell();
        }
    }
}

std::string time_text(uint64_t pictures){
    const uint64_t seconds = pictures / 60;
    const auto two = [](uint64_t number){
        return (number < 10 ? "0" : "") + std::to_string(number);
    };
    const std::string rest = two(seconds % 60);
    if (seconds < 3600){
        return std::to_string(seconds / 60) + ":" + rest;
    }
    return std::to_string(seconds / 3600) + ":" + two(seconds / 60 % 60) + ":" + rest;
}

int fighter_slot(const std::vector<Pokemon>& party, uint16_t starter){
    int ret = -1;
    for (size_t c = 0; c < party.size(); c++){
        const Pokemon& pokemon = party[c];
        if (!pokemon.egg && same_line(pokemon.species, starter) && (ret < 0 || pokemon.level > party[(size_t)ret].level)){
            ret = (int)c;
        }
    }
    return ret;
}

std::vector<std::string> differences(const GameMemory& memory, const StoryState& state, const std::set<uint16_t>& perhaps){
    std::vector<std::string> ret;
    for (const auto& [id, value] : state.vars){
        const uint16_t is = memory.var(id).value_or(0);
        if (is != value){
            ret.emplace_back("variable " + std::to_string(id) + " is " + std::to_string(is) + " instead of " + std::to_string(value));
        }
    }
    for (const auto& [id, value] : state.flags){
        if (memory.flag(id).value_or(false) != value){
            ret.emplace_back("flag " + std::to_string(id) + (value ? " isn't set" : " is set"));
        }
    }
    for (uint16_t trainer : state.beaten){
        if (!perhaps.contains(trainer) && !memory.trainer_defeated(trainer).value_or(false)){
            ret.emplace_back("trainer " + std::to_string(trainer) + " isn't beaten");
        }
    }
    const std::optional<PlayerState> player = memory.player();
    const int badges = player ? player->badge_count() : 0;
    if (badges < state.badges){
        ret.emplace_back(std::to_string(badges) + " badges instead of " + std::to_string(state.badges));
    }
    return ret;
}



StepPlayer::StepPlayer(
    DsConsole& console, const StoryFile& story, const StorySettings& settings,
    StoryProgress& progress, Log log, std::function<void()> tell
)
    : m_console(console, TELL_EVERY, std::move(tell))
    , m_story(story)
    , m_settings(settings)
    , m_progress(progress)
    , m_log(std::move(log))
    , m_menus(m_console, [this](const std::string& text){ detail(text); })
{
    const auto read = [this](const StoryPath& path){
        for (size_t c = 0; c < path.size(); c++){
            const PathEntry& entry = path[c];
            if (entry.kind == PathKind::TRIGGER){
                m_avoid[entry.spot.map].emplace(entry.spot.x, entry.spot.z);
            }
            if (entry.kind == PathKind::BATTLE && entry.battle.hard){
                m_hard_is_told = true;
            }
            if (entry.kind != PathKind::WARP){
                continue;
            }
            m_avoid[entry.spot.map].emplace(entry.spot.x, entry.spot.z);
            const auto there = std::find_if(path.begin() + (ptrdiff_t)c, path.end(), [](const PathEntry& next){ return next.kind == PathKind::MAP; });
            if (there != path.end()){
                m_doors[entry.spot.map].emplace_back(Door{entry.spot, entry.direction, entry.by_step, there->spot.map});
            }
        }
    };
    for (const StoryCheckpoint& checkpoint : story.checkpoints){
        for (const StoryStep& step : checkpoint.steps){
            read(step.path);
            read(step.heal);
            read(step.back);
            for (const StoryDoor& door : step.doors){
                read(door.path);
            }
        }
    }
}

void StepPlayer::fail(const std::string& problem) const{
    throw StepError(problem, look());
}
void StepPlayer::detail(const std::string& text){
    m_details.emplace_back(text);
    while (m_details.size() > MOST_DETAILS){
        m_details.pop_front();
    }
}
std::string StepPlayer::look() const{
    std::string text = "At " + where() + ". " + describe(look_at_screen(memory()));
    if (const std::optional<BattleState> battle = memory().battle()){
        text += "; " + describe(*battle);
    }
    for (const std::string& line : m_details){
        text += "\n" + line;
    }
    return text;
}
std::string StepPlayer::where() const{
    const PlayerState now = player();
    return "(" + std::to_string(now.place.x) + ", " + std::to_string(now.place.z) + ") of " + m_story.map_name(now.place.map);
}

void StepPlayer::picture(uint16_t buttons){
    //  A press that the game missed is missed for as long as it lasts: let go,
    //  and press anew.
    const bool unseen = buttons != BUTTON_NONE && buttons == m_pressing && (memory().frame().held & buttons) != buttons;
    m_pressing = buttons;
    m_unseen = unseen ? m_unseen + 1 : 0;
    if (m_unseen > UNSEEN_PRESS){
        m_unseen = m_unseen >= UNSEEN_PRESS + 4 ? 0 : m_unseen;
        buttons = BUTTON_NONE;
    }
    m_console.frame(buttons, std::nullopt);
}
bool StepPlayer::wait_until(uint32_t pictures, const std::function<bool()>& done){
    for (uint32_t c = 0; c < pictures; c++){
        if (done()){
            return true;
        }
        picture();
    }
    return done();
}

PlayerState StepPlayer::player() const{
    return memory().player().value_or(PlayerState());
}
std::vector<Pokemon> StepPlayer::party() const{
    return memory().party().value_or(std::vector<Pokemon>());
}
Bag StepPlayer::bag() const{
    return memory().bag().value_or(Bag());
}

StepPlayer::Now StepPlayer::now() const{
    const GameMemory& game = memory();
    if (game.scene().scene != Scene::FIELD){
        return Now::BUSY;
    }
    const std::optional<FieldState> field = game.field();
    if (!field || !field->loaded || field->paused || !field->tasks.empty() || game.frame().fade_running){
        return Now::BUSY;
    }
    return field->player_free ? Now::FREE : Now::MOVING;
}

bool StepPlayer::stands_on(const StorySpot& spot, const PlayerState& player) const{
    if (!player.on_map || player.place.x != spot.x || player.place.z != spot.z){
        return false;
    }
    if (spot.level && std::abs(player.height / 8 - *spot.level) > 1.5){
        return false;
    }
    return is_loaded(spot, player);
}
bool StepPlayer::stands_on(const StorySpot& spot) const{
    return stands_on(spot, player());
}
//  The maps outside lie in one grid, and the player's map changes a moment after
//  he has crossed the border.
bool StepPlayer::is_loaded(const StorySpot& spot, const PlayerState& player) const{
    if (spot.map == player.place.map){
        return true;
    }
    const std::optional<MapGrid> grid = memory().grid();
    return grid && grid->map_at(spot.x, spot.z) == spot.map && grid->map_at(player.place.x, player.place.z) == player.place.map;
}

std::optional<MapObject> StepPlayer::person_at(int x, int z, double height) const{
    for (const MapObject& object : memory().objects()){
        if (
            object.id != MapObject::PLAYER && object.id != MapObject::FOLLOWER && object.id != MapObject::CAMERA &&
            object.x == x && object.z == z && std::abs(object.height - height) < 16
        ){
            return object;
        }
    }
    return std::nullopt;
}
std::optional<MapObject> StepPlayer::person(int id) const{
    const uint16_t map = player().place.map;
    for (const MapObject& object : memory().objects()){
        if (object.id == (uint32_t)id && object.map == map){
            return object;
        }
    }
    return std::nullopt;
}

void StepPlayer::look_at_party(){
    if (!memory().ready()){
        return;
    }
    const std::optional<PlayerState> player = memory().player();
    if (player){
        m_progress.badges = player->badge_count();
    }
    const std::optional<std::vector<Pokemon>> party = memory().party();
    const int slot = party ? fighter_slot(*party, m_settings.starter) : -1;
    if (slot < 0){
        return;
    }
    const Pokemon& fighter = (*party)[(size_t)slot];
    m_progress.level = fighter.level;
    m_progress.hp = fighter.hp;
    m_progress.max_hp = fighter.max_hp;
    if (const std::optional<BattleState> battle = memory().battle()){
        const Battler* battler = battle->battler(0);
        if (battler != nullptr && battler->party_slot == slot && battler->max_hp > 0){
            m_progress.level = battler->level;
            m_progress.hp = battler->hp;
            m_progress.max_hp = battler->max_hp;
        }
    }
}



//
//  Walking
//

void StepPlayer::follow(const StoryPath& path, const StorySpot& from, const Enough& enough, bool beside_will_do){
    Track track;
    track.beside_will_do = beside_will_do;
    track.legs = legs_of(path, from);
    track.end = end_of(path, from);
    track.path = &path;
    follow(track, enough);
}

void StepPlayer::follow(Track& track, const Enough& enough){
    got_on(track);
    look_after(track);
    uint64_t battles = m_progress.battles;
    while (true){
        if (m_progress.battles != battles){
            battles = m_progress.battles;
            track.since = m_console.frames();
        }
        if (m_console.frames() - track.since > STUCK_AFTER){
            fail("The player doesn't get on any more.");
        }
        if (track.detours > MOST_DETOURS){
            fail("The player doesn't get along his way.");
        }
        forget_beaten(track);
        switch (walk(track)){
        case Walked::BUSY:{
            const Place place = player().place;
            settle(track);
            if (m_progress.battles == battles){
                look_where_it_led(track, place);
            }
            look_after(track);
            track.since = m_console.frames();
            if (enough && enough()){
                return;
            }
            break;
        }
        case Walked::HERE:
            act(track);
            break;
        case Walked::BLOCKED:
            blocked(track);
            break;
        case Walked::OFF:
            must_rejoin(track);
            break;
        case Walked::ON:
            if (would_roll(player())){
                //  He can't stay anywhere, and the next way begins where he is.
                if (!settle(track).busy){
                    return;
                }
                look_after(track);
                break;
            }
            if (now() == Now::MOVING && !stands_on(track.end)){
                picture();
                break;
            }
            if (!stands_on(track.end)){
                must_rejoin(track);
                break;
            }
            //  A wild Pokemon or a trainer comes when the last step is over.
            if (settle(track).busy){
                look_after(track);
                if (enough && enough()){
                    return;
                }
            }else if (stands_on(track.end)){
                return;
            }
            break;
        }
    }
}

//  A trainer who came up to the player needn't be talked to any more.
void StepPlayer::forget_beaten(Track& track) const{
    for (size_t c = track.next; c < track.legs.size(); c++){
        const Leg& leg = track.legs[c];
        if (leg.kind != Leg::Kind::PRESS_A || leg.what.object < 0 || leg.moves_on() || leg.events.empty()){
            continue;
        }
        const bool is_over = std::all_of(leg.events.begin(), leg.events.end(), [this](const PathEntry& event){
            return event.kind == PathKind::BATTLE && !event.battle.trainers.empty() &&
                std::all_of(event.battle.trainers.begin(), event.battle.trainers.end(), [this](uint16_t trainer){
                    return memory().trainer_defeated(trainer).value_or(false);
                });
        });
        if (is_over){
            track.legs.erase(track.legs.begin() + (ptrdiff_t)c);
            return;
        }
    }
}

//  A trainer who came up to the player may stand where the path ends.
bool StepPlayer::ends_beside(Track& track) const{
    const PlayerState player = this->player();
    if (!track.beside_will_do || track.end.level || !is_loaded(track.end, player) || now() != Now::FREE){
        return false;
    }
    for (size_t c = track.next; c < track.legs.size(); c++){
        if (track.legs[c].gate){
            return false;
        }
    }
    if (
        std::abs(track.end.x - player.place.x) + std::abs(track.end.z - player.place.z) != 1 ||
        !person_at(track.end.x, track.end.z, player.height)
    ){
        return false;
    }
    track.legs.clear();
    track.next = 0;
    track.end = StorySpot{player.place.map, player.place.x, player.place.z, std::nullopt};
    return true;
}

//  A trainer who walks about met the player earlier than in the story file, and
//  stands in a narrow way now. Nobody else waits at its end.
bool StepPlayer::ends_early(Track& track) const{
    const PlayerState player = this->player();
    const std::vector<StoryRival>& rivals = m_story.checkpoints[m_checkpoint].steps[m_step].beat;
    if (!track.beside_will_do || rivals.empty() || track.end.level || !is_loaded(track.end, player) || now() != Now::FREE){
        return false;
    }
    for (size_t c = track.next; c < track.legs.size(); c++){
        if (track.legs[c].gate){
            return false;
        }
    }
    for (const StoryRival& rival : rivals){
        if (!memory().trainer_defeated(rival.trainer).value_or(false)){
            return false;
        }
    }
    track.legs.clear();
    track.next = 0;
    track.end = StorySpot{player.place.map, player.place.x, player.place.z, std::nullopt};
    return true;
}

//  The dark Gym of Ecruteak City drops who steps beside its way, back to its
//  door. Nothing in the memory that is read tells where: the program learns it.
void StepPlayer::look_where_it_led(Track& track, const Place& from){
    const PlayerState player = this->player();
    if (player.place.map != from.map || std::abs(player.place.x - from.x) + std::abs(player.place.z - from.z) <= 3){
        return;
    }
    track.detours += 10;
    const std::pair<int, int> tile(from.x, from.z);
    std::set<std::pair<int, int>> walked;
    for (const StoryCheckpoint& checkpoint : m_story.checkpoints){
        for (const StoryStep& step : checkpoint.steps){
            for (const Leg& leg : legs_of(step.path, step.from)){
                for (const StorySpot& spot : {leg.from, leg.to}){
                    if (spot.map == from.map && !spot.level){
                        walked.emplace(spot.x, spot.z);
                    }
                }
            }
        }
    }
    if (walked.contains(tile)){
        return;
    }
    detail("There is no floor at (" + std::to_string(from.x) + ", " + std::to_string(from.z) + ").");
    m_known[from.map] = std::move(walked);
    m_holes[from.map].emplace(tile);
    //  The way that led over it was found by the program.
    size_t first = track.next;
    for (size_t c = track.next; c < track.legs.size() && !track.legs[c].gate; c++){
        const Leg& leg = track.legs[c];
        if ((leg.from.x == from.x && leg.from.z == from.z) || (leg.to.x == from.x && leg.to.z == from.z)){
            first = c + 1;
        }
    }
    if (first > track.next){
        track.legs.erase(track.legs.begin(), track.legs.begin() + (ptrdiff_t)first);
        track.next = 0;
    }
}

void StepPlayer::got_on(Track& track){
    track.since = m_console.frames();
    track.waits = 0;
}

//  Along the way from the next leg on, as far as nothing may be left out. Or he
//  was pushed back a little.
bool StepPlayer::find_place(Track& track, const PlayerState& player) const{
    for (size_t c = track.next; c < track.legs.size(); c++){
        if (stands_on(track.legs[c].from, player)){
            track.next = c;
            return true;
        }
        if (track.legs[c].gate){
            //  A platform or a warp may have been faster than the look at it.
            const Leg& leg = track.legs[c];
            const bool is_far = leg.after.map != leg.from.map || std::abs(leg.after.x - leg.from.x) + std::abs(leg.after.z - leg.from.z) > 3;
            if (leg.kind != Leg::Kind::PRESS_A && is_far && stands_on(leg.after, player)){
                track.next = c + 1;
                return true;
            }
            return false;
        }
    }
    if (stands_on(track.end, player)){
        track.next = track.legs.size();
        return true;
    }
    for (size_t c = track.next; c > 0 && track.next - c < 12 && !track.legs[c - 1].gate; c--){
        if (stands_on(track.legs[c - 1].from, player)){
            track.next = c - 1;
            return true;
        }
    }
    return false;
}

StepPlayer::Walked StepPlayer::walk(Track& track){
    uint32_t still = 0;
    while (!track.is_over()){
        const Leg& leg = track.leg();
        const PlayerState player = this->player();
        const Now doing = now();
        const bool is_there = leg.walks() && stands_on(leg.to, player);
        if (doing == Now::BUSY){
            return is_there && !leg.quiet ? Walked::HERE : Walked::BUSY;
        }
        if (!leg.walks()){
            return Walked::HERE;
        }
        if (is_there){
            if (!leg.quiet){
                return Walked::HERE;
            }
            const bool somebody_looks = has_event(leg, PathKind::BATTLE);
            track.next++;
            got_on(track);
            still = 0;
            if (somebody_looks && !wait_until(60, [&]{ return now() != Now::MOVING; })){
                continue;
            }
            if (somebody_looks && now() == Now::FREE){
                beat_who_looked_away(leg);
            }
            continue;
        }

        if (stands_on(leg.from, player)){
            //  The step before this one takes its time, and so does a turn.
            still++;
            const bool looks = still > 20 && still % 8 == 0 && player.facing == leg.direction;
            if (looks && !leg.from.level){
                const Place ahead = next_to(player.place, leg.direction, leg.kind == Leg::Kind::JUMP ? std::abs(leg.to.x - leg.from.x + leg.to.z - leg.from.z) : 1);
                if (person_at(ahead.x, ahead.z, player.height)){
                    return Walked::BLOCKED;
                }
            }
            if (still > 80){
                return Walked::BLOCKED;
            }
            picture(buttons_for(track, player));
            continue;
        }

        //  In the air over a ledge, or somebody moves him.
        if (doing == Now::MOVING && still < 600){
            still++;
            picture(leg.kind == Leg::Kind::JUMP ? button_of(leg.direction) : (uint16_t)BUTTON_NONE);
            continue;
        }
        if (!find_place(track, player)){
            return Walked::OFF;
        }
        still = 0;
    }
    return Walked::ON;
}

//  Mud that only the Bicycle in its fast gear gets up, after some tiles.
bool StepPlayer::is_slope_ahead(const Track& track, const PlayerState& player) const{
    if (TileKind::is_slope(player.tile)){
        return true;
    }
    for (size_t c = track.next; c < track.legs.size() && c < track.next + 16; c++){
        const Leg& leg = track.legs[c];
        if (!leg.walks()){
            return false;
        }
        const std::optional<Tile> tile = memory().tile(leg.to.x, leg.to.z);
        if (tile && leg.direction == Facing::UP && TileKind::is_slope(tile->behaviour)){
            return true;
        }
    }
    return false;
}
uint16_t StepPlayer::buttons_for(const Track& track, const PlayerState& player) const{
    const uint16_t pad = button_of(track.leg().direction);
    if (player.avatar == Avatar::WALKING){
        return (uint16_t)(player.running_shoes ? pad | BUTTON_B : pad);
    }
    //  On the Bicycle each press of B changes the gear. In the slow one it
    //  stops where it should.
    if (player.avatar == Avatar::CYCLING && m_console.frames() % 24 < 4 && is_slope_ahead(track, player) != player.fast_gear){
        return (uint16_t)(pad | BUTTON_B);
    }
    return pad;
}

//  The next leg is no step, or he stands where something should come up.
void StepPlayer::act(Track& track){
    const Leg leg = track.leg();
    if (leg.walks()){
        finish(track);
        return;
    }
    const PlayerState before = player();
    if (now() == Now::MOVING && !(leg.kind == Leg::Kind::PRESS_A && would_roll(before) && stands_on(leg.from, before))){
        picture();
        return;
    }
    if (!stands_on(leg.from, before)){
        if (!find_place(track, before)){
            must_rejoin(track);
        }
        return;
    }
    if (has_battle(leg)){
        heal_from_bag(0.7, false);
    }

    const auto goes = [&]{
        const PlayerState after = player();
        return now() == Now::BUSY || !(after.place == before.place) || std::abs(after.height - before.height) >= 8;
    };
    switch (leg.kind){
    case Leg::Kind::PRESS_A:
        press_a(track);
        return;
    case Leg::Kind::PUSH:
        push(track);
        return;
    case Leg::Kind::SLIDE:
        slide(track);
        return;
    case Leg::Kind::BICYCLE:
        ride(leg.what.on);
        track.next++;
        got_on(track);
        return;
    default:
        break;
    }
    if (leg.kind == Leg::Kind::WARP && leg.what.by_step){
        finish(track);
        return;
    }
    if (!press_towards(leg.direction, 120, goes)){
        nothing_came(track);
        return;
    }
    if (leg.kind != Leg::Kind::WARP){
        //  Onto another side of the world, or down with the water. Something else
        //  may have come up before it, an egg that hatches.
        const auto is_over = [&]{ return now() == Now::FREE && (stands_on(leg.to) || stands_on(leg.from)); };
        for (uint32_t c = 0; c < 8 && !wait_until(c == 0 ? 60 : 240, is_over); c++){
            settle(track);
        }
        if (!stands_on(leg.to)){
            if (++track.tries > 5){
                fail("The player doesn't get from " + to_string(leg.from) + " to " + to_string(leg.to) + ".");
            }
            return;
        }
    }
    finish(track);
}

//  All that comes of a leg, until the player can go on.
void StepPlayer::finish(Track& track){
    const Leg leg = track.leg();
    const bool moves_on = leg.moves_on();
    const auto is_there = [&]{ return stands_on(leg.after); };

    Settled settled = settle(track);
    if (leg.must){
        //  It may begin a moment later, and it may carry him without a script.
        for (uint32_t round = 0; round < 20; round++){
            if (settled.busy ? !moves_on || is_there() : round > 0){
                break;
            }
            if (!wait_until(settled.busy ? 180 : 45, [&]{ return now() == Now::BUSY || (moves_on && is_there()); })){
                break;
            }
            const Settled more = settle(track);
            settled.busy = true;
            settled.other_battle = settled.other_battle || more.other_battle;
        }
        const bool came = moves_on ? !stands_on(leg.to) || is_there() : settled.busy && !settled.other_battle;
        if (!came){
            nothing_came(track);
            return;
        }
    }
    if (has_event(leg, PathKind::HEAL) && health() < 1 && track.tries < 3 && stands_on(leg.to)){
        detail("The nurse didn't heal. Again.");
        track.tries++;
        return;
    }
    track.next++;
    track.tries = 0;
    got_on(track);
    look_after(track);
}

//  Where something should come up, nothing did.
void StepPlayer::nothing_came(Track& track){
    const Leg leg = track.leg();
    track.tries++;
    if (leg.moves_on() || !leg.walks()){
        if (track.tries > 3){
            fail("Nothing happens at " + to_string(leg.to) + ", where the story goes on.");
        }
        detail("Nothing happens at " + to_string(leg.to) + ". Again.");
        if (leg.walks()){
            step_back(track);
        }
        return;
    }
    if (track.tries == 1 && leg.kind == Leg::Kind::STEP){
        step_back(track);
        return;
    }
    //  Then it is over already, and what the game remembers will tell.
    detail("Nothing happens at " + to_string(leg.to) + ", and the player goes on.");
    track.next++;
    track.tries = 0;
    got_on(track);
}

void StepPlayer::step_back(Track& track){
    const Leg leg = track.leg();
    Leg back;
    back.kind = Leg::Kind::STEP;
    back.direction = opposite(leg.direction);
    back.side = leg.side;
    back.from = leg.to;
    back.to = leg.from;
    back.after = leg.from;
    track.legs.insert(track.legs.begin() + (ptrdiff_t)track.next, back);
    track.detours++;
}



//
//  Something is in the way
//

WaySearch StepPlayer::search_from(const PlayerState& player) const{
    WaySearch search;
    search.from = player.place;
    search.height = player.height;
    search.surfing = player.avatar == Avatar::SURFING;
    search.beaten = [this](uint16_t trainer){ return memory().trainer_defeated(trainer).value_or(false); };
    const std::optional<MapGrid> grid = memory().grid();
    for (const auto& [map, places] : m_avoid){
        for (const std::pair<int, int>& place : places){
            if (map == player.place.map || (grid && grid->map_at(place.first, place.second) == map)){
                search.avoid.emplace(place);
            }
        }
    }
    const auto known = m_known.find(player.place.map);
    if (known != m_known.end()){
        search.known = known->second;
    }
    const auto holes = m_holes.find(player.place.map);
    if (holes != m_holes.end()){
        search.avoid.insert(holes->second.begin(), holes->second.end());
    }
    return search;
}

bool StepPlayer::rejoin(Track& track, bool around){
    const PlayerState player = this->player();
    track.detours++;
    if (player.place.map == 0 && !player.on_map){
        return false;
    }

    WaySearch search = search_from(player);
    search.no_use = track.no_use;
    //  Any place on the rest of the path will do, up to the next one that can't
    //  be left out.
    const size_t size = track.legs.size();
    size_t last = track.next;
    while (last < size && !track.legs[last].gate){
        last++;
    }
    std::vector<size_t> steps_on;       //  a step that starts something may be done from any side
    for (size_t c = track.next + (around ? 1 : 0); c <= last; c++){
        const StorySpot& spot = c < size ? track.legs[c].from : track.end;
        if (spot.level){
            return false;               //  floors above each other, and walls
        }
        if (is_loaded(spot, player)){
            search.goals.emplace_back(WayGoal{spot.x, spot.z, (int)(last - c), c});
        }
    }
    if (last < size && track.legs[last].kind == Leg::Kind::STEP && !track.legs[last].to.level && is_loaded(track.legs[last].to, player)){
        search.goals.emplace_back(WayGoal{track.legs[last].to.x, track.legs[last].to.z, 0, size + 1});
    }
    if (search.goals.empty()){
        return false;
    }

    std::optional<Way> way = find_way(memory(), search);
    if (!way){
        const auto holes = m_holes.find(player.place.map);
        search.avoid = holes == m_holes.end() ? std::set<std::pair<int, int>>() : holes->second;
        way = find_way(memory(), search);
    }
    if (!way && !around){
        way = find_way_towards(memory(), search);
        if (way){
            way->goal = track.next;     //  and from there another search
        }
    }
    if (!way){
        return false;
    }
    if (way->goal > size && !way->legs.empty()){
        //  Its last step is the one that the story wants.
        Leg& step = way->legs.back();
        const Leg& wanted = track.legs[last];
        step.to = wanted.to;
        step.after = wanted.after;
        step.events = wanted.events;
        step.quiet = wanted.quiet;
        step.must = wanted.must;
        step.gate = wanted.gate;
        way->goal = last + 1;
    }
    track.legs.erase(track.legs.begin(), track.legs.begin() + (ptrdiff_t)std::min(way->goal, size));
    track.legs.insert(track.legs.begin(), way->legs.begin(), way->legs.end());
    track.next = 0;
    return true;
}
void StepPlayer::must_rejoin(Track& track){
    if (ends_beside(track) || rejoin(track, false)){
        return;
    }
    //  Somebody may stand in the only way.
    const auto goes = [&]{ return now() == Now::BUSY; };
    for (uint32_t round = 0; round < 3; round++){
        if (wait_until(180, goes) || rejoin(track, false)){
            return;
        }
    }
    const StorySpot& to = track.is_over() ? track.end : track.leg().from;
    fail("The player is beside his way, and there is no way back to " + to_string(to) + ".");
}

void StepPlayer::blocked(Track& track){
    const Leg leg = track.leg();
    const PlayerState player = this->player();
    track.waits++;
    std::optional<MapObject> somebody;
    Place ahead = player.place;
    if (!leg.from.level){
        ahead = next_to(player.place, leg.direction, std::max(1, std::abs(leg.to.x - leg.from.x + leg.to.z - leg.from.z)));
        somebody = person_at(ahead.x, ahead.z, player.height);
    }
    if (somebody){
        const auto is_gone = [&]{
            return now() == Now::BUSY || !person_at(ahead.x, ahead.z, player.height);
        };
        //  A trainer who came up to the player stands where the path ends.
        const bool is_end = track.next + 1 == track.legs.size() && leg.quiet && ahead.x == track.end.x && ahead.z == track.end.z;
        if (is_end && (track.beside_will_do || track.waits > 3)){
            track.end = StorySpot{player.place.map, player.place.x, player.place.z, std::nullopt};
            track.next++;
            return;
        }
        if (track.waits == 1 && wait_until(90, is_gone)){
            return;
        }
        if (rejoin(track, true)){
            return;
        }
        if (ends_early(track)){
            return;
        }
        if (track.waits < 5){
            wait_until(300, is_gone);
            return;
        }
        if (track.waits == 5){
            //  Who talks turns round, and may go another way then.
            if (face(leg.direction) && press_button(BUTTON_A)){
                settle(track);
            }
            return;
        }
        if (track.waits < 9){
            wait_until(900, is_gone);
            return;
        }
        fail("Somebody stands in the way at (" + std::to_string(ahead.x) + ", " + std::to_string(ahead.z) + ") and doesn't go.");
    }
    if (track.waits < 3){
        return;         //  a press may have been lost
    }
    track.no_use.emplace(player.place.x, player.place.z, leg.direction);
    if (!rejoin(track, true)){
        fail("The player can't go " + std::string(name_of(leg.direction)) + " from here.");
    }
}



//
//  Presses
//

bool StepPlayer::press_towards(Facing direction, uint32_t pictures, const std::function<bool()>& done){
    for (uint32_t c = 0; c < pictures; c++){
        if (done()){
            return true;
        }
        picture(button_of(direction));
    }
    return done();
}

//  Until the game does something with it.
bool StepPlayer::press_button(uint16_t button){
    for (uint32_t c = 0; c < 40 && (memory().frame().held & button) == 0; c++){
        picture(button);
    }
    return wait_until(16, [&]{ return now() == Now::BUSY; });
}

//  On the Cycling Road he rolls down as soon as nothing is pressed. Against
//  somebody he stays where he is.
bool StepPlayer::would_roll(const PlayerState& player) const{
    return player.avatar == Avatar::CYCLING && TileKind::is_bridge(player.tile);
}
bool StepPlayer::press_a_against(Facing direction){
    const Place place = player().place;
    for (uint32_t c = 0; c < 120; c++){
        const PlayerState player = this->player();
        if (now() == Now::BUSY){
            return true;
        }
        if (!(player.place == place)){
            return false;
        }
        const bool presses = player.facing == direction && c % 8 < 4;
        picture((uint16_t)(button_of(direction) | (presses ? BUTTON_A : BUTTON_NONE)));
    }
    return now() == Now::BUSY;
}

//  Only turns. False: he went instead, or something came up.
bool StepPlayer::face(Facing direction){
    const Place place = player().place;
    if (player().facing != direction){
        //  Out of a walk he would go that way at once; who stands turns first.
        wait_until(60, [&]{ return now() == Now::BUSY || (now() == Now::FREE && this->player().motion == Motion::NONE); });
    }
    for (uint32_t c = 0; c < 60; c++){
        const PlayerState player = this->player();
        if (now() == Now::BUSY || !(player.place == place)){
            return false;
        }
        if (player.facing == direction){
            break;
        }
        picture(button_of(direction));
    }
    return wait_until(40, [&]{ return now() != Now::MOVING; }) && now() == Now::FREE && player().place == place && player().facing == direction;
}

void StepPlayer::press_a(Track& track){
    const Leg leg = track.leg();
    const Place ahead{0, leg.what.spot.x, leg.what.spot.z};
    const Place behind = next_to(ahead, leg.direction);

    //  Is he still there? Behind a counter he is one tile further.
    const auto moved = [&]() -> std::optional<MapObject>{
        if (leg.what.object < 0){
            return std::nullopt;
        }
        const std::optional<MapObject> object = person(leg.what.object);
        if (!object || (object->x == ahead.x && object->z == ahead.z)){
            return std::nullopt;
        }
        const std::optional<Tile> tile = memory().tile(ahead.x, ahead.z);
        if (object->x == behind.x && object->z == behind.z && (!tile || tile->blocked)){
            return std::nullopt;
        }
        return object;
    };
    if (leg.what.object >= 0 && !person(leg.what.object)){
        wait_until(120, [&]{ return now() == Now::BUSY || person(leg.what.object); });
    }
    if (const std::optional<MapObject> object = moved()){
        if (const std::optional<Facing> direction = side_of(*object)){
            Leg& here = track.legs[track.next];
            here.direction = *direction;
            here.what.spot = StorySpot{object->map, object->x, object->z, std::nullopt};
            return;
        }
        //  One who walks up and down comes by again.
        const bool rolls = would_roll(player());
        if (++track.chases % 3 == 0 && !rolls){
            wait_until(900, [&]{
                const std::optional<MapObject> still = person(leg.what.object);
                return now() == Now::BUSY || !still || side_of(*still);
            });
            return;
        }
        if (object->moving && !rolls){
            wait_until(40, [&]{
                const std::optional<MapObject> still = person(leg.what.object);
                return now() == Now::BUSY || !still || !still->moving;
            });
        }
        if (!walk_up_to(track, *object)){
            if (++track.waits > 12){
                fail("There is no way to person " + std::to_string(leg.what.object) + ", who has gone away.");
            }
            wait_until(90, [&]{ return now() == Now::BUSY; });
        }
        return;
    }

    std::vector<ItemStack> things;
    const Bag before = bag();
    for (const PathEntry& event : leg.events){
        if (event.kind == PathKind::ITEM){
            things.emplace_back(ItemStack{event.item.item, before.count(event.item.item)});
        }
    }

    bool began = would_roll(player()) && person_at(ahead.x, ahead.z, player().height) && press_a_against(leg.direction);
    for (uint32_t c = 0; c < 6 && !began; c++){
        if (!face(leg.direction)){
            return;         //  the next look tells where he is now
        }
        if (moved()){
            return;
        }
        began = press_button(BUTTON_A);
    }
    if (!began){
        if (++track.tries > 3){
            fail("Nothing happens when A is pressed towards the " + std::string(name_of(leg.direction)) + " of " + to_string(leg.from) + ".");
        }
        wait_until(60, [&]{ return now() == Now::BUSY; });
        return;
    }
    const size_t legs = track.next;
    const uint32_t tries = track.tries;
    const uint64_t battles = m_progress.battles;
    finish(track);
    if (track.next == legs){
        return;
    }
    //  An egg or a poisoned Pokemon may have come up at this very press.
    const bool fights = std::any_of(leg.events.begin(), leg.events.end(), [](const PathEntry& event){
        return event.kind == PathKind::BATTLE && !event.battle.perhaps && !event.battle.seen_by;
    });
    if (fights && m_progress.battles == battles && tries < 2 && !leg.moves_on() && stands_on(leg.from)){
        detail("The battle didn't begin. Again.");
        track.next = legs;
        track.tries = tries + 1;
        return;
    }
    if (things.empty()){
        return;
    }
    //  What he got must be in the bag.
    const Bag after = bag();
    for (const ItemStack& thing : things){
        if (after.count(thing.item) <= thing.count){
            detail(std::string("The bag didn't get a ") + item_name(thing.item) + ".");
            if (tries < 2 && !leg.moves_on() && stands_on(leg.from)){
                track.next = legs;
                track.tries = tries + 1;
            }
            return;
        }
    }
}

//  Where he stands when he is right beside the player.
std::optional<Facing> StepPlayer::side_of(const MapObject& object) const{
    const PlayerState player = this->player();
    for (Facing direction : {Facing::UP, Facing::DOWN, Facing::LEFT, Facing::RIGHT}){
        const Place beside = next_to(player.place, direction);
        if (object.x == beside.x && object.z == beside.z && std::abs(object.height - player.height) < 16){
            return direction;
        }
    }
    return std::nullopt;
}

//  Somebody who walks about: to one of the tiles beside him.
bool StepPlayer::walk_up_to(Track& track, const MapObject& object){
    const PlayerState player = this->player();
    WaySearch search = search_from(player);
    const Place place{object.map, object.x, object.z};
    for (Facing direction : {Facing::UP, Facing::DOWN, Facing::LEFT, Facing::RIGHT}){
        const Place beside = next_to(place, direction, -1);
        const std::optional<Tile> tile = memory().tile(beside.x, beside.z);
        if (!tile){
            continue;
        }
        if (!tile->blocked){
            search.goals.emplace_back(WayGoal{beside.x, beside.z, 0, (size_t)direction});
        }else if (TileKind::is_counter(tile->behaviour)){
            const Place before = next_to(place, direction, -2);
            search.goals.emplace_back(WayGoal{before.x, before.z, 0, (size_t)direction});
        }
    }
    if (search.goals.empty()){
        return false;
    }
    std::optional<Way> way = find_way(memory(), search);
    if (!way){
        return false;
    }
    Leg leg = track.leg();
    const bool stays = !leg.moves_on();
    leg.direction = (Facing)way->goal;
    if (!way->legs.empty()){
        leg.from = way->legs.back().to;
    }else{
        leg.from = StorySpot{player.place.map, player.place.x, player.place.z, std::nullopt};
    }
    leg.to = leg.from;
    if (stays){
        leg.after = leg.from;
    }
    const Place ahead = next_to(leg.from.place(), leg.direction);
    leg.what.spot = StorySpot{object.map, ahead.x, ahead.z, std::nullopt};
    track.detours++;
    track.legs.erase(track.legs.begin(), track.legs.begin() + (ptrdiff_t)track.next + 1);
    track.legs.insert(track.legs.begin(), leg);
    track.legs.insert(track.legs.begin(), way->legs.begin(), way->legs.end());
    track.next = 0;
    return true;
}

//  Against a boulder, or a part of a puzzle. One press: what it moves goes one
//  tile, and mostly the player stays.
void StepPlayer::push(Track& track){
    const Leg leg = track.leg();
    const Place place = player().place;
    std::map<std::pair<uint32_t, uint16_t>, std::pair<int, int>> before;
    for (const MapObject& object : memory().objects()){
        before[{object.id, object.map}] = {object.x, object.z};
    }
    const auto moved = [&]{
        if (!(player().place == place)){
            return true;
        }
        for (const MapObject& object : memory().objects()){
            const auto found = before.find({object.id, object.map});
            if (
                object.id != MapObject::PLAYER && object.id != MapObject::FOLLOWER && found != before.end() &&
                found->second != std::make_pair(object.x, object.z) &&
                std::abs(found->second.first - place.x) + std::abs(found->second.second - place.z) <= 2
            ){
                return true;
            }
        }
        return false;
    };
    const Place ahead = next_to(place, leg.direction);
    const std::optional<MapObject> thing = person_at(ahead.x, ahead.z, player().height);
    const auto stays = [&]{
        const std::optional<MapObject> still = person_at(ahead.x, ahead.z, player().height);
        return !moved() && (thing ? still && still->id == thing->id : leg.events.empty());
    };
    if (!press_towards(leg.direction, 120, [&]{ return now() == Now::BUSY || moved(); })){
        //  Strength may not be on: something else came up when he wanted it.
        if (track.tries == 0 && person_at(ahead.x, ahead.z, player().height) && press_button(BUTTON_A)){
            track.tries++;
            settle(track);
            return;
        }
        nothing_came(track);
        return;
    }
    const std::optional<FieldState> field = memory().field();
    if (stays() && (battle_begins() || (field && field->has_task(FieldTask::SCRIPT)))){
        //  An egg or a poisoned Pokemon came up at this very press.
        settle(track);
        if (stays()){
            nothing_came(track);
            return;
        }
        //  Or a scene that the push began, which is over now.
        track.next++;
        track.tries = 0;
        got_on(track);
        look_after(track);
        return;
    }
    wait_until(180, [&]{ return now() != Now::MOVING; });
    finish(track);
}

//  One press. How far it goes the ice says.
void StepPlayer::slide(Track& track){
    const Leg leg = track.leg();
    const Place place = player().place;
    const auto goes = [&]{ return now() == Now::BUSY || !(player().place == place); };
    if (!press_towards(leg.direction, 90, goes)){
        nothing_came(track);
        return;
    }
    wait_until(1200, [&]{ return now() != Now::MOVING; });
    const bool was_busy = settle(track).busy;
    const PlayerState player = this->player();
    track.tries = 0;
    if (was_busy && stands_on(leg.from, player)){
        return;             //  something came up before he was gone
    }
    if (stands_on(leg.to, player)){
        track.next++;
        got_on(track);
        return;
    }
    //  Up a slope he comes back a tile, and the story file counts that one too.
    StorySpot stopped = leg.to;
    add_step(stopped, leg.side, leg.direction, -2);
    if (!stands_on(stopped, player) || track.path == nullptr || leg.what.told){
        detail("The slide over the ice ended at another place than it should.");
        track.detours += 10;
        return;             //  the next look finds another way
    }
    PathCursor cursor{stopped, leg.side};
    for (size_t c = leg.entry + 1; c < track.path->size(); c++){
        advance(cursor, (*track.path)[c]);
    }
    track.legs = legs_of(*track.path, stopped, leg.side, leg.entry + 1);
    track.end = cursor.spot;
    track.next = 0;
    got_on(track);
}

void StepPlayer::ride(bool on){
    const auto is_done = [&]{ return (player().avatar == Avatar::CYCLING) == on; };
    if (is_done()){
        return;
    }
    calm_down();
    if (bag().registered != ITEM_BICYCLE){
        m_menus.register_item(ITEM_BICYCLE);
    }
    for (uint32_t c = 0; c < 4; c++){
        const bool used = m_menus.use_registered();
        if (wait_until(used ? 240 : 30, is_done)){
            calm_down();
            return;
        }
        calm_down();
    }
    fail(on ? "The player doesn't get on the Bicycle." : "The player doesn't get off the Bicycle.");
}



//
//  What comes up
//

ScriptAnswers StepPlayer::answers_for(const Track& track) const{
    ScriptAnswers answers = refuse_everything();
    std::vector<ScriptAnswer> again;
    for (size_t c = track.next; c < track.legs.size(); c++){
        for (const PathEntry& event : track.legs[c].events){
            if (event.kind != PathKind::QUESTION){
                continue;
            }
            const StoryQuestion& question = event.question;
            std::set<uint16_t> messages{question.message};
            const auto same = m_story.same_questions.find(question.bank);
            if (same != m_story.same_questions.end() && same->second.contains(question.message)){
                messages = same->second;
            }
            for (uint16_t message : messages){
                ScriptAnswer answer;
                answer.bank = question.bank;
                answer.message = message;
                answer.value = question.line;
                answer.by_row = true;
                answers.answers.emplace_back(answer);
                answer.every_time = true;
                again.emplace_back(answer);
            }
        }
    }
    answers.answers.insert(answers.answers.end(), again.begin(), again.end());
    //  "Use Cut?"
    if (!track.is_over() && (track.leg().kind == Leg::Kind::PUSH || (track.leg().kind == Leg::Kind::PRESS_A && track.leg().what.move != 0))){
        answers.yes_no = true;
    }
    return answers;
}

StepPlayer::Settled StepPlayer::settle(const Track& track){
    Settled ret;
    ScriptAnswers answers = answers_for(track);
    for (uint32_t round = 0; round < 300; round++){
        uint32_t free = 0;
        uint32_t moving = 0;
        while (true){
            const Now doing = now();
            if (doing == Now::BUSY){
                break;
            }
            free = doing == Now::FREE ? free + 1 : 0;
            moving = doing == Now::MOVING ? moving + 1 : 0;
            if (free >= SURELY_FREE || moving >= ROLLS_ON){
                return ret;
            }
            picture();
        }
        ret.busy = true;
        if (battle_begins()){
            if (fight()){
                const std::set<uint16_t> here = [&]{
                    std::set<uint16_t> trainers;
                    if (!track.is_over()){
                        for (const PathEntry& event : track.leg().events){
                            if (event.kind == PathKind::BATTLE && !event.battle.seen_by){
                                trainers.insert(event.battle.trainers.begin(), event.battle.trainers.end());
                                trainers.insert((uint16_t)0);       //  the legendary ones have no trainer
                            }
                        }
                    }
                    return trainers;
                }();
                ret.other_battle = ret.other_battle || !here.contains(m_last_trainer);
            }
            continue;
        }
        const TextEnd end = m_menus.advance_text(answers);
        switch (end.why){
        case TextEnd::Why::FREE:
        case TextEnd::Why::BATTLE:
            break;
        case TextEnd::Why::SHOP:
            shop();
            break;
        case TextEnd::Why::SCREEN:
            screen(end.scene);
            break;
        }
    }
    fail("There is no end to what goes on here.");
}
void StepPlayer::calm_down(){
    settle(Track());
}

void StepPlayer::screen(Scene scene){
    switch (scene){
    case Scene::EVOLUTION:
        m_menus.watch_evolution(forget_choice());
        return;
    case Scene::CHOOSE_STARTER:
        m_menus.choose_starter(m_settings.starter);
        return;
    case Scene::NAMING:
        m_menus.type_name("");
        return;
    case Scene::POKEDEX:
        m_menus.close_pokedex_page();
        return;
    case Scene::HALL_OF_FAME:
    case Scene::CREDITS:
        hall_of_fame();
        return;
    case Scene::OPENING:
    case Scene::TITLE:
    case Scene::MAIN_MENU:
    case Scene::ROWAN_INTRO:
    case Scene::ROWAN_INTRO_TV:
        fail("The game has started anew.");
    default:
        break;
    }
    //  Any other: B until it is gone. The script that opened it goes on then.
    for (uint32_t c = 0; c < 3600; c++){
        const SceneInfo info = memory().scene();
        if (info.scene != scene){
            return;
        }
        const uint16_t button = c < 1200 || c % 48 < 24 ? BUTTON_B : BUTTON_A;
        picture(info.running && c % 24 < 4 ? button : (uint16_t)BUTTON_NONE);
    }
    fail("This screen can't be closed.");
}

//  The pictures of the party, the save, the credits: until the game starts anew.
void StepPlayer::hall_of_fame(){
    if (m_checkpoint < m_story.checkpoints.size()){
        const StoryCheckpoint& last = m_story.checkpoints[m_checkpoint];
        for (const std::string& wrong : differences(memory(), last.change, last.perhaps)){
            m_log("In the Hall of Fame, but " + wrong + ".");
        }
    }
    for (uint32_t c = 0; c < 40 * 3600; c++){
        const Scene scene = memory().scene().scene;
        if (scene == Scene::OPENING || scene == Scene::TITLE || scene == Scene::MAIN_MENU){
            throw StoryIsOver();
        }
        picture(c % 40 < 4 ? BUTTON_A : BUTTON_NONE);
    }
    fail("The credits don't end.");
}

void StepPlayer::shop(){
    if (m_shopping == nullptr || m_bought){
        m_menus.close_all();
        return;
    }
    const Bag there = bag();
    std::vector<ItemStack> wanted;
    for (const StoryPurchase& purchase : m_shopping->list){
        const uint16_t has = there.count(purchase.item.item);
        if (has < purchase.item.count){
            wanted.emplace_back(ItemStack{purchase.item.item, (uint16_t)(purchase.item.count - has)});
        }
    }
    //  Who is caught next takes more of them, when there is money left for it.
    const std::vector<StoryStep>& steps = m_story.checkpoints[m_checkpoint].steps;
    for (size_t c = m_step + 1; c < steps.size() && steps[c].kind != StepKind::BUY; c++){
        if (steps[c].kind != StepKind::CATCH){
            continue;
        }
        for (const StoryPurchase& purchase : m_shopping->list){
            const int has = std::max(there.count(purchase.item.item), purchase.item.count);
            if (purchase.item.item == steps[c].ball && has < steps[c].balls){
                wanted.emplace_back(ItemStack{purchase.item.item, (uint16_t)(steps[c].balls - has)});
            }
        }
        break;
    }
    if (wanted.empty()){
        m_menus.close_all();
    }else{
        std::string text;
        for (const ItemStack& stack : m_menus.buy(wanted)){
            text += (text.empty() ? "" : ", ") + std::to_string(stack.count) + "x " + item_name(stack.item);
        }
        m_log(text.empty() ? "There wasn't enough money to buy anything." : "Bought " + text + ".");
    }
    m_bought = true;
}



//
//  Battles
//

bool StepPlayer::battle_begins() const{
    const Scene scene = memory().scene().scene;
    if (scene == Scene::BATTLE){
        return true;
    }
    if (scene != Scene::FIELD && scene != Scene::LOADING){
        return false;
    }
    const std::optional<FieldState> field = memory().field();
    return field && field->has_task(FieldTask::ENCOUNTER);
}

const StoryBattle* StepPlayer::battle_of(const BattleState& state) const{
    const StoryBattle* ret = nullptr;
    const auto look = [&](const StoryPath& path){
        for (const PathEntry& entry : path){
            if (entry.kind != PathKind::BATTLE){
                continue;
            }
            const std::vector<uint16_t>& trainers = entry.battle.trainers;
            const bool is_it = state.kind == BattleKind::WILD ?
                entry.battle.kind == StoryBattle::Kind::LEGENDARY || entry.battle.kind == StoryBattle::Kind::FIRST :
                std::any_of(state.trainers.begin(), state.trainers.end(), [&](uint16_t trainer){
                    return trainer != 0 && std::find(trainers.begin(), trainers.end(), trainer) != trainers.end();
                });
            if (is_it){
                ret = &entry.battle;
            }
        }
    };
    if (m_checkpoint < m_story.checkpoints.size()){
        const StoryCheckpoint& checkpoint = m_story.checkpoints[m_checkpoint];
        if (state.kind == BattleKind::WILD){
            if (m_step < checkpoint.steps.size()){
                look(checkpoint.steps[m_step].path);
            }
            return ret;
        }
        for (const StoryStep& step : checkpoint.steps){
            look(step.path);
        }
    }
    return ret;
}

BattlePlan StepPlayer::plan_for(const BattleState& state) const{
    BattlePlan plan;
    const std::vector<Pokemon> party = this->party();
    const int fighter = fighter_slot(party, m_settings.starter);
    if (fighter >= 0){
        plan.fighters.emplace_back((uint8_t)fighter);
    }
    plan.shiny = m_settings.shiny;
    plan.wanted = m_wanted;
    const bool is_well = health() >= 0.4 && attacks_left() >= 8 + (m_training ? 0 : std::min(32, 4 * battles_to_nurse()));
    plan.wild = is_well && (m_training || m_settings.wild == WildPolicy::FIGHT) ? WildPolicy::FIGHT : WildPolicy::RUN;

    const StoryBattle* battle = battle_of(state);
    const bool told = battle != nullptr && battle->hard;
    plan.hard = told || (battle != nullptr && !battle->seen_by && !m_hard_is_told);
    if (!told){
        plan.keep = reserve();
    }
    plan.save_pp = battle != nullptr && battle->save_pp;
    plan.save_pp = plan.save_pp || (!plan.hard && !m_training && tiles_to_nurse() > 300);
    if (battle != nullptr && (battle->kind == StoryBattle::Kind::LEGENDARY || battle->kind == StoryBattle::Kind::FIRST)){
        plan.wild = WildPolicy::FIGHT;
    }
    return plan;
}

bool StepPlayer::fight(){
    std::optional<BattleState> state;
    for (uint32_t c = 0; c < 1800 && !state; c++){
        if (!battle_begins() && memory().scene().scene != Scene::LOADING){
            return false;
        }
        if (memory().scene().scene == Scene::BATTLE){
            state = memory().battle();
        }
        if (!state){
            picture();
        }
    }
    if (!state){
        fail("The battle doesn't begin.");
    }

    const bool is_wild = state->kind == BattleKind::WILD;
    m_last_trainer = state->trainers[1] != 0 ? state->trainers[1] : state->trainers[3];
    const BattleOutcome outcome = play_battle(m_console, plan_for(*state), [this](const std::string& text){ detail(text); });
    std::string opponent;
    for (size_t c : {(size_t)1, (size_t)3}){
        if (outcome.trainers[c] != 0 && (c == 1 || outcome.trainers[3] != outcome.trainers[1])){
            opponent += (opponent.empty() ? "trainer " : " and trainer ") + std::to_string(outcome.trainers[c]);
        }
    }
    if (opponent.empty()){
        for (uint16_t species : outcome.enemies){
            opponent += (opponent.empty() ? "a wild " : " and a wild ") + std::string(species_name(species));
        }
    }
    if (opponent.empty()){
        opponent = "somebody";
    }
    look_at_party();

    m_progress.battles++;
    if (outcome.end == BattleOutcome::End::LEFT_OPEN){
        m_log("A shiny Pokemon: " + opponent + ". The battle stays open for you.");
        throw ShinyLeftOpen();
    }
    const std::string level = "level " + std::to_string(m_progress.level) + ", " + std::to_string(m_progress.hp) + " of " + std::to_string(m_progress.max_hp) + " HP";
    const std::string line = "Battle against " + opponent + ": " + describe(outcome) + " (" + level + ").";
    if (outcome.lost()){
        m_progress.losses++;
        m_log(line);
        if (!goes_on_after_loss()){
            throw LostBattle(opponent, look());
        }
        m_log("The story goes on all the same.");
    }
    if (outcome.end == BattleOutcome::End::WON){
        m_progress.wins++;
    }
    if (outcome.end == BattleOutcome::End::CAUGHT){
        m_progress.caught++;
        m_caught = outcome.caught;
    }
    //  Dozens of wild ones are for the details only.
    const bool is_news = !is_wild || outcome.end == BattleOutcome::End::CAUGHT || !outcome.learned.empty() || !outcome.evolved.empty();
    if (is_news){
        m_log(line);
    }else{
        detail(line);
    }
    m_had_battle = true;
    m_had_wild = m_had_wild || is_wild;
    return true;
}

//  Back in the field without a nurse: the first battle of the game may be lost.
bool StepPlayer::goes_on_after_loss(){
    bool is_back = false;
    wait_until(900, [&]{
        const std::optional<FieldState> field = memory().field();
        const bool is_out = field && field->has_task(FieldTask::BLACK_OUT);
        is_back = !is_out && field && field->loaded && memory().scene().scene == Scene::FIELD;
        return is_out || is_back;
    });
    return is_back;
}

ForgetChoice StepPlayer::forget_choice() const{
    return [this](const Pokemon& pokemon, uint16_t new_move){
        std::array<uint16_t, 4> moves{};
        for (size_t c = 0; c < 4; c++){
            moves[c] = pokemon.moves[c].id;
        }
        if (same_line(pokemon.species, m_settings.starter)){
            const MoveDecision decision = choose_forgotten_move(pokemon.species, pokemon.form, moves, new_move, BattlePlan());
            return decision.forget < 0 ? 4 : decision.forget;
        }
        //  The helpers keep what the story needs of them.
        int ret = 4;
        int least = 0;
        for (int c = 0; c < 4; c++){
            const uint16_t move = moves[(size_t)c];
            if (move == 0){
                return c;
            }
            const int power = move_facts(move).power;
            if (!is_hidden_machine_move(move) && (ret == 4 || power < least)){
                ret = c;
                least = power;
            }
        }
        return ret;
    };
}



//
//  The fighter
//

double StepPlayer::health() const{
    const std::vector<Pokemon> party = this->party();
    const int slot = fighter_slot(party, m_settings.starter);
    if (slot < 0 || party[(size_t)slot].max_hp == 0){
        return 1;       //  there is none yet
    }
    return (double)party[(size_t)slot].hp / party[(size_t)slot].max_hp;
}
//  How often it can still attack.
int StepPlayer::attacks_left() const{
    const std::vector<Pokemon> party = this->party();
    const int slot = fighter_slot(party, m_settings.starter);
    if (slot < 0){
        return 100;
    }
    int ret = 0;
    for (const MoveSlot& move : party[(size_t)slot].moves){
        ret += move.id != 0 && move_facts(move.id).power > 0 ? move.pp : 0;
    }
    return ret;
}
//  Time for the nurse.
bool StepPlayer::is_tired() const{
    const std::vector<Pokemon> party = this->party();
    const int slot = fighter_slot(party, m_settings.starter);
    if (slot < 0){
        return false;
    }
    const double health = this->health();
    return health < 0.4 || attacks_left() < 8 || (health < 0.65 && party[(size_t)slot].ailment() != Ailment::NONE);
}

size_t StepPlayer::tiles_to_nurse() const{
    size_t ret = 0;
    size_t step = m_step;
    for (size_t c = m_checkpoint; c < m_story.checkpoints.size(); c++){
        const StoryCheckpoint& checkpoint = m_story.checkpoints[c];
        for (; step < checkpoint.steps.size(); step++){
            const StoryStep& here = checkpoint.steps[step];
            ret += tiles_of(here.path);
            if (here.kind == StepKind::HEAL || ret > 2000){
                return ret;
            }
        }
        step = 0;
    }
    return ret;
}

//  Trainers on the way there, who cost some attacks each.
int StepPlayer::battles_to_nurse() const{
    int ret = 0;
    size_t step = m_step;
    for (size_t c = m_checkpoint; c < m_story.checkpoints.size(); c++){
        const StoryCheckpoint& checkpoint = m_story.checkpoints[c];
        for (; step < checkpoint.steps.size(); step++){
            const StoryStep& here = checkpoint.steps[step];
            if (here.kind == StepKind::HEAL || here.kind == StepKind::TRAIN || ret > 20){
                return ret;
            }
            for (const PathEntry& entry : here.path){
                ret += entry.kind == PathKind::BATTLE ? 1 : 0;
            }
        }
        step = 0;
    }
    return ret;
}

//  What the bag has to keep for the hard battles before the next shop.
std::vector<ItemStack> StepPlayer::reserve() const{
    bool hard = false;
    size_t step = m_step;
    for (size_t c = m_checkpoint; c < m_story.checkpoints.size() && c < m_checkpoint + 4 && !hard; c++){
        const StoryCheckpoint& checkpoint = m_story.checkpoints[c];
        for (; step < checkpoint.steps.size() && !hard; step++){
            if (checkpoint.steps[step].kind == StepKind::BUY && !(c == m_checkpoint && step == m_step)){
                c = m_story.checkpoints.size();
                break;
            }
            for (const PathEntry& entry : checkpoint.steps[step].path){
                hard = hard || (entry.kind == PathKind::BATTLE && (m_hard_is_told ? entry.battle.hard : !entry.battle.seen_by));
            }
        }
        step = 0;
        if (c >= m_story.checkpoints.size()){
            break;
        }
    }
    std::vector<ItemStack> ret;
    if (!hard){
        return ret;
    }
    const Bag bag = this->bag();
    for (Pocket pocket : {Pocket::MEDICINE, Pocket::BATTLE_ITEMS}){
        for (const ItemStack& stack : bag[pocket]){
            const ItemFacts& facts = item_facts(stack.item);
            const uint32_t share = is_healing(facts) && stack.item != Item::FULL_RESTORE ? stack.count * 2u / 3u : stack.count;
            if (share > 0){
                ret.emplace_back(ItemStack{stack.item, (uint16_t)share});
            }
        }
    }
    return ret;
}

bool StepPlayer::use(uint16_t item, int slot, int move){
    //  A battle may begin right after the last step.
    if (settle(Track()).busy){
        return false;
    }
    const bool worked = m_menus.use_item_on(item, slot, forget_choice(), move);
    detail(std::string(worked ? "Used " : "No effect: ") + item_name(item) + ".");
    if (!worked){
        m_no_effect.emplace_back(item);
    }
    return worked;
}

void StepPlayer::heal_from_bag(double wanted, bool all){
    m_no_effect.clear();
    std::vector<ItemStack> keep;
    if (!all){
        keep = reserve();
    }
    const auto spare = [&](const Bag& bag, uint16_t item){
        uint16_t kept = 0;
        for (const ItemStack& stack : keep){
            kept = stack.item == item ? stack.count : kept;
        }
        const bool useless = std::find(m_no_effect.begin(), m_no_effect.end(), item) != m_no_effect.end();
        return !useless && bag.count(item) > kept;
    };

    for (uint32_t round = 0; round < 24; round++){
        const std::vector<Pokemon> party = this->party();
        const int slot = fighter_slot(party, m_settings.starter);
        if (slot < 0 || now() != Now::FREE || player().avatar == Avatar::CYCLING){
            return;
        }
        const Pokemon& fighter = party[(size_t)slot];
        if (fighter.hp == 0){
            keep.clear();           //  without him no battle is won
        }
        const Bag bag = this->bag();
        const int missing = fighter.max_hp - fighter.hp;
        const bool hurt = fighter.hp < fighter.max_hp * wanted;

        uint8_t cure = 0;
        switch (fighter.ailment()){
        case Ailment::SLEEP:        cure = ItemFacts::CURES_SLEEP; break;
        case Ailment::POISON:
        case Ailment::BAD_POISON:   cure = ItemFacts::CURES_POISON; break;
        case Ailment::BURN:         cure = ItemFacts::CURES_BURN; break;
        case Ailment::FREEZE:       cure = ItemFacts::CURES_FREEZE; break;
        case Ailment::PARALYSIS:    cure = ItemFacts::CURES_PARALYSIS; break;
        case Ailment::NONE:         break;
        }

        uint16_t best = 0;
        int best_value = 0;
        for (const ItemStack& stack : bag[Pocket::MEDICINE]){
            const ItemFacts& facts = item_facts(stack.item);
            if (!spare(bag, stack.item)){
                continue;
            }
            int value = 0;
            if (fighter.hp == 0){
                //  The cheaper one.
                value = facts.revives() ? 100000 - facts.price : 0;
            }else if (facts.revives()){
                continue;
            }else{
                const bool cures = cure != 0 && (facts.cures & cure) != 0;
                const int gives = is_healing(facts) ? healed_hp(facts, fighter.max_hp) : 0;
                if (hurt && gives > 0){
                    //  The smallest that is enough, else the largest.
                    value = gives >= missing ? 200000 - gives : 50000 + gives;
                    value += cures ? 1000 : 0;
                }else if (cures && (gives == 0 || hurt)){
                    value = 40000 - facts.price;
                }
            }
            if (value > best_value){
                best = stack.item;
                best_value = value;
            }
        }
        if (best != 0){
            use(best, slot);        //  the next round looks what came of it
            calm_down();
            continue;
        }
        if (!all || fighter.hp == 0){
            return;
        }

        //  The PP of what it fights with.
        int emptiest = -1;
        for (int c = 0; c < 4; c++){
            const MoveSlot& move = fighter.moves[(size_t)c];
            if (move.id != 0 && move_facts(move.id).power > 0 && move.pp * 4 < move_facts(move.id).pp){
                emptiest = emptiest < 0 || move.pp < fighter.moves[(size_t)emptiest].pp ? c : emptiest;
            }
        }
        if (emptiest < 0){
            return;
        }
        for (const ItemStack& stack : bag[Pocket::MEDICINE]){
            if (best == 0 && item_facts(stack.item).pp != 0 && spare(bag, stack.item)){
                best = stack.item;
            }
        }
        if (best == 0){
            return;
        }
        use(best, slot, emptiest);
        calm_down();
    }
}

//  After a battle, or before a path.
void StepPlayer::look_after(const Track& track){
    if (now() != Now::FREE){
        return;
    }
    if (m_had_battle && !m_training){
        m_had_battle = false;
        bool battle_ahead = false;
        for (size_t c = track.next; c < track.legs.size(); c++){
            battle_ahead = battle_ahead || has_event(track.legs[c], PathKind::BATTLE);
        }
        const double least = battle_ahead ? m_careful ? 0.85 : 0.55 : 0.35;
        if (health() < least){
            heal_from_bag(least + 0.1, false);
        }
    }
    if (m_had_wild){
        m_had_wild = false;
        hide_from_wild();
    }
}

//  A Repel, when it is still far.
void StepPlayer::hide_from_wild(){
    if (m_training || !m_wanted.empty() || player().avatar == Avatar::CYCLING || tiles_to_nurse() < 150){
        return;
    }
    const Bag bag = this->bag();
    for (uint16_t item : {ITEM_MAX_REPEL, ITEM_SUPER_REPEL, ITEM_REPEL}){
        if (bag.count(item) > 0){
            if (m_menus.use_repel(item)){
                detail(std::string("Used a ") + item_name(item) + ".");
            }
            return;
        }
    }
}



//
//  Steps
//

void StepPlayer::begin(size_t checkpoint){
    m_checkpoint = checkpoint;
    m_step = 0;
    m_wanted.clear();
    m_training = false;
    m_shopping = nullptr;
    m_had_battle = false;
    m_had_wild = false;
    m_details.clear();
}

void StepPlayer::play(size_t index, int extra_levels, bool in_training, const Rested& rested){
    m_step = index;
    m_wanted.clear();
    m_training = false;
    m_shopping = nullptr;
    const StoryStep& step = m_story.checkpoints[m_checkpoint].steps[index];
    if (step.manual){
        fail("This step has to be played by hand: " + step.text + ".");
    }
    switch (step.kind){
    case StepKind::NEW_GAME:
        new_game();
        break;
    case StepKind::OPTIONS:
        calm_down();
        m_menus.set_options();
        break;
    case StepKind::HEAL:
        heal(step);
        rested(false);
        break;
    case StepKind::MEND:
        calm_down();
        mend();
        break;
    case StepKind::BUY:
        buy(step);
        break;
    case StepKind::CATCH:
        catch_one(step);
        break;
    case StepKind::TEACH:
        teach(step);
        break;
    case StepKind::TRAIN:
        train(step, step.level + m_settings.extra_levels + extra_levels, in_training, rested);
        break;
    case StepKind::DOORS:
        doors(step);
        break;
    case StepKind::USE_ITEM:
        use_item(step);
        break;
    default:
        follow(step.path, step.from, nullptr, !step.beat.empty());
        beat(step);
        break;
    }
}

//  Those who looked for the player in the generator's game. The story needs them
//  to be beaten, so the player goes up to who didn't see him.
void StepPlayer::beat_who_looked_away(const Leg& leg){
    const StoryCheckpoint& checkpoint = m_story.checkpoints[m_checkpoint];
    for (const PathEntry& event : leg.events){
        if (event.kind != PathKind::BATTLE || !event.battle.seen_by || event.battle.perhaps){
            continue;
        }
        for (uint16_t trainer : event.battle.trainers){
            if (checkpoint.change.beaten.count(trainer) == 0){
                continue;
            }
            for (const MapObject& object : memory().objects()){
                if (object.trainer == trainer){
                    beat(trainer, (int)object.id, leg.to);
                    break;
                }
            }
        }
    }
}

//  The trainers beside the way for whom it was walked. One who looks around may
//  have missed the player.
void StepPlayer::beat(const StoryStep& step){
    for (const StoryRival& rival : step.beat){
        beat(rival.trainer, rival.object, step.to);
        if (!memory().trainer_defeated(rival.trainer).value_or(false)){
            fail("Trainer " + std::to_string(rival.trainer) + " isn't beaten, and can't be fought. Two trainers together only fight when two Pokemon can.");
        }
    }
}
void StepPlayer::beat(uint16_t trainer, int object, const StorySpot& end){
    const auto is_beaten = [&]{ return memory().trainer_defeated(trainer).value_or(false); };
    //  He comes by, or looks this way in a moment.
    const std::optional<MapObject> sees = is_beaten() ? std::nullopt : person(object);
    if (sees && (walks_about(sees->movement) || (looks_around(sees->movement) && (sees->x == player().place.x || sees->z == player().place.z)))){
        wait_until(walks_about(sees->movement) ? 900 : 400, [&]{ return now() == Now::BUSY; });
        calm_down();
    }
    //  Two of them only fight against two Pokemon.
    size_t together = 0;
    for (const MapObject& other : memory().objects()){
        together += other.trainer == trainer && trainer != 0 ? 1 : 0;
    }
    if (together > 1 && !is_beaten()){
        calm_down();
        wake_helper(1);
    }
    for (uint32_t c = 0; c < 3 && !is_beaten(); c++){
        const PlayerState player = this->player();
        if (!person(object)){
            break;
        }
        Leg leg;
        leg.kind = Leg::Kind::PRESS_A;
        leg.from = StorySpot{player.place.map, player.place.x, player.place.z, std::nullopt};
        leg.to = leg.from;
        leg.after = leg.from;
        leg.must = true;
        leg.what.kind = PathKind::PRESS_A;
        leg.what.object = object;
        leg.what.spot = StorySpot{player.place.map, -1, -1, std::nullopt};      //  wherever he is
        PathEntry battle;
        battle.kind = PathKind::BATTLE;
        battle.battle.trainers = {trainer};
        leg.events.emplace_back(battle);
        Track track;
        track.legs.emplace_back(leg);
        track.end = end;
        track.beside_will_do = true;
        follow(track, nullptr);
    }
}

void StepPlayer::new_game(){
    m_menus.start_new_game(m_settings.new_game);
}

void StepPlayer::heal(const StoryStep& step){
    for (uint32_t c = 0; c < 3; c++){
        follow(step.path, step.from);
        if (health() >= 1){
            return;
        }
        detail("The fighter isn't healed yet.");
    }
    fail("The nurse doesn't heal the Pokemon.");
}

void StepPlayer::mend(){
    heal_from_bag(0.9, true);
    //  Somebody to go in while the fighter gets a Revive.
    wake_helper(5);
}
//  With so many Revives in the bag at the least.
void StepPlayer::wake_helper(int least){
    const std::vector<Pokemon> party = this->party();
    const int fighter = fighter_slot(party, m_settings.starter);
    const auto stands = [&](const Pokemon& pokemon){ return !pokemon.egg && pokemon.species != 0 && pokemon.hp > 0; };
    for (int slot = 0; slot < (int)party.size(); slot++){
        if (slot != fighter && stands(party[(size_t)slot])){
            return;
        }
    }
    for (int slot = 0; slot < (int)party.size(); slot++){
        if (slot != fighter && !party[(size_t)slot].egg && party[(size_t)slot].hp == 0 && bag().count(Item::REVIVE) >= least){
            use(Item::REVIVE, slot);
            calm_down();
            return;
        }
    }
}

void StepPlayer::buy(const StoryStep& step){
    m_shopping = &step;
    m_bought = false;
    for (uint32_t c = 0; c < 3 && !m_bought; c++){
        follow(step.path, step.from);
    }
    m_shopping = nullptr;
    if (!m_bought){
        fail("The shop doesn't open.");
    }
}

//  Up and down the row of grass.
void StepPlayer::patrol(const StoryStep& step, const Enough& enough){
    if (step.grass.size() < 2){
        fail("The story file has no grass for this step.");
    }
    const StorySpot& first = step.grass.front();
    const StorySpot& last = step.grass.back();
    const auto run = [](const StorySpot& from, const StorySpot& to){
        PathEntry walk;
        const int x = to.x - from.x;
        const int z = to.z - from.z;
        if (x != 0){
            walk.runs.emplace_back(StoryRun{x > 0 ? Facing::RIGHT : Facing::LEFT, std::abs(x)});
        }
        if (z != 0){
            walk.runs.emplace_back(StoryRun{z > 0 ? Facing::DOWN : Facing::UP, std::abs(z)});
        }
        return walk;
    };
    const StoryPath path{run(first, last), run(last, first)};
    uint64_t battles = m_progress.battles;
    uint32_t quiet = 0;
    while (!enough()){
        follow(path, first, enough);
        quiet = m_progress.battles == battles ? quiet + 1 : 0;
        battles = m_progress.battles;
        if (quiet > 500){
            fail("No wild Pokemon come in this grass.");
        }
    }
}

void StepPlayer::catch_one(const StoryStep& step){
    follow(step.path, step.from);
    m_wanted = {step.species};
    m_caught = 0;
    const auto has_balls = [&]{
        const Bag bag = this->bag();
        return std::any_of(bag[Pocket::BALLS].begin(), bag[Pocket::BALLS].end(), [](const ItemStack& stack){
            return stack.item != Item::MASTER_BALL && stack.count > 0;
        });
    };
    //  The training that follows in the same grass knows the way to the nurse.
    const std::vector<StoryStep>& steps = m_story.checkpoints[m_checkpoint].steps;
    const StoryStep* next = m_step + 1 < steps.size() ? &steps[m_step + 1] : nullptr;
    const bool has_nurse = next != nullptr && next->kind == StepKind::TRAIN && next->to == step.to && !next->heal.empty() && !next->back.empty();
    uint32_t visits = 0;
    while (m_caught != step.species){
        patrol(step, [&]{ return m_caught == step.species || !has_balls() || health() < 0.35; });
        if (m_caught == step.species){
            break;
        }
        if (!has_balls()){
            fail(std::string("There are no Poke Balls left to catch ") + species_name(step.species) + ".");
        }
        if (has_nurse && visits < 6){
            visits++;
            m_wanted.clear();
            visit_nurse(*next);
            m_wanted = {step.species};
            continue;
        }
        heal_from_bag(0.7, true);
        if (health() < 0.35){
            fail(std::string("The fighter is too weak to go on looking for ") + species_name(step.species) + ".");
        }
    }
    m_wanted.clear();
    go_to(step.to);
}

void StepPlayer::teach(const StoryStep& step){
    if (!step.only.empty() && std::find(step.only.begin(), step.only.end(), m_settings.starter) == step.only.end()){
        return;
    }
    calm_down();
    const std::vector<Pokemon> party = this->party();
    int slot = -1;
    if (step.who_fighter){
        slot = fighter_slot(party, m_settings.starter);
    }else{
        const auto is_it = [&](size_t c){
            return c < party.size() && !party[c].egg && same_line(party[c].species, step.who_species);
        };
        const auto knows = [&](size_t c){
            return std::any_of(party[c].moves.begin(), party[c].moves.end(), [&](const MoveSlot& move){ return move.id == step.move; });
        };
        for (size_t c = 0; c < party.size(); c++){
            if (is_it(c) && knows(c)){
                return;
            }
        }
        if (is_it((size_t)step.who_slot)){
            slot = step.who_slot;
        }
        for (size_t c = 0; c < party.size() && slot < 0; c++){
            slot = is_it(c) ? (int)c : slot;
        }
    }
    const std::string who = step.who_fighter ? "starter" : species_name(step.who_species);
    if (slot < 0){
        fail("The party has no " + who + " to teach " + move_name(step.move) + ".");
    }
    const TeachResult result = m_menus.teach(step.item, slot, forget_choice());
    calm_down();
    if (result == TeachResult::CANNOT_LEARN || (result == TeachResult::DID_NOT_LEARN && !step.who_fighter)){
        fail("The " + who + " didn't learn " + move_name(step.move) + ".");
    }
    if (result == TeachResult::LEARNED){
        m_log(std::string(species_name(party[(size_t)slot].species)) + " learned " + move_name(step.move) + ".");
    }
}

void StepPlayer::use_item(const StoryStep& step){
    calm_down();
    const int slot = std::max(0, fighter_slot(party(), m_settings.starter));
    for (int c = 0; c < std::max(1, step.count) && bag().count(step.item) > 0; c++){
        if (step.item == ITEM_REPEL || step.item == ITEM_SUPER_REPEL || step.item == ITEM_MAX_REPEL){
            m_menus.use_repel(step.item);
        }else{
            use(step.item, slot);
        }
        calm_down();
    }
}

void StepPlayer::doors(const StoryStep& step){
    std::optional<DrawnDoor> drawn;
    wait_until(120, [&]{
        drawn = memory().drawn_door();
        return drawn.has_value();
    });
    if (!drawn){
        fail("The game doesn't tell which door is right.");
    }
    for (const StoryDoor& door : step.doors){
        if (door.door == drawn->door){
            follow(door.path, step.from);
            return;
        }
    }
    fail("The story file has no way through door " + std::to_string(drawn->door) + ".");
}

void StepPlayer::train(const StoryStep& step, int wanted, bool in_training, const Rested& rested){
    wanted = std::min(wanted, 100);
    const auto level = [&]{
        const std::vector<Pokemon> party = this->party();
        const int slot = fighter_slot(party, m_settings.starter);
        return slot < 0 ? 100 : (int)party[(size_t)slot].level;
    };
    const auto experience = [&]{
        const std::vector<Pokemon> party = this->party();
        const int slot = fighter_slot(party, m_settings.starter);
        return slot < 0 ? 0u : party[(size_t)slot].experience;
    };
    if (!in_training){
        follow(step.path, step.from);
    }
    const uint64_t started = m_console.frames();
    const uint32_t experience_before = experience();
    const int level_before = level();
    const uint64_t battles_before = m_progress.battles;
    uint32_t last_experience = experience_before;
    uint32_t visits_for_nothing = 0;

    m_training = true;
    while (level() < wanted){
        patrol(step, [&]{ return level() >= wanted || is_tired(); });
        if (level() >= wanted){
            break;
        }
        visits_for_nothing = experience() == last_experience ? visits_for_nothing + 1 : 0;
        last_experience = experience();
        if (visits_for_nothing > 5){
            fail("The training brings no experience.");
        }
        if (step.heal.empty() || step.back.empty()){
            heal_from_bag(0.8, true);
            if (is_tired()){
                fail("The fighter is too weak to go on training, and there is no nurse.");
            }
            continue;
        }
        m_training = false;
        visit_nurse(step);
        m_training = true;
        m_had_battle = false;
        rested(true);
    }
    m_training = false;
    m_had_battle = false;
    m_had_wild = false;
    const uint64_t time = m_console.frames() - started;
    const bool rests = health() < 0.6 && !step.heal.empty() && !step.back.empty() && tiles_to_nurse() > 60;
    const uint64_t battles = m_progress.battles - battles_before;
    if (battles > 0){
        const uint64_t gained = experience() - experience_before;
        m_log(
            "Trained from level " + std::to_string(level_before) + " to " + std::to_string(level()) + ": " +
            std::to_string(battles) + " battles in " + time_text(time) + ", " +
            std::to_string(gained * 216000 / std::max<uint64_t>(time, 1)) + " experience an hour."
        );
    }
    go_to(step.to);
    if (rests){
        visit_nurse(step);
    }
}
void StepPlayer::visit_nurse(const StoryStep& step){
    follow(step.heal, step.to);
    follow(step.back, end_of(step.heal, step.to));
}

bool StepPlayer::train_again(const StoryStep& step, const StorySpot& here, int levels){
    if (step.kind != StepKind::TRAIN || step.heal.empty() || step.back.empty()){
        return false;
    }
    const StorySpot nurse = end_of(step.heal, step.to);
    const std::vector<Leg> back = legs_of(step.back, nurse);
    size_t start = back.size();
    for (size_t c = 0; c < back.size() && start == back.size(); c++){
        if (back[c].from == here){
            start = c;
        }
    }
    if (start == back.size()){
        return false;
    }
    Track track;
    track.legs.assign(back.begin() + (ptrdiff_t)start, back.end());
    track.end = step.to;
    follow(track, nullptr);

    const std::vector<Pokemon> party = this->party();
    const int slot = fighter_slot(party, m_settings.starter);
    const int level = slot < 0 ? 0 : party[(size_t)slot].level;
    train(step, level + levels, true, [](bool){});

    follow(step.heal, step.to);
    Track out;
    out.legs.assign(back.begin(), back.begin() + (ptrdiff_t)start);
    out.end = here;
    follow(out, nullptr);
    return true;
}



//
//  To a place that the player isn't far from
//

std::optional<StepPlayer::Door> StepPlayer::door_to(const StorySpot& spot, const PlayerState& player) const{
    //  Through as few doors as possible. "first": the one that it began with.
    struct Found{
        uint16_t map;
        Door first;
    };
    std::vector<Found> open;
    std::set<uint16_t> seen{player.place.map};
    const auto add = [&](uint16_t map, const Door* first){
        const auto doors = m_doors.find(map);
        if (doors == m_doors.end()){
            return;
        }
        for (const Door& door : doors->second){
            if (seen.insert(door.to).second){
                open.emplace_back(Found{door.to, first != nullptr ? *first : door});
            }
        }
    };
    add(player.place.map, nullptr);
    for (size_t c = 0; c < open.size(); c++){
        const Found found = open[c];
        if (found.map == spot.map){
            return found.first;
        }
        add(found.map, &found.first);
    }
    return std::nullopt;
}

void StepPlayer::go_to(const StorySpot& spot){
    for (uint32_t rooms = 0; rooms < 8; rooms++){
        calm_down();
        const PlayerState player = this->player();
        if (stands_on(spot, player)){
            return;
        }
        Track track;
        track.end = spot;
        if (is_loaded(spot, player)){
            //  The trainer who came up to him before the save may stand there.
            track.beside_will_do = true;
            follow(track, nullptr);
            return;
        }
        const std::optional<Door> door = door_to(spot, player);
        if (!door){
            break;
        }
        const auto is_through = [&]{ return this->player().place.map != player.place.map; };
        track.end = door->at;
        follow(track, is_through);
        if (!is_through()){
            press_towards(door->direction, 120, [&]{ return now() == Now::BUSY; });
        }
        wait_until(300, [&]{ return now() == Now::FREE && is_through(); });
    }
    fail("There is no way that Auto Story knows from here to " + to_string(spot) + ".");
}


}
}
}
