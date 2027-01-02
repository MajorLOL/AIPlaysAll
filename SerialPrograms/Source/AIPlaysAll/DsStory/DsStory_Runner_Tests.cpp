/*  AIPlaysAll Auto Story of the DS games: tests of the runner
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A small made-up world: a town with a Pokemon Center, a road with somebody who
 *  walks about in the only way, grass, a ledge, trainers, and a hall with a
 *  leader. It writes the same memory as the game (DsStory_PretendMemory), and
 *  the real runner plays a made-up story file in it, also when presses get
 *  lost, the game is slow, battles are lost or the game forgets something.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <cmath>
#include <array>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "DsStory_BattleChoice.h"
#include "DsStory_BattleData.h"
#include "DsStory_PretendMemory.h"
#include "DsStory_Runner.h"
#include "DsStory_StepPlayer.h"
#include "DsStory_Walker.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{

namespace{


class Failures{
public:
    void check(bool ok, const std::string& what){
        if (!ok){
            m_text += m_where + what + "\n";
        }
    }
    void at(const std::string& where){
        m_where = where.empty() ? "" : where + ": ";
    }
    UnitTestResult result() const{
        if (m_text.empty()){
            return true;
        }
        return m_text;
    }

private:
    std::string m_where;
    std::string m_text;
};


constexpr uint16_t CHIMCHAR = 390;
constexpr uint16_t STARLY = 396;
constexpr uint16_t BIDOOF = 399;
constexpr uint16_t SCRATCH = 10;
constexpr uint16_t TACKLE = 33;
constexpr uint16_t EMBER = 52;
constexpr uint16_t POKE_BALL = 4;
constexpr uint16_t POTION = 17;

constexpr uint16_t TOWN = 1;
constexpr uint16_t ROAD = 2;
constexpr uint16_t CENTER = 10;
constexpr uint16_t HALL = 11;
constexpr uint16_t LAST_ROOM = 12;

constexpr uint16_t STORY = 0x4100;      //  the variable that tells how far the story is
constexpr uint16_t MET = 900;           //  flags
constexpr uint16_t WON = 901;
constexpr uint16_t RIVAL = 300;         //  trainers
constexpr uint16_t YOUNGSTER = 301;
constexpr uint16_t LEADER = 302;


//
//  The maps: # a wall, w grass, v a ledge to the south, c the nurse's counter,
//  s stairs to step on. Everything around them is wall.
//

const std::vector<std::string> TOWN_TILES{
    "################################",
    "################################",
    "##........####CCCC##############",
    "##........####CCCC##############",
    "##..............................",
    "##..............................",
    "##......####....................",
    "####################....########",
    "####################....########",
    "####################............",
    "####################............",
};
const std::vector<std::string> ROAD_TILES{
    "################################",
    "################################",
    "############....wwwwwwww########",
    "############....wwwwwwww########",
    "................wwwwwwww......##",
    "................wwwwwwww......##",
    "############################vv##",
    "############..................##",
    "############..................##",
    "..............................##",
    "..............................##",
    "####s###########################",
};
const std::vector<std::string> CENTER_TILES{
    "##########",
    "##########",
    "####..####",
    "##.cccc.##",
    "##......##",
    "##......##",
    "##......##",
    "##......##",
};
const std::vector<std::string> ROOM_TILES{
    "#######",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
};
const std::vector<std::string> LAST_TILES{
    "#######",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
};

char letter_at(const std::vector<std::string>& rows, int x, int z){
    if (x < 0 || z < 0 || z >= (int)rows.size() || x >= (int)rows[(size_t)z].size()){
        return '#';
    }
    return rows[(size_t)z][(size_t)x];
}
char letter_of(uint16_t map, int x, int z){
    switch (map){
    case TOWN:
    case ROAD:      return x < 32 ? letter_at(TOWN_TILES, x, z) : letter_at(ROAD_TILES, x - 32, z);
    case CENTER:    return letter_at(CENTER_TILES, x, z);
    case HALL:      return letter_at(ROOM_TILES, x, z);
    default:        return letter_at(LAST_TILES, x, z);
    }
}
Tile tile_of(uint16_t map, int x, int z){
    switch (letter_of(map, x, z)){
    case '.':   return Tile{false, 0};
    case 'w':   return Tile{false, 0x02};
    case 'v':   return Tile{true, 0x3B};
    case 'c':   return Tile{true, 0x80};
    case 's':   return Tile{false, 0x67};
    default:    return Tile{true, 0};
    }
}
bool is_outside(uint16_t map){
    return map == TOWN || map == ROAD;
}


//
//  The story of this world
//

const char* const STORY_TEXT = R"({"format":"aiplaysall-ds-story/1","game":"pretend","starter":390,"starters":[390,387],"complete":true,
"maps":{"1":"TOWN","2":"ROAD","10":"CENTER","11":"HALL","12":"LAST_ROOM"},
"clock":{"vars":["0x4032"],"flags":[387],"questions":{"213":[0,120,121]}},
"checkpoints":[
{"id":"01","title":"Say hello","start":[1,4,5,"S"],"end":[1,15,4,"S"],"badges":0,"money":0,"party":[{"fighter":true,"taught":[]}],
 "state":{"vars":{"0x4100":1,"0x4032":77},"set":[900]},"steps":[
 {"kind":"talk","text":"talk to the old man","from":[1,4,5,"S"],"to":[1,5,4,"E"],"object":1,"path":[{"walk":"E1 N1"},
  {"a":{"facing":"E","at":[1,6,4],"script":1,"object":1}},{"messages":1},{"question":[200,5],"menu":"yes_no","line":0,"answer":0},{"messages":1},{"item":[4,8]}]},
 {"kind":"warp","text":"into the Pokemon Center","from":[1,5,4,"E"],"to":[10,5,7,"N"],"path":[{"walk":"E10"},{"warp":0,"at":[1,15,4],"enter":"N"},{"map":[10,5,7]}]},
 {"kind":"heal","text":"heal","from":[10,5,7,"N"],"to":[10,5,4,"N"],"object":3,"path":[{"walk":"N3"},
  {"a":{"facing":"N","at":[10,5,3],"script":2,"object":3}},{"messages":1},{"question":[213,121],"menu":"yes_no","line":0,"answer":0},{"messages":1},{"heal":true},{"messages":1}]},
 {"kind":"warp","text":"out of it","from":[10,5,4,"N"],"to":[1,15,4,"S"],"path":[{"walk":"S3"},{"warp":0,"at":[10,5,7],"enter":"S"},{"map":[1,15,4]}]}]},
{"id":"02","title":"The rival on the road","start":[1,15,4,"S"],"end":[2,39,4,"E"],"badges":0,"money":0,"party":[{"fighter":true,"taught":[]}],
 "state":{"vars":{"0x4100":2},"beaten":[300]},"steps":[
 {"kind":"trigger","text":"start scene 7","from":[1,15,4,"S"],"to":[2,39,4,"E"],"path":[{"walk":"E17"},{"map":[2,32,4]},{"walk":"E6"},
  {"trigger":7,"at":[2,38,4]},{"messages":1},{"battle":{"kind":"trainer","trainers":[999],"hard":true,"starter":{"390":{"trainers":[300]}}}},{"messages":1},{"carried":"E1"}]}]},
{"id":"03","title":"Catch and train","start":[2,39,4,"E"],"end":[2,48,3,"E"],"badges":0,"money":0,"party":[{"fighter":true,"taught":[]},{"species":399,"taught":[]}],"steps":[
 {"kind":"go","text":"to the grass","from":[2,39,4,"E"],"to":[2,47,3,"N"],"path":[{"walk":"E8 N1"}]},
 {"kind":"catch","text":"catch BIDOOF","from":[2,47,3,"N"],"to":[2,47,3,"N"],"grass":[[2,48,3],[2,55,3]],"species":399,"map":2,"ball":4,"balls":5,"chance":50,"levels":[3,4],"slot":1},
 {"kind":"train","text":"train for the leader","from":[2,47,3,"N"],"to":[2,48,3,"E"],"grass":[[2,48,3],[2,55,3]],"level":9,"fight":"the leader","path":[{"walk":"E1"}],
  "heal":[{"walk":"W1 S1 W16"},{"map":[1,31,4]},{"walk":"W16"},{"warp":0,"at":[1,15,4],"enter":"N"},{"map":[10,5,7]},{"walk":"N3"},
   {"a":{"facing":"N","at":[10,5,3],"script":2,"object":3}},{"messages":1},{"question":[213,121],"menu":"yes_no","line":0,"answer":0},{"messages":1},{"heal":true},{"messages":1}],
  "back":[{"walk":"S3"},{"warp":0,"at":[10,5,7],"enter":"S"},{"map":[1,15,4]},{"walk":"E17"},{"map":[2,32,4]},{"walk":"E15 N1 E1"}]}]},
{"id":"04","title":"Over the ledge","start":[2,48,3,"E"],"end":[11,3,1,"S"],"badges":0,"money":0,"party":[{"fighter":true,"taught":[]},{"species":399,"taught":[]}],
 "state":{"beaten":[301]},"steps":[
 {"kind":"talk","text":"beat trainer 301","from":[2,48,3,"E"],"to":[2,46,10,"W"],"object":4,"beat":[{"object":4,"trainer":301}],"path":[{"walk":"E7 S1 E5 S1"},{"jump":"S2"},{"walk":"S3 W14"},
  {"battle":{"kind":"trainer","trainers":[301],"seen_by":true,"perhaps":true}},{"messages":1}]},
 {"kind":"go","text":"to the hall","from":[2,46,10,"W"],"to":[11,3,1,"S"],"path":[{"walk":"W10 S1"},{"warp":1,"at":[2,36,11],"enter":"step"},{"map":[11,3,1]}]}]},
{"id":"05","title":"The leader","start":[11,3,1,"S"],"end":[12,3,5,"S"],"badges":1,"money":0,"party":[{"fighter":true,"taught":[]},{"species":399,"taught":[]}],
 "state":{"vars":{"0x4100":3},"set":[901],"beaten":[302]},"steps":[
 {"kind":"doors","text":"through the right one of 2 doors","from":[11,3,1,"S"],"to":[12,3,1,"S"],"doors":[
  {"door":0,"path":[{"walk":"W1 S3"},{"warp":0,"at":[11,2,4],"enter":"S"},{"map":[12,3,1]}]},
  {"door":1,"path":[{"walk":"E1 S3"},{"warp":1,"at":[11,4,4],"enter":"S"},{"map":[12,3,1]}]}]},
 {"kind":"talk","text":"beat the leader","from":[12,3,1,"S"],"to":[12,3,5,"S"],"object":1,"path":[{"walk":"S4"},{"a":{"facing":"S","at":[12,3,6],"script":3,"object":1}},
  {"messages":1},{"battle":{"kind":"trainer","trainers":[302],"hard":true}},{"messages":1},{"badge":1},{"hall_of_fame":true}]}]}
]})";

std::string replaced(std::string text, const std::string& what, const std::string& with){
    const size_t at = text.find(what);
    if (at == std::string::npos){
        throw std::runtime_error("The test doesn't find " + what);
    }
    return text.replace(at, what.size(), with);
}


//
//  The game
//

//  One with IVs of 15, a nature that changes nothing, full HP and all PP.
Pokemon pokemon_of(uint16_t species, int level, const std::vector<uint16_t>& moves){
    Pokemon pokemon;
    pokemon.species = species;
    pokemon.personality = (uint32_t)species * 25 * 256;
    pokemon.trainer_id = 0x12345678;
    pokemon.level = (uint8_t)level;
    pokemon.ability = species_facts(species).abilities[0];
    pokemon.experience = experience_for(species_facts(species).growth, level);
    pokemon.friendship = 70;
    pokemon.ivs.fill(15);
    const std::array<uint16_t, 6> stats = stats_of(base_stats(species, 0), level, pokemon.ivs, pokemon.nature());
    pokemon.max_hp = stats[0];
    pokemon.hp = stats[0];
    std::copy(stats.begin() + 1, stats.end(), pokemon.stats.begin());
    for (size_t c = 0; c < moves.size() && c < 4; c++){
        pokemon.moves[c] = MoveSlot{moves[c], move_facts(moves[c]).pp, 0};
    }
    return pokemon;
}


//  What goes wrong on purpose.
struct Faults{
    const char* name = "all is well";
    uint32_t lost_presses = 0;          //  every so many-th press does nothing
    bool slow = false;                  //  a loop takes 2 to 5 pictures
    int encounters = 9;                 //  one in so many steps in the grass
    bool has_states = true;             //  the DS can keep them
    int leader_level = 7;
    int forgets = 0;                    //  so many times the leader's flag isn't set
    bool in_the_way = false;            //  the one on the road stands still, where the story walks
    bool closed = false;                //  and another one closes the rest of the way
    bool youngster_looks_away = false;
    bool shiny = false;                 //  the first wild one
    bool strong = false;                //  the fighter
    uint32_t unseen_presses = 0;        //  every so many-th is never seen, however long it lasts
    int rival_level = 5;
    bool rival_may_win = false;         //  and the story goes on
    bool other_text = false;            //  one that nobody waits for, when the leader is talked to
    uint64_t stop_at = UINT64_MAX;
};


//  The buttons as the game sees them in one of its loops.
struct Keys{
    uint16_t held = 0;
    uint16_t fresh = 0;
    std::optional<Touch> touch;         //  a new one

    bool a_or_b() const{ return (fresh & (BUTTON_A | BUTTON_B)) != 0; }
};

struct Stopped{};


class SmallGame;
using Deed = std::function<void(SmallGame&)>;

//  One line of a script.
struct ScriptLine{
    ScriptWait wait = ScriptWait::NONE;
    int message = -1;
    int time = 0;
    bool menu = false;                          //  a yes/no
    int cursor = 0;
    std::function<void(SmallGame&, bool)> then;
};


//  All that a state of the DS keeps. Nothing in it points to anything else.
struct Everything{
    PlayerState player;
    std::vector<Pokemon> party;
    Bag bag;
    std::map<uint16_t, bool> flags;
    std::map<uint16_t, uint16_t> vars;
    std::set<uint16_t> beaten;
    std::vector<MapObject> people;
    std::optional<DrawnDoor> drawn;
    int repel = 0;

    Scene scene = Scene::FIELD;
    std::vector<FieldTask> tasks;
    std::deque<ScriptLine> script;
    uint16_t script_id = 0;
    uint32_t position = 0x100;
    uint16_t bank = 200;
    int step_time = 0;                          //  until the step or the turn is over
    bool steps = false;                         //  it is a step, and something may come of it

    std::deque<Deed> plan;                      //  what comes next by itself
    int delay = 0;
    int fade = 0;
    int menu_row = 0;                           //  of the start menu
    int menu_deaf = 0;
    BagMenuState bag_screen;
    PartyMenuState party_screen;
    int screen_time = 0;

    BattleState battle;
    bool battle_of_script = false;

    std::minstd_rand random{12345};
    uint32_t loops = 0;
};
struct Cartridge{
    PlayerState player;
    std::vector<Pokemon> party;
    Bag bag;
    std::map<uint16_t, bool> flags;
    std::map<uint16_t, uint16_t> vars;
    std::set<uint16_t> beaten;
};


class SmallGame : public DsConsole{
public:
    explicit SmallGame(const Faults& the_faults = Faults())
        : faults(the_faults)
        , m_faults(777)
    {
        now.party = {pokemon_of(CHIMCHAR, faults.strong ? 40 : 6, {SCRATCH, EMBER})};
        now.player.name = "Robin";
        now.player.trainer_id = 0x12345678;
        now.player.starter = CHIMCHAR;
        now.player.running_shoes = true;
        now.player.has_bag = true;
        now.player.money = 3000;
        now.player.place = Place{TOWN, 4, 5};
        now.player.facing = Facing::DOWN;
        now.player.on_map = true;
        now.player.heal_spot = Place{TOWN, 15, 4};
        now.bag[Pocket::MEDICINE] = {{POTION, 2}};
        enter(TOWN);
        write_cartridge();
        show();
    }

public:
    virtual void frame(uint16_t buttons = BUTTON_NONE, std::optional<Touch> touch = std::nullopt) override{
        if (m_frames >= faults.stop_at){
            throw Stopped();
        }
        m_frames++;
        if ((buttons & ~m_sent) != 0 && faults.unseen_presses != 0 && ++m_new_presses % faults.unseen_presses == 0){
            m_unseen = buttons;
        }
        m_sent = buttons;
        m_unseen &= buttons;
        buttons = (uint16_t)(buttons & ~m_unseen);
        if (++m_picture < m_pictures){
            return;
        }
        m_picture = 0;
        m_pictures = faults.slow ? 2 + (int)(m_faults() % 4) : 2;

        Keys keys;
        keys.held = buttons;
        keys.fresh = (uint16_t)(buttons & ~m_held);
        if (touch && !m_touched){
            keys.touch = touch;
        }
        m_held = buttons;
        m_pressed = keys.fresh;
        m_touched = touch.has_value();
        m_touch = touch.value_or(Touch());
        if ((keys.fresh != 0 || keys.touch) && faults.lost_presses != 0 && ++m_presses % faults.lost_presses == 0){
            keys.fresh = 0;
            keys.touch.reset();
        }
        now.loops += m_pictures > 2 ? 1 : 2;
        loop(keys);
        show();
    }
    virtual uint64_t frames() const override{ return m_frames; }
    virtual const uint8_t* ram() const override{ return memory.ram(); }
    virtual std::vector<uint32_t> picture() const override{ return std::vector<uint32_t>(WIDTH * HEIGHT); }
    //  The states stay here, and the program gets their number.
    virtual std::vector<uint8_t> save_state() override{
        if (!faults.has_states){
            return {};
        }
        states->emplace_back(now);
        states_kept++;
        return {(uint8_t)(states->size() & 0xff), (uint8_t)(states->size() >> 8)};
    }
    virtual bool load_state(const std::vector<uint8_t>& state) override{
        const size_t number = state.size() == 2 ? state[0] + state[1] * 256u : 0u;
        if (number == 0 || number > states->size()){
            return false;
        }
        now = (*states)[number - 1];
        states_loaded++;
        show();
        return true;
    }
    virtual void reset() override{
        resets++;
        now.scene = Scene::TITLE;
        now.tasks.clear();
        now.script.clear();
        now.plan.clear();
        now.delay = 30;
        now.step_time = 0;
        now.people.clear();
        show();
    }

public:
    //
    //  Scripts
    //

    void run(uint16_t id, std::vector<ScriptLine> lines){
        now.tasks.insert(now.tasks.begin(), FieldTask::SCRIPT);
        now.script_id = id;
        now.script.assign(lines.begin(), lines.end());
        now.position = 0x100;
    }
    void go_on_with(std::vector<ScriptLine> lines){
        now.script.insert(now.script.begin(), lines.begin(), lines.end());
    }
    static ScriptLine say(int message, int letters = 25){
        ScriptLine line;
        line.wait = ScriptWait::PRINTING;
        line.message = message;
        line.time = letters;
        return line;
    }
    static ScriptLine button(){
        ScriptLine line;
        line.wait = ScriptWait::BUTTON;
        return line;
    }
    static ScriptLine pause(int loops){
        ScriptLine line;
        line.wait = ScriptWait::MOVEMENT;
        line.time = loops;
        return line;
    }
    static ScriptLine ask(std::function<void(SmallGame&, bool)> then){
        ScriptLine line;
        line.wait = ScriptWait::YES_NO;
        line.menu = true;
        line.time = 3;
        line.then = std::move(then);
        return line;
    }
    static ScriptLine call(Deed what){
        ScriptLine line;
        line.then = [what = std::move(what)](SmallGame& game, bool){ what(game); };
        return line;
    }
    //  A scene that takes the player along.
    static std::vector<ScriptLine> carry(Facing direction, int tiles){
        std::vector<ScriptLine> lines;
        for (int c = 0; c < tiles; c++){
            lines.emplace_back(call([direction](SmallGame& game){ game.now.player.place = next_to(game.now.player.place, direction); }));
            lines.emplace_back(pause(8));
        }
        return lines;
    }
    void give(uint16_t item, int count){
        std::vector<ItemStack>& pocket = now.bag[item == POTION ? Pocket::MEDICINE : Pocket::BALLS];
        for (ItemStack& stack : pocket){
            if (stack.item == item){
                stack.count = (uint16_t)(stack.count + count);
                return;
            }
        }
        pocket.emplace_back(ItemStack{item, (uint16_t)count});
    }
    void take(uint16_t item){
        for (std::vector<ItemStack>& pocket : now.bag.pockets){
            for (ItemStack& stack : pocket){
                stack.count = (uint16_t)(stack.count - (stack.item == item ? 1 : 0));
            }
            std::erase_if(pocket, [](const ItemStack& stack){ return stack.count == 0; });
        }
    }
    void heal(){
        for (Pokemon& pokemon : now.party){
            pokemon.hp = pokemon.max_hp;
            pokemon.status = 0;
            for (MoveSlot& move : pokemon.moves){
                move.pp = move_facts(move.id).pp;
            }
        }
    }

    void talk_to(uint16_t map, uint32_t object){
        if (map == TOWN && object == 1){
            talks++;
            if (now.flags[MET]){
                run(1, {say(9), button()});
                return;
            }
            run(1, {say(4), say(5, 12), ask([](SmallGame& game, bool yes){
                if (!yes){
                    game.go_on_with({say(6), button()});
                    return;
                }
                game.go_on_with({say(7), call([](SmallGame& last){
                    last.give(POKE_BALL, 8);
                    last.now.flags[MET] = true;
                    last.now.vars[STORY] = 1;
                    last.now.vars[0x4032] = 5;      //  of the clock: another one than in the file
                }), say(8), button()});
            })});
        }else if (map == CENTER){
            run(2, {say(1), say(120, 12), ask([](SmallGame& game, bool yes){
                if (!yes){
                    game.go_on_with({say(3), button()});
                    return;
                }
                game.healings++;
                game.go_on_with({say(2), pause(50), call([](SmallGame& last){
                    last.heal();
                    last.now.player.heal_spot = Place{TOWN, 15, 4};
                }), say(4), button()});
            })});
            now.bank = 213;
            return;
        }else if (map == ROAD && object == 4){
            if (now.beaten.contains(YOUNGSTER)){
                run(4, {say(13), button()});
            }else{
                run(4, {say(10), button(), call([](SmallGame& game){ game.fight_trainer(YOUNGSTER); })});
            }
        }else if (map == ROAD){
            bothered++;
            run(5, {say(20), button()});
        }else if (map == LAST_ROOM){
            if (now.beaten.contains(LEADER)){
                run(3, {say(12), button()});
                return;
            }
            if (std::exchange(faults.other_text, false)){
                run(9, {say(41), button()});
                return;
            }
            run(3, {say(10), button(), call([](SmallGame& game){ game.fight_trainer(LEADER); }), say(11), button(), call([](SmallGame& game){
                game.now.player.badges = 1;
                game.now.vars[STORY] = 3;
                game.now.flags[WON] = game.faults.forgets-- <= 0;
                if (game.hall_of_fame){
                    game.now.tasks.clear();
                    game.now.script.clear();
                    game.now.scene = Scene::HALL_OF_FAME;
                    game.now.delay = 300;
                    game.now.plan = {
                        [](SmallGame& last){ last.now.scene = Scene::CREDITS; last.now.delay = 2000; },
                        [](SmallGame& last){ last.now.scene = Scene::TITLE; last.now.delay = 30; },
                    };
                }
            })});
        }
        now.bank = 200;
    }

    void step_is_over(){
        const Place place = now.player.place;
        const char letter = letter_of(place.map, place.x, place.z);
        if (is_outside(place.map)){
            const uint16_t map = place.x < 32 ? TOWN : ROAD;
            if (map != place.map){
                now.player.place.map = map;
                enter(map);
            }
        }
        if (on_step && on_step(*this)){
            return;
        }
        if (sees_him()){
            return;
        }
        if (now.player.place.map == ROAD && place.x == 38 && place.z < 6 && now.vars[STORY] == 1){
            run(7, {say(30), button(), call([](SmallGame& game){ game.fight_trainer(RIVAL); }), say(31), button(), call([](SmallGame& game){
                game.now.vars[STORY] = 2;
                game.go_on_with(carry(Facing::RIGHT, 1));
            })});
            now.bank = 200;
            return;
        }
        if (letter == 's'){
            change_map(Place{HALL, 3, 1}, Facing::DOWN);
            return;
        }
        if (now.repel > 0 && --now.repel == 0){
            run(8, {say(40), button()});
            return;
        }
        if (letter == 'w' && now.repel == 0 && now.random() % (uint32_t)faults.encounters == 0){
            const int level = 3 + (int)(now.random() % 2);
            const uint16_t species = now.random() % 2 == 0 ? STARLY : BIDOOF;
            start_battle(BattleKind::WILD, 0, {pokemon_of(species, level, {TACKLE})});
            now.battle.battlers[1].shiny = faults.shiny && wild_ones == 0;
            wild_ones++;
        }
    }
    bool sees_him(){
        for (size_t c = 0; c < now.people.size(); c++){
            MapObject& person = now.people[c];
            if (person.trainer == 0 || now.beaten.contains(person.trainer)){
                continue;
            }
            for (int far = 1; far <= person.sight; far++){
                const Place seen = next_to(Place{person.map, person.x, person.z}, person.facing, far);
                if (seen.x == now.player.place.x && seen.z == now.player.place.z){
                    const Place beside = next_to(seen, person.facing, -1);
                    const uint16_t trainer = person.trainer;
                    run(6, {pause(20), call([c, beside](SmallGame& game){
                        game.now.people[c].x = beside.x;
                        game.now.people[c].z = beside.z;
                    }), pause(far * 8), say(10), button(), call([trainer](SmallGame& game){ game.fight_trainer(trainer); })});
                    now.bank = 200;
                    return true;
                }
                if (tile_of(person.map, seen.x, seen.z).blocked){
                    break;
                }
            }
        }
        return false;
    }


    //
    //  Maps
    //

    void enter(uint16_t map){
        now.people.clear();
        const auto add = [&](uint32_t id, int x, int z, Facing facing, uint16_t trainer = 0, int sight = 0){
            MapObject person;
            person.id = id;
            person.map = map;
            person.graphics = 10 + id;
            person.x = x;
            person.z = z;
            person.facing = facing;
            person.trainer = trainer;
            person.script = trainer != 0 ? 2999u + trainer : id;
            person.sight = sight;
            person.trainer_type = trainer != 0 ? 1 : 0;
            now.people.emplace_back(person);
        };
        switch (map){
        case TOWN:
            add(1, 6, 4, Facing::DOWN);
            break;
        case ROAD:
            add(2, 41, 4, Facing::DOWN);
            if (faults.closed){
                add(6, 41, 5, Facing::DOWN);
            }
            add(4, 46, 8, faults.youngster_looks_away ? Facing::UP : Facing::DOWN, YOUNGSTER, 3);
            break;
        case CENTER:
            add(3, 5, 2, Facing::DOWN);
            break;
        case HALL:
            now.drawn = DrawnDoor{(int)(now.random() % 2), 3, 2};
            break;
        case LAST_ROOM:
            add(1, 3, 6, Facing::UP);
            break;
        default:
            break;
        }
    }
    void change_map(const Place& to, Facing facing){
        now.tasks = {FieldTask::MAP_CHANGE};
        now.delay = 10;
        now.plan.emplace_back([to, facing](SmallGame& game){
            game.now.drawn.reset();
            game.now.player.place = to;
            game.now.player.facing = facing;
            game.enter(to.map);
            game.now.fade = 6;
            game.now.delay = 6;
        });
        now.plan.emplace_back([](SmallGame& game){ game.now.tasks.clear(); });
    }
    //  Pressing on, where a door is. False: there is none.
    bool goes_through(Facing direction){
        const Place place = now.player.place;
        const auto is = [&](uint16_t map, int x, int z, Facing way){
            return place == Place{map, x, z} && direction == way;
        };
        if (is(TOWN, 15, 4, Facing::UP)){
            change_map(Place{CENTER, 5, 7}, Facing::UP);
        }else if (is(CENTER, 5, 7, Facing::DOWN)){
            change_map(Place{TOWN, 15, 4}, Facing::DOWN);
        }else if (is(HALL, 2, 4, Facing::DOWN) || is(HALL, 4, 4, Facing::DOWN)){
            const bool right = now.drawn && now.drawn->door == (place.x == 2 ? 0 : 1);
            wrong_doors += right ? 0 : 1;
            change_map(Place{right ? LAST_ROOM : HALL, 3, 1}, Facing::DOWN);
        }else{
            return false;
        }
        return true;
    }
    bool is_taken(const Place& place) const{
        return std::any_of(now.people.begin(), now.people.end(), [&](const MapObject& person){ return person.x == place.x && person.z == place.z; });
    }

    //  The old man and the one on the road walk about.
    void move_people(){
        for (MapObject& person : now.people){
            const bool walks = (person.map == TOWN && person.id == 1) || (person.map == ROAD && person.id == 2 && !faults.in_the_way && !faults.closed);
            if (!walks || now.random() % 60 != 0){
                continue;
            }
            person.facing = (Facing)(now.random() % 4);
            const Place to = next_to(Place{person.map, person.x, person.z}, person.facing);
            const bool stays =
                person.map == TOWN ? to.x >= 3 && to.x <= 8 && to.z >= 3 && to.z <= 5 :
                to.x >= 40 && to.x <= 43 && to.z >= 4 && to.z <= 5;
            if (stays && !is_taken(to) && !(to == now.player.place)){
                person.x = to.x;
                person.z = to.z;
            }
        }
    }

    void walk(const Keys& keys){
        PlayerState& player = now.player;
        if (now.step_time > 0 && --now.step_time > 0){
            return;
        }
        const bool was_moving = player.moving && player.motion == Motion::MOVING;
        player.moving = false;
        player.motion = Motion::NONE;
        if (now.steps){
            now.steps = false;
            step_is_over();
            if (!now.tasks.empty()){
                return;
            }
        }
        if ((keys.fresh & BUTTON_X) != 0){
            now.tasks = {FieldTask::START_MENU};
            now.menu_deaf = 5;
            return;
        }
        if ((keys.fresh & BUTTON_A) != 0){
            const Place ahead = next_to(player.place, player.facing);
            const Place behind = next_to(ahead, player.facing);
            const bool counter = letter_of(ahead.map, ahead.x, ahead.z) == 'c';
            for (const MapObject& person : now.people){
                if ((person.x == ahead.x && person.z == ahead.z) || (counter && person.x == behind.x && person.z == behind.z)){
                    talk_to(person.map, person.id);
                    return;
                }
            }
        }
        const std::pair<uint16_t, Facing> ways[]{
            {BUTTON_UP, Facing::UP}, {BUTTON_DOWN, Facing::DOWN}, {BUTTON_LEFT, Facing::LEFT}, {BUTTON_RIGHT, Facing::RIGHT},
        };
        for (const auto& [pad, way] : ways){
            if ((keys.held & pad) == 0){
                continue;
            }
            if (player.facing != way && !was_moving){
                player.facing = way;
                player.moving = true;
                player.motion = Motion::TURNING;
                now.step_time = 3;
                return;
            }
            player.facing = way;
            if (goes_through(way)){
                return;
            }
            player.moving = true;
            player.motion = Motion::MOVING;
            const Place to = next_to(player.place, way);
            const Tile tile = tile_of(to.map, to.x, to.z);
            const Place over = next_to(to, way);
            if (tile.behaviour == 0x3B && way == Facing::DOWN && !is_taken(over)){
                player.place = over;
                now.step_time = 16;
                now.steps = true;
                return;
            }
            now.step_time = (keys.held & BUTTON_B) != 0 ? 4 : 8;
            if (!tile.blocked && !is_taken(to)){
                player.place.x = to.x;
                player.place.z = to.z;
                now.steps = true;
                tiles++;
            }
            return;
        }
    }


    //
    //  Battles
    //

    void fight_trainer(uint16_t trainer){
        const int level = trainer == RIVAL ? faults.rival_level : trainer == YOUNGSTER ? 6 : faults.leader_level;
        std::vector<Pokemon> team{pokemon_of(STARLY, level, {TACKLE})};
        if (trainer == LEADER){
            team.emplace_back(pokemon_of(BIDOOF, level, {TACKLE}));
        }
        if (now.tasks.empty()){
            now.tasks = {FieldTask::SCRIPT};
        }
        start_battle(BattleKind::TRAINER, trainer, team);
    }
    void start_battle(BattleKind kind, uint16_t trainer, const std::vector<Pokemon>& enemies){
        now.tasks.insert(now.tasks.begin(), FieldTask::ENCOUNTER);
        now.battle = BattleState();
        BattleState& battle = now.battle;
        battle.phase = BattlePhase::STARTING;
        battle.kind = kind;
        battle.cannot_run = kind == BattleKind::TRAINER;
        battle.trainers[1] = trainer;
        battle.parties[0] = now.party;
        battle.parties[1] = enemies;
        battle.battlers.emplace_back(battler_of(now.party[0], 0, 0));
        battle.battlers.emplace_back(battler_of(enemies[0], 1, 0));
        for (uint8_t c = 0; c < 6; c++){
            battle.party_order[c] = c;
        }
        now.delay = 20;
        now.plan = {
            [](SmallGame& game){ game.now.scene = Scene::LOADING; game.now.delay = 5; },
            [](SmallGame& game){ game.now.scene = Scene::BATTLE; game.now.delay = 30; },
            [](SmallGame& game){ game.now.battle.phase = BattlePhase::RUNNING; game.now.delay = 40; },
            [](SmallGame& game){ game.open(BattleAsk::COMMAND); },
        };
    }
    void open(BattleAsk ask){
        now.battle.ask = ask;
        for (size_t c = 0; c < 4; c++){
            now.battle.max_pp[c] = move_facts(now.battle.battlers[0].moves[c].id).pp;
        }
    }
    void then(int loops, Deed deed){
        now.plan.emplace_back([loops](SmallGame& game){ game.now.delay = loops; });
        now.plan.emplace_back(std::move(deed));
    }
    //  A menu closes, and a moment later comes the next one.
    void to(BattleAsk ask){
        now.battle.ask = BattleAsk::BUSY;
        then(3, [ask](SmallGame& game){ game.open(ask); });
    }

    void battle_touched(Touch at){
        BattleState& battle = now.battle;
        const auto in = [&](const TouchBox& box){ return box.contains(at.x, at.y); };
        switch (battle.ask){
        case BattleAsk::COMMAND:
            if (in(BattleTouch::FIGHT)){
                to(BattleAsk::MOVE);
            }else if (in(BattleTouch::BAG)){
                to(BattleAsk::BAG_POCKET);
            }else if (in(BattleTouch::RUN)){
                battle.ask = BattleAsk::BUSY;
                if (battle.kind == BattleKind::TRAINER){
                    then(30, [](SmallGame& game){ game.open(BattleAsk::COMMAND); });
                }else{
                    flights++;
                    then(30, [](SmallGame& game){ game.end_battle(BattleResult::PLAYER_FLED); });
                }
            }
            break;
        case BattleAsk::MOVE:
            if (in(BattleTouch::MOVE_CANCEL)){
                to(BattleAsk::COMMAND);
            }
            for (size_t c = 0; c < 4; c++){
                if (in(BattleTouch::MOVES[c]) && battle.battlers[0].moves[c].pp > 0){
                    battle.battlers[0].moves[c].pp--;
                    turn(battle.battlers[0].moves[c].id);
                }
            }
            break;
        case BattleAsk::BAG_POCKET:
            if (in(BattleTouch::CANCEL)){
                to(BattleAsk::COMMAND);
            }
            for (size_t c = 0; c < 4; c++){
                if (in(BattleTouch::BAG_POCKETS[c])){
                    battle.bag_pocket = (uint8_t)c;
                    battle.bag_page = 0;
                    battle.bag_pages = 1;
                    battle.bag_items = c == 0 ? now.bag[Pocket::MEDICINE] : c == 2 ? now.bag[Pocket::BALLS] : std::vector<ItemStack>();
                    if (!battle.bag_items.empty()){
                        to(BattleAsk::BAG_ITEM);
                    }
                }
            }
            break;
        case BattleAsk::BAG_ITEM:
            if (in(BattleTouch::CANCEL)){
                to(BattleAsk::BAG_POCKET);
            }
            for (size_t c = 0; c < battle.bag_items.size(); c++){
                if (in(BattleTouch::BAG_ITEMS[c])){
                    battle.bag_selected = battle.bag_items[c].item;
                    to(BattleAsk::BAG_USE);
                }
            }
            break;
        case BattleAsk::BAG_USE:
            if (in(BattleTouch::CANCEL)){
                to(BattleAsk::BAG_ITEM);
            }else if (in(BattleTouch::USE)){
                if (battle.bag_selected == POTION){
                    battle.party_mode = BattlePartyMode::USE_ITEM;
                    to(BattleAsk::PARTY_LIST);
                    break;
                }
                take(battle.bag_selected);
                battle.ask = BattleAsk::BUSY;
                if (now.random() % 2 == 0){
                    then(60, [](SmallGame& game){
                        Pokemon wild = game.now.battle.parties[1][0];
                        wild.hp = (uint16_t)game.now.battle.battlers[1].hp;
                        game.now.party.emplace_back(wild);
                        game.caught++;
                        game.end_battle(BattleResult::CAUGHT);
                    });
                }else{
                    turn(0);
                }
            }
            break;
        case BattleAsk::PARTY_LIST:
            if (in(BattleTouch::CANCEL)){
                to(BattleAsk::BAG_ITEM);
            }else if (in(BattleTouch::PARTY[0])){
                take(POTION);
                potions++;
                Battler& own = battle.battlers[0];
                own.hp = std::min(own.hp + 20, own.max_hp);
                turn(0);
            }
            break;
        case BattleAsk::LEVEL_UP_BOX:
            battle.ask = BattleAsk::BUSY;
            break;
        default:
            break;
        }
    }

    //  "move" 0: something else was done with this turn.
    void turn(uint16_t move){
        BattleState& battle = now.battle;
        battle.ask = BattleAsk::BUSY;
        const bool first = battle.battlers[0].stats[2] >= battle.battlers[1].stats[2];
        for (int c = 0; c < 2; c++){
            if ((c == 0) == first){
                if (move != 0){
                    then(40, [move](SmallGame& game){ game.hit(0, move); });
                }
            }else{
                then(40, [](SmallGame& game){ game.hit(1, TACKLE); });
            }
        }
        then(10, [](SmallGame& game){ game.turn_is_over(); });
    }
    void hit(size_t user, uint16_t move){
        BattleState& battle = now.battle;
        const Battler& from = battle.battlers[user];
        Battler& target = battle.battlers[user ^ 1];
        if (from.hp <= 0 || target.hp <= 0){
            return;
        }
        const Prospect power = prospect(battle, from, target, move);
        target.hp = std::max(0, target.hp - power.least - (int)(now.random() % (uint32_t)(power.most - power.least + 1)));
    }
    void turn_is_over(){
        BattleState& battle = now.battle;
        battle.turn++;
        keep_party();
        if (battle.battlers[0].hp <= 0){
            then(60, [](SmallGame& game){ game.end_battle(BattleResult::LOST); });
            return;
        }
        if (battle.battlers[1].hp > 0){
            then(5, [](SmallGame& game){ game.open(BattleAsk::COMMAND); });
            return;
        }

        const Battler enemy = battle.battlers[1];
        Pokemon& own = now.party[0];
        own.experience += (uint32_t)species_facts(enemy.species).experience * enemy.level / 7 * (battle.kind == BattleKind::TRAINER ? 2u : 1u);
        then(50, [](SmallGame& game){
            Pokemon& fighter = game.now.party[0];
            const int level = level_of(species_facts(fighter.species).growth, fighter.experience);
            if (level <= fighter.level){
                return;
            }
            const Pokemon grown = pokemon_of(fighter.species, level, {});
            fighter.hp = (uint16_t)(fighter.hp + grown.max_hp - fighter.max_hp);
            fighter.max_hp = grown.max_hp;
            fighter.level = grown.level;
            fighter.stats = grown.stats;
            Battler& battler = game.now.battle.battlers[0];
            const std::array<BattleMove, 4> moves = battler.moves;
            battler = battler_of(fighter, 0, 0);
            battler.moves = moves;
            game.now.battle.parties[0] = game.now.party;
            game.open(BattleAsk::LEVEL_UP_BOX);
        });
        then(20, [](SmallGame& game){
            BattleState& state = game.now.battle;
            const size_t next = state.battlers[1].party_slot + 1u;
            if (next < state.parties[1].size()){
                state.battlers[1] = battler_of(state.parties[1][next], 1, (uint8_t)next);
                game.then(40, [](SmallGame& last){ last.open(BattleAsk::COMMAND); });
            }else{
                game.end_battle(BattleResult::WON);
            }
        });
    }
    //  The party knows what the battlers lost.
    void keep_party(){
        BattleState& battle = now.battle;
        for (size_t side = 0; side < 2; side++){
            const Battler& battler = battle.battlers[side];
            Pokemon& pokemon = battle.parties[side][battler.party_slot];
            pokemon.hp = (uint16_t)battler.hp;
            for (size_t c = 0; c < 4; c++){
                pokemon.moves[c].pp = battler.moves[c].pp;
            }
        }
        now.party[0].hp = battle.parties[0][0].hp;
        now.party[0].moves = battle.parties[0][0].moves;
    }
    void end_battle(BattleResult result){
        BattleState& battle = now.battle;
        keep_party();
        battle.result = result;
        battle.ask = BattleAsk::BUSY;
        battle.phase = BattlePhase::ENDING;
        if (result == BattleResult::WON && battle.trainers[1] != 0){
            now.beaten.insert(battle.trainers[1]);
        }
        then(20, [](SmallGame& game){ game.now.battle.phase = BattlePhase::DONE; });
        then(4, [](SmallGame& game){ game.now.scene = Scene::LOADING; });
        const bool goes_on = result != BattleResult::LOST || (faults.rival_may_win && battle.trainers[1] == RIVAL);
        then(5, [result, goes_on](SmallGame& game){
            game.now.scene = Scene::FIELD;
            game.now.fade = 8;
            game.losses += result == BattleResult::LOST ? 1 : 0;
            if (goes_on){
                return;
            }
            game.now.script.clear();
            game.now.tasks = {FieldTask::BLACK_OUT};
        });
        if (goes_on){
            then(6, [](SmallGame& game){ game.now.tasks.erase(game.now.tasks.begin()); });
        }
    }

    //
    //  Menus
    //

    void menu_loop(const Keys& keys){
        const int count = (int)ENTRIES.size();
        if (now.menu_deaf > 0){
            now.menu_deaf--;
        }else if ((keys.fresh & BUTTON_UP) != 0){
            now.menu_row = (now.menu_row + count - 1) % count;
        }else if ((keys.fresh & BUTTON_DOWN) != 0){
            now.menu_row = (now.menu_row + 1) % count;
        }else if ((keys.fresh & (BUTTON_B | BUTTON_X)) != 0){
            now.tasks.clear();
        }else if ((keys.fresh & BUTTON_A) != 0){
            choose(ENTRIES[(size_t)now.menu_row]);
        }
    }
    void choose(StartMenuEntry entry){
        if (entry == StartMenuEntry::EXIT){
            now.tasks.clear();
        }else if (entry == StartMenuEntry::BAG){
            now.scene = Scene::BAG;
            now.fade = 5;
            now.bag_screen = BagMenuState();
            now.bag_screen.pocket_count = 8;
            now.bag_screen.phase = BagPhase::CHOOSE_ITEM;
        }else if (entry == StartMenuEntry::SAVE){
            const auto write = [](SmallGame& game, bool yes){
                if (!yes){
                    game.now.menu_deaf = 5;
                    return;
                }
                game.go_on_with({say(17, 40), call([](SmallGame& last){ last.write_cartridge(); }), pause(60), say(18), pause(20), call([](SmallGame& last){
                    last.now.tasks.clear();
                    last.now.script.clear();
                    last.saves++;
                })});
            };
            run(2005, {say(15), ask([write](SmallGame& game, bool yes){
                if (yes){
                    game.go_on_with({say(16), ask(write)});
                }else{
                    game.now.menu_deaf = 5;
                }
            })});
        }
    }
    void bag_loop(const Keys& keys){
        BagMenuState& bag = now.bag_screen;
        const int pocket = (int)bag.pocket;
        const int count = (int)now.bag[bag.pocket].size();
        if (bag.phase == BagPhase::CHOOSE_ACTION){
            const bool up_or_down = (keys.fresh & (BUTTON_UP | BUTTON_DOWN)) != 0;
            bag.menu->cursor ^= up_or_down ? 1 : 0;
            if ((keys.fresh & BUTTON_B) != 0 || ((keys.fresh & BUTTON_A) != 0 && bag.menu->cursor == 1)){
                bag.phase = BagPhase::CHOOSE_ITEM;
            }else if ((keys.fresh & BUTTON_A) != 0){
                now.scene = Scene::PARTY_MENU;
                now.fade = 5;
                now.party_screen = PartyMenuState();
                now.party_screen.mode = 5;
                now.party_screen.phase = PartyPhase::CHOOSE_POKEMON;
                now.party_screen.item = bag.item;
            }
            return;
        }
        if ((keys.fresh & BUTTON_LEFT) != 0){
            bag.pocket = (Pocket)((pocket + 7) % 8);
            bag.selected = 0;
        }else if ((keys.fresh & BUTTON_RIGHT) != 0){
            bag.pocket = (Pocket)((pocket + 1) % 8);
            bag.selected = 0;
        }else if ((keys.fresh & BUTTON_DOWN) != 0 && bag.selected >= 0){
            bag.selected++;
        }else if ((keys.fresh & BUTTON_UP) != 0){
            bag.selected = bag.selected < 0 ? count - 1 : std::max(0, bag.selected - 1);
        }else if ((keys.fresh & BUTTON_B) != 0){
            now.scene = Scene::FIELD;
            now.tasks = {FieldTask::START_MENU};
            now.menu_deaf = 5;
        }else if ((keys.fresh & BUTTON_A) != 0 && bag.selected >= 0){
            bag.phase = BagPhase::CHOOSE_ACTION;
            MenuState menu;
            menu.values = {0, MenuState::CANCEL};
            menu.visible = 2;
            menu.cancel_with_b = true;
            menu.accepts_input = true;
            bag.menu = menu;
            bag.actions = {BagAction::USE, BagAction::CANCEL};
        }
        const int items = (int)now.bag[bag.pocket].size();
        bag.selected = bag.selected >= items ? -1 : bag.selected;
    }
    void party_loop(const Keys& keys){
        PartyMenuState& screen = now.party_screen;
        const auto back = [&]{
            now.scene = Scene::BAG;
            now.fade = 5;
            now.bag_screen.phase = BagPhase::CHOOSE_ITEM;
            now.bag_screen.selected = now.bag[now.bag_screen.pocket].empty() ? -1 : 0;
        };
        if (screen.phase == PartyPhase::MESSAGE){
            if (now.screen_time > 0){
                now.screen_time--;
            }else if (keys.a_or_b()){
                back();
            }
            return;
        }
        if ((keys.fresh & BUTTON_B) != 0){
            back();
        }else if ((keys.fresh & BUTTON_RIGHT) != 0){
            screen.slot = screen.slot == PartyMenuState::CANCEL_SLOT ? 0 : screen.slot + 1 < (int)now.party.size() ? screen.slot + 1 : PartyMenuState::CANCEL_SLOT;
        }else if ((keys.fresh & BUTTON_A) != 0 && screen.slot < (int)now.party.size()){
            Pokemon& pokemon = now.party[(size_t)screen.slot];
            if (pokemon.hp > 0 && pokemon.hp < pokemon.max_hp){
                pokemon.hp = (uint16_t)std::min(pokemon.hp + 20, (int)pokemon.max_hp);
                take(POTION);
                potions++;
            }
            screen.phase = PartyPhase::MESSAGE;
            now.screen_time = 15;
        }
    }

    void write_cartridge(){
        cartridge = Cartridge{now.player, now.party, now.bag, now.flags, now.vars, now.beaten};
    }
    void continue_save(){
        now.player = cartridge->player;
        now.party = cartridge->party;
        now.bag = cartridge->bag;
        now.flags = cartridge->flags;
        now.vars = cartridge->vars;
        now.beaten = cartridge->beaten;
        now.player.moving = false;
        now.player.motion = Motion::NONE;
        now.steps = false;
        enter(now.player.place.map);
        now.scene = Scene::FIELD;
        now.tasks = {FieldTask::MAP_CHANGE};
        now.fade = 8;
        now.delay = 15;
        now.plan = {[](SmallGame& game){ game.now.tasks.clear(); }};
    }

private:
    void loop(const Keys& keys){
        (void)now.random();
        if (now.fade > 0){
            now.fade--;
            return;
        }
        if (now.scene == Scene::BATTLE && now.battle.ask != BattleAsk::BUSY){
            if (now.battle.ask == BattleAsk::LEVEL_UP_BOX && (keys.a_or_b() || keys.touch)){
                battle_touched(Touch{0, 0});
            }else if (keys.touch){
                battle_touched(*keys.touch);
            }
            return;
        }
        if (now.delay > 0){
            now.delay--;
            return;
        }
        if (!now.plan.empty()){
            const Deed deed = std::move(now.plan.front());
            now.plan.pop_front();
            deed(*this);
            return;
        }
        switch (now.scene){
        case Scene::FIELD:
            field_loop(keys);
            break;
        case Scene::BAG:
            bag_loop(keys);
            break;
        case Scene::PARTY_MENU:
            party_loop(keys);
            break;
        case Scene::TITLE:
            if (keys.fresh == BUTTON_A){
                now.scene = Scene::MAIN_MENU;
                now.fade = 8;
            }
            break;
        case Scene::MAIN_MENU:
            if (keys.fresh == BUTTON_A && cartridge){
                continue_save();
            }
            break;
        default:
            break;
        }
    }
    void field_loop(const Keys& keys){
        if (now.tasks.empty()){
            move_people();
            walk(keys);
            return;
        }
        switch (now.tasks[0]){
        case FieldTask::SCRIPT:
            script_loop(keys);
            break;
        case FieldTask::START_MENU:
            menu_loop(keys);
            break;
        case FieldTask::BLACK_OUT:
            if (keys.a_or_b()){
                heal();
                change_map(Place{CENTER, 5, 5}, Facing::UP);
            }
            break;
        default:
            break;
        }
    }
    void script_loop(const Keys& keys){
        if (now.script.empty()){
            now.tasks.erase(now.tasks.begin());
            return;
        }
        ScriptLine& line = now.script.front();
        bool over = false;
        bool yes = false;
        switch (line.wait){
        case ScriptWait::PRINTING:
            line.time -= (keys.held & (BUTTON_A | BUTTON_B)) != 0 ? 3 : 1;
            over = line.time <= 0;
            break;
        case ScriptWait::BUTTON:
            over = keys.a_or_b();
            break;
        case ScriptWait::YES_NO:
            if (line.time > 0){
                line.time--;
            }else if ((keys.fresh & (BUTTON_UP | BUTTON_DOWN)) != 0){
                line.cursor ^= 1;
            }else if (keys.a_or_b()){
                over = true;
                yes = (keys.fresh & BUTTON_A) != 0 && line.cursor == 0;
            }
            break;
        default:
            over = --line.time <= 0;
            break;
        }
        if (!over){
            return;
        }
        now.position += 7;
        const std::function<void(SmallGame&, bool)> what = std::move(line.then);
        now.script.pop_front();
        if (what){
            what(*this, yes);
        }
    }

public:
    //  Writes all of it to the memory.
    void show(){
        PlayerState player = now.player;
        player.tile = tile_of(player.place.map, player.place.x, player.place.z).behaviour;
        player.on_map = now.scene != Scene::TITLE && now.scene != Scene::MAIN_MENU;
        if (player.on_map && (!m_shown_place || m_shown_place->map != player.place.map || m_shown_place->x / 8 != player.place.x / 8 || m_shown_place->z / 8 != player.place.z / 8)){
            m_shown_place = player.place;
            MapGrid grid;
            const uint16_t map = player.place.map;
            grid.id = (uint8_t)(is_outside(map) ? 1 : map);
            grid.width = is_outside(map) ? 2 : 1;
            grid.height = 1;
            grid.maps = is_outside(map) ? std::vector<uint16_t>{TOWN, ROAD} : std::vector<uint16_t>{map};
            memory.set_map(grid, player.place.x, player.place.z, [map](int x, int z){ return tile_of(map, x, z); });
        }
        memory.set_player(player);
        memory.set_party(now.party);
        memory.set_bag(now.bag);
        for (const auto& [id, value] : now.flags){
            m_flags.insert(id);
            (void)value;
        }
        for (uint16_t id : m_flags){
            const auto flag = now.flags.find(id);
            memory.set_flag(id, flag != now.flags.end() && flag->second);
        }
        for (const auto& [id, value] : now.vars){
            m_vars.insert(id);
            (void)value;
        }
        for (uint16_t id : m_vars){
            const auto var = now.vars.find(id);
            memory.set_var(id, var != now.vars.end() ? var->second : (uint16_t)0);
        }
        for (uint16_t trainer : {RIVAL, YOUNGSTER, LEADER}){
            memory.set_trainer_defeated(trainer, now.beaten.contains(trainer));
        }
        memory.set_drawn_door(now.drawn);
        SaveInfo info;
        info.exists = cartridge.has_value();
        info.count = 40 + (uint32_t)saves;
        memory.set_save_info(info);

        UiFrame ui;
        ui.loops = now.loops;
        ui.held = m_held;
        ui.pressed = m_pressed;
        ui.touching = m_touched;
        ui.touch_x = (uint8_t)m_touch.x;
        ui.touch_y = (uint8_t)m_touch.y;
        ui.fade_running = now.fade > 0;

        switch (now.scene){
        case Scene::FIELD:
            show_field(ui);
            break;
        case Scene::BATTLE:
            memory.show(now.battle);
            break;
        case Scene::BAG:{
            BagMenuState bag = now.bag_screen;
            const std::vector<ItemStack>& stacks = now.bag[bag.pocket];
            bag.item = bag.selected >= 0 && bag.selected < (int)stacks.size() ? stacks[(size_t)bag.selected].item : (uint16_t)0;
            now.bag_screen.item = bag.item;
            if (bag.phase != BagPhase::CHOOSE_ACTION){
                bag.menu.reset();
                bag.actions.clear();
            }
            memory.show(bag);
            break;
        }
        case Scene::PARTY_MENU:
            memory.show(now.party_screen);
            break;
        case Scene::MAIN_MENU:{
            MainMenuState menu;
            menu.present[MainMenuState::CONTINUE] = cartridge.has_value();
            menu.present[MainMenuState::NEW_GAME] = true;
            menu.accepts_input = now.fade == 0;
            memory.show(menu);
            break;
        }
        default:
            memory.show(now.scene, 1);
            break;
        }
        memory.set_frame(ui);
    }

private:
    void show_field(UiFrame& ui){
        FieldState field;
        field.loaded = true;
        field.tasks = now.tasks;
        memory.show_field(field);
        memory.set_objects(now.people);
        const bool scripted = std::find(now.tasks.begin(), now.tasks.end(), FieldTask::SCRIPT) != now.tasks.end();
        if (scripted){
            ScriptState script;
            script.id = now.script_id;
            script.position = now.position;
            script.bank = now.bank;
            script.message_open = true;
            if (!now.script.empty()){
                const ScriptLine& line = now.script.front();
                script.wait = line.wait;
                if (line.wait == ScriptWait::PRINTING){
                    m_message = line.message;
                }
                script.message = line.wait == ScriptWait::PRINTING || line.menu ? m_message : -1;
                if (line.menu){
                    MenuState menu;
                    menu.values = {0, MenuState::CANCEL};
                    menu.visible = 2;
                    menu.cursor = line.cursor;
                    menu.cancel_with_b = true;
                    menu.accepts_input = line.time == 0;
                    script.menu = menu;
                }
                ui.text_printing = line.wait == ScriptWait::PRINTING;
            }
            memory.set_script(script);
        }
        if (!now.tasks.empty() && now.tasks.back() == FieldTask::START_MENU){
            StartMenuState menu;
            menu.entries = ENTRIES;
            menu.cursor = now.menu_row;
            menu.accepts_input = now.menu_deaf == 0 && !scripted;
            memory.set_start_menu(menu);
        }
    }

public:
    PretendMemory memory;
    Faults faults;
    Everything now;
    std::optional<Cartridge> cartridge;
    std::shared_ptr<std::vector<Everything>> states = std::make_shared<std::vector<Everything>>();
    bool hall_of_fame = true;

    //  What a test has happen at the end of a step. True: something did.
    std::function<bool(SmallGame&)> on_step;

    //  What happened, over all tries.
    int talks = 0;
    int bothered = 0;
    int healings = 0;
    int losses = 0;
    int wild_ones = 0;
    int flights = 0;
    int caught = 0;
    int potions = 0;
    int saves = 0;
    int resets = 0;
    int wrong_doors = 0;
    int states_kept = 0;
    int states_loaded = 0;
    int tiles = 0;

private:
    static inline const std::vector<StartMenuEntry> ENTRIES{
        StartMenuEntry::POKEMON, StartMenuEntry::BAG, StartMenuEntry::SAVE, StartMenuEntry::EXIT,
    };

    std::minstd_rand m_faults;
    uint64_t m_frames = 0;
    int m_picture = 0;
    int m_pictures = 2;
    uint16_t m_held = 0;
    uint16_t m_pressed = 0;
    bool m_touched = false;
    Touch m_touch;
    uint32_t m_presses = 0;
    uint16_t m_sent = 0;
    uint16_t m_unseen = 0;
    uint32_t m_new_presses = 0;
    int m_message = -1;
    std::optional<Place> m_shown_place;
    std::set<uint16_t> m_flags;
    std::set<uint16_t> m_vars;
};


//
//  What the program around it keeps
//

class Host : public StoryHost{
public:
    virtual void log(const std::string& text) override{ lines.emplace_back(text); }
    virtual void progress(const StoryProgress& progress) override{
        last = progress;
        reports++;
    }
    virtual void failed(const std::string& problem, const std::string& state) override{
        problems.emplace_back(problem);
        said_what_it_saw = said_what_it_saw && !state.empty();
    }
    virtual void keep_state(const std::string& name, const std::vector<uint8_t>& state) override{
        if (state.empty()){
            states.erase(name);
        }else{
            states[name] = state;
        }
    }
    virtual std::vector<uint8_t> kept_state(const std::string& name) override{
        const auto found = states.find(name);
        return found == states.end() ? std::vector<uint8_t>() : found->second;
    }

    bool has_line(const std::string& part) const{
        return std::any_of(lines.begin(), lines.end(), [&](const std::string& line){ return line.find(part) != std::string::npos; });
    }
    std::string all() const{
        std::string text;
        for (const std::string& line : lines){
            text += "\n    " + line;
        }
        return text;
    }

    std::vector<std::string> lines;
    std::vector<std::string> problems;
    std::map<std::string, std::vector<uint8_t>> states;
    StoryProgress last;
    uint64_t reports = 0;
    bool said_what_it_saw = true;
};

//  Plays it. "error": what a StoryError said.
struct Played{
    std::optional<StoryEnd> end;
    std::string error;
};
Played play(SmallGame& game, Host& host, const StorySettings& settings, const std::string& text = STORY_TEXT){
    Played ret;
    const StoryFile story = read_story(text, settings.starter);
    try{
        ret.end = play_story(game, story, settings, host);
    }catch (const StoryError& error){
        ret.error = error.what();
    }
    return ret;
}
StorySettings from_the_start(){
    StorySettings settings;
    settings.start_at = "01";
    return settings;
}


//
//  Tests
//

UnitTestResult test_whole_story(){
    Failures failures;
    std::vector<Faults> all(8);
    all[1].name = "presses get lost";
    all[1].lost_presses = 3;
    all[2].name = "a slow game";
    all[2].slow = true;
    all[3].name = "many wild Pokemon";
    all[3].encounters = 2;
    all[4].name = "no states";
    all[4].has_states = false;
    all[5].name = "everything at once";
    all[5].lost_presses = 4;
    all[5].slow = true;
    all[5].encounters = 3;
    all[5].youngster_looks_away = true;
    all[6].name = "presses that the game never sees";
    all[6].unseen_presses = 7;
    all[7].name = "another text";
    all[7].other_text = true;
    for (const Faults& faults : all){
        failures.at(faults.name);
        SmallGame game(faults);
        Host host;
        const Played played = play(game, host, from_the_start());
        failures.check(played.end == StoryEnd::HALL_OF_FAME, "It didn't get to the end. " + played.error + host.all());
        failures.check(game.now.beaten == std::set<uint16_t>{RIVAL, YOUNGSTER, LEADER}, "Not all trainers are beaten.");
        failures.check(game.caught > 0 && game.now.party.size() == 2, "It didn't catch one Pokemon.");
        failures.check(game.now.party[0].level >= 9, "It didn't train.");
        failures.check(game.healings >= 1, "It wasn't at the nurse.");
        failures.check(game.wrong_doors == 0, "It took a wrong door.");
        failures.check(host.last.badges == 1 && host.last.checkpoint == "05" && host.reports > 100, "The progress is wrong.");
        failures.check(faults.has_states ? game.states_kept > 5 : game.saves == 5, "It didn't keep the states.");
        failures.check(game.saves >= 5, "It didn't save at each checkpoint.");
        failures.check(host.states.size() <= 3, "It keeps states that nobody needs any more.");
    }
    return failures.result();
}

UnitTestResult test_lost_battles(){
    Failures failures;
    {
        failures.at("more levels");
        Faults faults;
        faults.leader_level = 10;
        SmallGame game(faults);
        Host host;
        const Played played = play(game, host, from_the_start());
        failures.check(played.end == StoryEnd::HALL_OF_FAME, "It didn't get to the end. " + played.error + host.all());
        failures.check(host.has_line("Back to checkpoint 03, for a training of 3 levels more."), "It didn't train." + host.all());
        failures.check(game.now.party[0].level >= 12, "The training was too short.");
        failures.check(game.losses >= 2 && host.last.losses == (uint64_t)game.losses, "It counts the losses wrong." + host.all());
        failures.check(host.problems.size() == (size_t)game.losses && host.said_what_it_saw, "The program around it wasn't told of them.");
    }
    {
        failures.at("nobody can win");
        Faults faults;
        faults.leader_level = 70;
        SmallGame game(faults);
        Host host;
        StorySettings settings = from_the_start();
        settings.tries = 3;
        const Played played = play(game, host, settings);
        failures.check(!played.end && played.error.find("didn't work out after") != std::string::npos, "It should give up. " + played.error + host.all());
        failures.check(played.error.find("more levels for the training") != std::string::npos, "It should say what the player can do. " + played.error);
        failures.check(game.losses > 3 && game.losses < 40, "It tried " + std::to_string(game.losses) + " times.");
    }
    {
        failures.at("the training is in the same checkpoint");
        Faults faults;
        faults.leader_level = 10;
        SmallGame game(faults);
        Host host;
        std::string text = STORY_TEXT;
        //  Two checkpoints less: 3, 4 and 5 are one now.
        text = replaced(text, R"x(]}]},
{"id":"04","title":"Over the ledge","start":[2,48,3,"E"],"end":[11,3,1,"S"],"badges":0,"money":0,"party":[{"fighter":true,"taught":[]},{"species":399,"taught":[]}],
 "state":{"beaten":[301]},"steps":[)x", "]},");
        text = replaced(text, R"x(]}]},
{"id":"05","title":"The leader","start":[11,3,1,"S"],"end":[12,3,5,"S"],"badges":1,"money":0,"party":[{"fighter":true,"taught":[]},{"species":399,"taught":[]}],
 "state":{"vars":{"0x4100":3},"set":[901],"beaten":[302]},"steps":[)x", "]},");
        text = replaced(text, R"x("end":[2,48,3,"E"],"badges":0,)x", R"x("end":[12,3,5,"S"],"state":{"vars":{"0x4100":3},"set":[901],"beaten":[301,302]},"badges":1,)x");
        const Played played = play(game, host, from_the_start(), text);
        failures.check(played.end == StoryEnd::HALL_OF_FAME, "It didn't get to the end. " + played.error + host.all());
        failures.check(host.has_line("This time the training goes on for 3 levels more"), "It didn't train more." + host.all());
    }
    return failures.result();
}

UnitTestResult test_wrong_state(){
    Failures failures;
    for (int forgets : {1, 1000}){
        for (bool go_on : {false, true}){
            failures.at("the game forgets it " + std::to_string(forgets) + " times, " + (go_on ? "go on" : "stop"));
            Faults faults;
            faults.strong = true;
            faults.forgets = forgets;
            SmallGame game(faults);
            game.hall_of_fame = false;
            Host host;
            StorySettings settings = from_the_start();
            settings.tries = 3;
            settings.go_on_with_other_state = go_on;
            const std::string text = replaced(replaced(STORY_TEXT, R"x(,{"hall_of_fame":true})x", ""), R"x("complete":true)x", R"x("complete":false)x");
            const Played played = play(game, host, settings, text);
            failures.check(host.problems.size() == (forgets == 1 || go_on ? 1u : 3u), "It failed " + std::to_string(host.problems.size()) + " times." + host.all());
            failures.check(!host.problems.empty() && host.problems[0].find("flag 901 isn't set") != std::string::npos, "It doesn't say what is missing.");
            if (forgets == 1 || go_on){
                failures.check(played.end == StoryEnd::STOPPED_AFTER, "It didn't get to the end. " + played.error + host.all());
            }else{
                failures.check(played.error.find("flag 901 isn't set") != std::string::npos, "The error doesn't say what is missing: " + played.error);
                failures.check(played.error.find("save at (3, 5) of LAST_ROOM") != std::string::npos, "The error doesn't say what to do: " + played.error);
            }
        }
    }
    return failures.result();
}

UnitTestResult test_start(){
    Failures failures;
    Faults strong;
    strong.strong = true;
    for (const char* const last : {"01", "02", "03", "04"}){
        failures.at("after checkpoint " + std::string(last));
        SmallGame game(strong);
        Host first;
        StorySettings settings = from_the_start();
        settings.stop_after = last;
        const Played before = play(game, first, settings);
        failures.check(before.end == StoryEnd::STOPPED_AFTER, "It should stop there. " + before.error + first.all());

        const StoryFile story = read_story(STORY_TEXT, CHIMCHAR);
        const StoryPosition position = find_position(GameMemory(game), story, StorySettings());
        failures.check(position.done == (size_t)story.index_of(last) + 1 && position.at_its_end, "It is at another place: " + position.text);

        //  Once from the field, and once from a DS that was just turned on.
        for (bool is_off : {false, true}){
            SmallGame again(strong);
            again.now = game.now;
            again.cartridge = game.cartridge;
            if (is_off){
                again.reset();
            }
            Host host;
            const Played played = play(again, host, StorySettings());
            failures.check(played.end == StoryEnd::HALL_OF_FAME, "It didn't get to the end. " + played.error + host.all());
            failures.check(host.has_line("This game is after checkpoint " + std::string(last)), "It doesn't say where it is." + host.all());
        }
    }

    //  After the first checkpoint, but the player is somewhere else.
    SmallGame game(strong);
    Host first;
    StorySettings settings = from_the_start();
    settings.stop_after = "01";
    play(game, first, settings);
    const Everything done = game.now;
    const auto stand_at = [&](uint16_t map, int x, int z){
        game.now = done;
        game.now.player.place = Place{map, x, z};
        game.enter(map);
        game.show();
    };
    for (const Place& place : {Place{TOWN, 3, 5}, Place{TOWN, 22, 9}, Place{CENTER, 4, 4}, Place{ROAD, 33, 5}}){
        failures.at("the player is at (" + std::to_string(place.x) + ", " + std::to_string(place.z) + ") of map " + std::to_string(place.map));
        stand_at(place.map, place.x, place.z);
        Host host;
        const Played played = play(game, host, StorySettings());
        failures.check(played.end == StoryEnd::HALL_OF_FAME, "It didn't get to the end. " + played.error + host.all());
        failures.check(host.has_line("Walks to TOWN at (15, 4)"), "It didn't walk." + host.all());
    }
    {
        failures.at("the player is where no way is known");
        stand_at(LAST_ROOM, 3, 2);
        Host host;
        const Played played = play(game, host, StorySettings());
        failures.check(played.error.find("Walk to TOWN at (15, 4)") != std::string::npos, "It should say where to walk: " + played.error + host.all());
    }
    {
        failures.at("the story is in the middle of a checkpoint");
        stand_at(ROAD, 39, 4);
        game.now.beaten = {RIVAL};
        game.now.vars[STORY] = 7;
        game.show();
        Host host;
        const Played played = play(game, host, StorySettings());
        failures.check(
            played.error.find("Checkpoint 03 (Catch and train) comes closest, but variable 16640 is 7 instead of 2.") != std::string::npos,
            "It should say what is different: " + played.error
        );
    }
    {
        failures.at("another starter");
        game.now = done;
        game.show();
        Host host;
        StorySettings other;
        other.starter = 387;
        const Played played = play(game, host, other);
        failures.check(played.error.find("Choose the right starter") != std::string::npos, "It should see that: " + played.error);
    }
    {
        failures.at("no save");
        game.now = done;
        game.cartridge.reset();
        game.reset();
        Host host;
        const Played played = play(game, host, StorySettings());
        failures.check(played.error.find("There is no saved game") != std::string::npos, "It should see that: " + played.error);
    }
    {
        failures.at("no such checkpoint");
        SmallGame fresh;
        Host host;
        StorySettings wrong;
        wrong.start_at = "99";
        failures.check(play(fresh, host, wrong).error.find("no checkpoint 99") != std::string::npos, "It should see that.");
    }
    return failures.result();
}

//  Checkpoint 02 only shops here: nothing but the bag tells whether it is done.
UnitTestResult test_shopping_only(){
    Failures failures;
    Faults strong;
    strong.strong = true;
    SmallGame game(strong);
    Host first;
    StorySettings settings = from_the_start();
    settings.stop_after = "01";
    play(game, first, settings);

    StoryFile story = read_story(STORY_TEXT, CHIMCHAR);
    StoryCheckpoint shopping = story.checkpoints[0];
    shopping.id = "01b";
    shopping.start = shopping.end;
    shopping.change = StoryState();
    StoryStep step;
    step.kind = StepKind::BUY;
    step.from = step.to = shopping.end;
    step.list = {StoryPurchase{ItemStack{POTION, 10}, 300}};
    shopping.steps = {step};
    story.checkpoints.insert(story.checkpoints.begin() + 1, shopping);

    const auto is_after = [&](uint16_t potions, uint32_t money, size_t done){
        failures.at(std::to_string(potions) + " Potions and " + std::to_string(money) + " of money");
        game.now.bag[Pocket::MEDICINE] = {{POTION, potions}};
        game.now.player.money = money;
        game.show();
        const StoryPosition position = find_position(GameMemory(game), story, StorySettings());
        failures.check(position.done == done && position.at_its_end, "It is at another place: " + position.text);
    };
    is_after(2, 3000, 1);
    is_after(10, 3000, 2);
    is_after(5, 3000, 2);           //  some were used
    is_after(2, 299, 2);            //  no money for more
    return failures.result();
}

//  A floor with holes that can't be seen, as in the Gym of Ecruteak City: only
//  the tiles of the story are safe.
UnitTestResult test_holes(){
    Failures failures;
    Faults strong;
    strong.strong = true;
    SmallGame game(strong);
    Host first;
    StorySettings settings = from_the_start();
    settings.stop_after = "01";
    play(game, first, settings);

    const StoryFile story = read_story(STORY_TEXT, CHIMCHAR);
    std::set<std::pair<int, int>> safe;
    for (const StoryCheckpoint& checkpoint : story.checkpoints){
        for (const StoryStep& step : checkpoint.steps){
            for (const Leg& leg : legs_of(step.path, step.from)){
                if (leg.from.map == TOWN){
                    safe.emplace(leg.from.x, leg.from.z);
                }
            }
        }
    }
    int falls = 0;
    game.on_step = [&](SmallGame& where){
        const Place place = where.now.player.place;
        if (place.map != TOWN || place.x < 9 || place.x > 13 || safe.contains({place.x, place.z})){
            return false;
        }
        falls++;
        where.run(9, {SmallGame::pause(20), SmallGame::call([](SmallGame& it){ it.now.player.place = Place{TOWN, 7, 6}; }), SmallGame::pause(20)});
        return true;
    };
    game.now.player.place = Place{TOWN, 12, 6};
    game.enter(TOWN);
    game.show();
    Host host;
    const Played played = play(game, host, StorySettings());
    failures.check(played.end == StoryEnd::HALL_OF_FAME, "It didn't get to the end. " + played.error + host.all());
    failures.check(falls > 0 && falls < 4, "He fell " + std::to_string(falls) + " times." + host.all());
    return failures.result();
}

UnitTestResult test_in_the_way(){
    Failures failures;
    Faults faults;
    faults.strong = true;
    {
        failures.at("one who can be walked around");
        faults.in_the_way = true;
        SmallGame game(faults);
        Host host;
        StorySettings settings = from_the_start();
        settings.stop_after = "03";
        const Played played = play(game, host, settings);
        failures.check(played.end == StoryEnd::STOPPED_AFTER, "It didn't get past. " + played.error + host.all());
        failures.check(game.bothered == 0, "It talked to somebody for nothing.");
        failures.check(host.problems.empty(), "It needed more than one try." + host.all());
    }
    {
        failures.at("nobody gets through");
        faults.closed = true;
        SmallGame game(faults);
        Host host;
        StorySettings settings = from_the_start();
        settings.tries = 2;
        const Played played = play(game, host, settings);
        failures.check(played.error.find("Somebody stands in the way at (41, 4) and doesn't go.") != std::string::npos, "It should say who stands there: " + played.error);
        failures.check(host.problems.size() == 2, "It should try twice.");
    }
    return failures.result();
}

UnitTestResult test_stop(){
    Failures failures;
    for (uint64_t picture = 1; picture < 12000; picture += 997){
        failures.at("stopped after " + std::to_string(picture) + " pictures");
        Faults faults;
        faults.stop_at = picture;
        SmallGame game(faults);
        Host host;
        bool stopped = false;
        try{
            play(game, host, from_the_start());
        }catch (const Stopped&){
            stopped = true;
        }
        failures.check(stopped && game.frames() == picture, "What frame() throws should go through.");
        failures.check(host.problems.empty(), "That isn't a failure.");
    }
    return failures.result();
}

UnitTestResult test_shiny(){
    Failures failures;
    for (ShinyPolicy policy : {ShinyPolicy::CATCH, ShinyPolicy::STOP, ShinyPolicy::LIKE_OTHERS}){
        failures.at("policy " + std::to_string((int)policy));
        Faults faults;
        faults.shiny = true;
        SmallGame game(faults);
        Host host;
        StorySettings settings = from_the_start();
        settings.stop_after = "03";
        settings.shiny = policy;
        const Played played = play(game, host, settings);
        if (policy == ShinyPolicy::STOP){
            failures.check(played.end == StoryEnd::LEFT_OPEN_SHINY, "It should be left open. " + played.error + host.all());
            failures.check(game.now.scene == Scene::BATTLE, "The battle is over.");
        }else{
            failures.check(played.end == StoryEnd::STOPPED_AFTER, "It didn't get to the end. " + played.error + host.all());
            failures.check(policy != ShinyPolicy::CATCH || game.caught > 0, "It should catch it.");
        }
    }
    return failures.result();
}


//
//  The story file
//

UnitTestResult test_story_file(){
    Failures failures;
    {
        failures.at("the story");
        const StoryFile story = read_story(STORY_TEXT, CHIMCHAR);
        failures.check(story.complete && story.starter == CHIMCHAR && story.checkpoints.size() == 5, "It isn't all there.");
        failures.check(story.map_name(TOWN) == "TOWN" && story.index_of("03") == 2 && story.index_of("3") == -1, "It doesn't find things.");

        const StoryCheckpoint& first = story.checkpoints[0];
        failures.check(first.state.flags == std::map<uint16_t, bool>{{MET, true}}, "The flags are wrong.");
        failures.check(first.state.vars == std::map<uint16_t, uint16_t>{{STORY, (uint16_t)1}}, "What belongs to the clock shouldn't count.");
        failures.check(first.end == StorySpot{TOWN, 15, 4, std::nullopt} && first.end_facing == Facing::DOWN, "The end is wrong.");
        const StoryCheckpoint& last = story.checkpoints[4];
        failures.check(last.state.beaten == std::set<uint16_t>{RIVAL, YOUNGSTER, LEADER}, "What the ones before did is part of it.");
        failures.check(last.change.beaten == std::set<uint16_t>{LEADER} && last.state.badges == 1, "What it does itself is wrong.");
        failures.check(last.state.vars.at(STORY) == 3, "The newest value counts.");

        const StoryPath& scene = story.checkpoints[1].steps[0].path;
        failures.check(
            scene[5].kind == PathKind::BATTLE && scene[5].battle.hard && !scene[5].battle.seen_by && scene[5].battle.trainers == std::vector<uint16_t>{RIVAL},
            "The rival of this starter is another one."
        );
        failures.check(
            read_story(STORY_TEXT, 387).checkpoints[1].steps[0].path[5].battle.trainers == std::vector<uint16_t>{999},
            "The other starters keep what is there for all."
        );
        const StoryStep& talk = first.steps[0];
        failures.check(
            talk.path[1].kind == PathKind::PRESS_A && talk.path[1].object == 1 && talk.path[1].script == 1 && talk.path[1].direction == Facing::RIGHT,
            "The press of A is wrong."
        );
        failures.check(talk.path[3].question == StoryQuestion{200, 5, true, 0, 0}, "The question is wrong.");
        failures.check(talk.path[5].item.item == POKE_BALL && talk.path[5].item.count == 8, "The thing is wrong.");
        const StoryStep& train = story.checkpoints[2].steps[2];
        failures.check(train.kind == StepKind::TRAIN && train.level == 9 && train.grass.size() == 2 && !train.heal.empty() && !train.back.empty(), "The training is wrong.");
        failures.check(story.checkpoints[3].steps[0].beat.size() == 1 && story.checkpoints[3].steps[0].beat[0].trainer == YOUNGSTER, "Who must be beaten is wrong.");
        failures.check(last.steps[0].doors.size() == 2 && last.steps[0].doors[1].door == 1, "The doors are wrong.");
    }
    {
        //  How a slide ends is told, or there are two ways to go on.
        failures.at("slides");
        const std::string walk = R"x({"walk":"S3"},{"warp":0,"at":[10,5,7],"enter":"S"},{"map":[1,15,4]}]}]},)x";
        const auto steps_with = [&](const std::string& way){
            const std::string rest = R"x(,{"warp":0,"at":[10,5,7],"enter":"S"},{"map":[1,15,4]}]}]},)x";
            return read_story(replaced(STORY_TEXT, walk, way + rest), CHIMCHAR).checkpoints[0].steps[3].path;
        };
        failures.check(steps_with(R"x({"slide":"S3"})x")[0].kind == PathKind::SLIDE, "It should be read.");
        failures.check(steps_with(R"x({"slide":"S5"})x")[0].runs[0].tiles == 5, "He comes back a tile on a slope.");
        const StoryPath told = steps_with(R"x({"slide":"S4","to":[10,5,6]},{"walk":"S1"})x");
        failures.check(told[0].told && told[0].spot.z == 6, "The end of the slide is there.");
        const std::vector<Leg> legs = legs_of(told, StorySpot{CENTER, 5, 4, std::nullopt});
        failures.check(legs.size() == 3 && legs[0].to.z == 6 && legs[1].to.z == 7 && !legs[0].gate, "The way goes on from there.");
    }

    const auto error_of = [](const std::string& text, uint16_t starter){
        try{
            read_story(text, starter);
        }catch (const std::runtime_error& error){
            return std::string(error.what());
        }
        return std::string("nothing");
    };
    struct Wrong{
        const char* what;
        const char* with;
        const char* says;
    };
    for (const Wrong& wrong : std::vector<Wrong>{
        {"aiplaysall-ds-story/1", "aiplaysall-ds-story/2", "it isn't a story of a DS game that this version knows"},
        {R"x("walk":"E1 N1")x", R"x("walk":"E1 N")x", R"x("E1 N" is no walk (checkpoint 01, step 1))x"},
        {R"x("walk":"E1 N1")x", R"x("walk":"E1 Q1")x", R"x("Q" is no direction (checkpoint 01, step 1))x"},
        {R"x("walk":"E1 N1")x", R"x("walk":"E2 N1")x", "(checkpoint 01, step 1)"},
        {R"x({"walk":"E10"})x", R"x({"walk":"E9"})x", "and not at its warp"},
        {R"x("from":[1,15,4,"S"],"to":[2,39,4,"E"])x", R"x("from":[1,15,5,"S"],"to":[2,39,4,"E"])x", "(checkpoint 02, step 1)"},
        {R"x("id":"02")x", R"x("id":"01")x", "there are two of it (checkpoint 01)"},
        {R"x("start":[1,15,4,"S"])x", R"x("start":[1,15,3,"S"])x", "and the one before ends at"},
        {R"x({"trigger":7,"at":[2,38,4]})x", R"x({"bounce":7})x", "It is made for a newer version (checkpoint 02, step 1)"},
        {R"x("kind":"catch")x", R"x("kind":"juggle")x", "a step of the kind \"juggle\""},
        {R"x("level":9)x", R"x("level":0)x", "a training to level 0 (checkpoint 03, step 3)"},
        {R"x("trainers":[301])x", R"x("trainers":[])x", "a battle against nobody (checkpoint 04, step 1)"},
        {R"x("jump":"S2")x", R"x("jump":"S1 S1")x", "a jump is one press"},
        {R"x("question":[200,5])x", R"x("question":[200])x", "a question is a file and a text"},
        {R"x("script":3,)x", R"x("script":70000,)x", "\"script\" is 70000, which can't be (checkpoint 05, step 2)"},
        {R"x("script":3,)x", "", "\"script\" is missing (checkpoint 05, step 2)"},
    }){
        failures.at(std::string("with ") + wrong.with);
        const std::string error = error_of(replaced(STORY_TEXT, wrong.what, wrong.with), CHIMCHAR);
        failures.check(error.find("The story file can't be used: ") == 0 && error.find(wrong.says) != std::string::npos, "It says: " + error);
    }
    failures.at("damaged");
    const std::string whole = STORY_TEXT;
    failures.check(error_of(whole.substr(0, whole.size() / 2), CHIMCHAR).find("damaged or not complete") != std::string::npos, "It should see that.");
    failures.check(error_of("", CHIMCHAR).find("damaged or not complete") != std::string::npos, "It should see that there is nothing.");
    failures.check(error_of(whole, 393).find("it has no story for Pokemon 393") != std::string::npos, "There is no story for Piplup.");
    return failures.result();
}


//
//  Ways over a map
//

UnitTestResult test_legs(){
    Failures failures;
    const StoryFile story = read_story(STORY_TEXT, CHIMCHAR);
    const auto legs = [&](size_t checkpoint, size_t step){
        const StoryStep& which = story.checkpoints[checkpoint].steps[step];
        return legs_of(which.path, which.from);
    };
    {
        failures.at("a scene on the way");
        const std::vector<Leg> way = legs(1, 0);
        failures.check(way.size() == 23, "Each tile is a leg.");
        failures.check(way[16].to == StorySpot{ROAD, 32, 4, std::nullopt} && way[16].quiet && !way[16].gate, "The border between two maps is nothing to wait for.");
        failures.check(way[22].to.x == 38 && way[22].after.x == 39 && way[22].must && way[22].gate && way[22].moves_on(), "The scene takes him along.");
    }
    {
        failures.at("a trainer who sees him");
        const std::vector<Leg> way = legs(3, 0);
        const size_t last = way.size() - 1;
        failures.check(way[last].events.size() == 2 && way[last].quiet && !way[last].must, "He may have come before.");
        const auto jump = std::find_if(way.begin(), way.end(), [](const Leg& leg){ return leg.kind == Leg::Kind::JUMP; });
        failures.check(jump != way.end() && jump->to.z == jump->from.z + 2, "The jump is one press over two tiles.");
    }
    {
        failures.at("doors");
        const std::vector<Leg> way = legs(0, 1);
        failures.check(way.size() == 11 && way[10].kind == Leg::Kind::WARP && way[10].direction == Facing::UP, "The door is a press of its own.");
        failures.check(way[10].from.map == TOWN && way[10].after == StorySpot{CENTER, 5, 7, std::nullopt} && way[10].gate, "It leads inside.");
        const std::vector<Leg> stairs = legs(3, 1);
        failures.check(stairs.back().kind == Leg::Kind::STEP && stairs.back().after.map == HALL && stairs.back().must, "Stairs take him with the last step.");
    }
    return failures.result();
}


//  A room, and what lies and stands in it.
//  . floor  # wall  w grass  v > ledges to the south and the east  ~ water
//  i ice  u d ice that goes up and down to the south  s stairs  ^ 20 higher  - 12 higher
class Room{
public:
    explicit Room(std::vector<std::string> rows)
        : m_rows(std::move(rows))
    {
        MapGrid grid;
        grid.id = 1;
        grid.width = 1;
        grid.height = 1;
        grid.maps = {1};
        m_memory.set_map(
            grid, 1, 1,
            [this](int x, int z){ return tile(letter_at(m_rows, x, z)); },
            [this](int x, int z){
                const char letter = letter_at(m_rows, x, z);
                return letter == '^' ? 20. : letter == '-' ? 12. : 0.;
            },
            [this](int x, int z){
                const char letter = letter_at(m_rows, x, z);
                return letter == 'u' ? 8. : letter == 'd' ? -8. : 0.;
            }
        );
        PlayerState player;
        player.place = Place{1, 1, 1};
        player.on_map = true;
        m_memory.set_player(player);
        FieldState field;
        field.loaded = true;
        m_memory.show_field(field);
        m_memory.set_objects({});
        search.from = Place{1, 1, 1};
    }

    void add(int x, int z, uint16_t trainer = 0, int sight = 0, uint32_t graphics = 9){
        MapObject person;
        person.id = (uint32_t)m_people.size() + 1;
        person.map = 1;
        person.graphics = graphics;
        person.x = x;
        person.z = z;
        person.trainer = trainer;
        person.script = trainer != 0 ? 2999u + trainer : 1u;
        person.trainer_type = trainer != 0 ? 1 : 0;
        person.sight = sight;
        m_people.emplace_back(person);
        m_memory.set_objects(m_people);
    }

    //  "E2 S1", with j for a jump and s for a slide. "-": there is no way.
    std::string way(int x, int z, bool towards = false){
        search.goals = {WayGoal{x, z, 0, 0}};
        const GameMemory memory(m_memory.ram());
        const std::optional<Way> found = towards ? find_way_towards(memory, search) : find_way(memory, search);
        if (!found){
            return "-";
        }
        std::string ret;
        for (size_t c = 0; c < found->legs.size();){
            const Leg& leg = found->legs[c];
            size_t end = c + 1;
            while (leg.kind == Leg::Kind::STEP && end < found->legs.size() && found->legs[end].kind == leg.kind && found->legs[end].direction == leg.direction){
                end++;
            }
            ret += ret.empty() ? "" : " ";
            ret += leg.kind == Leg::Kind::JUMP ? "j" : leg.kind == Leg::Kind::SLIDE ? "s" : "";
            ret += leg.direction == Facing::UP ? "N" : leg.direction == Facing::DOWN ? "S" : leg.direction == Facing::LEFT ? "W" : "E";
            ret += std::to_string(std::max(1, std::abs(leg.to.x - leg.from.x) + std::abs(leg.to.z - leg.from.z)) * (int)(end - c));
            c = end;
        }
        return ret;
    }

    WaySearch search;

private:
    static Tile tile(char letter){
        switch (letter){
        case '#':   return Tile{true, 0};
        case 'w':   return Tile{false, 0x02};
        case 'v':   return Tile{true, 0x3B};
        case '>':   return Tile{true, 0x38};
        case '~':   return Tile{false, 0x10};
        case 'i':
        case 'u':
        case 'd':   return Tile{false, 0x20};
        case 's':   return Tile{false, 0x67};
        default:    return Tile{false, 0};
        }
    }

    std::vector<std::string> m_rows;
    PretendMemory m_memory;
    std::vector<MapObject> m_people;
};

UnitTestResult test_find_way(){
    Failures failures;
    const auto is = [&](const std::string& way, const std::string& should){
        failures.check(way == should, "The way is " + way + " and not " + should + ".");
    };
    {
        failures.at("walls and grass");
        Room room({
            "########",
            "#.www..#",
            "#.###..#",
            "#......#",
            "########",
        });
        is(room.way(1, 1), "");
        is(room.way(1, 3), "S2");
        is(room.way(5, 1), "S2 E4 N2");             //  around the grass
        is(room.way(3, 1), "E2");
        is(room.way(3, 2), "-");
        is(room.way(3, 2, true), "S2 E2");
        room.search.avoid = {{1, 3}};
        is(room.way(5, 1), "E4");
        room.search.avoid.clear();
        room.search.known = {{2, 1}, {3, 1}, {4, 1}, {5, 1}};
        is(room.way(5, 1), "E4");                   //  rather the grass than a floor that may have holes
        room.search.known.clear();
        room.search.avoid = {{1, 3}};
        room.search.no_use = {{1, 1, Facing::RIGHT}};
        is(room.way(5, 1), "-");
        is(room.way(1, 3), "S2");                   //  the goal itself is no scene to avoid
    }
    {
        failures.at("ledges");
        Room room({
            "########",
            "#...>..#",
            "#vv###.#",
            "#......#",
            "########",
        });
        is(room.way(1, 3), "jS2");
        is(room.way(5, 1), "E2 jE2");
        room.search.from = Place{1, 1, 3};
        is(room.way(1, 1), "-");
        is(room.way(6, 1), "E5 N2");
    }
    {
        failures.at("water");
        Room room({
            "######",
            "#.~..#",
            "#.#..#",
            "######",
        });
        is(room.way(3, 1), "-");
        room.search.from = Place{1, 2, 1};
        room.search.surfing = true;
        is(room.way(3, 1), "E1");
    }
    {
        failures.at("heights");
        Room room({
            "######",
            "#.^..#",
            "#.-..#",
            "######",
        });
        is(room.way(3, 1), "S1 E2 N1");
    }
    {
        failures.at("people");
        Room room({
            "#######",
            "#.....#",
            "#.....#",
            "#.#####",
            "#.....#",
            "#######",
        });
        room.add(3, 1);
        room.add(1, 3);
        is(room.way(1, 4), "-");
        is(room.way(1, 4, true), "S1");
        room.search.from = Place{1, 2, 1};
        is(room.way(4, 1), "S1 E2 N1");
        room.search.through_people = true;
        is(room.way(4, 1), "E2");
        room.search.from = Place{1, 1, 1};
        is(room.way(1, 4), "S3");
    }
    {
        failures.at("trainers");
        Room room({
            "########",
            "#......#",
            "#......#",
            "#......#",
            "#......#",
            "########",
        });
        room.add(3, 3, 55, 1);
        room.search.from = Place{1, 2, 2};
        is(room.way(4, 2), "N1 E2 S1");             //  out of his sight
        room.search.beaten = [](uint16_t trainer){ return trainer == 55; };
        is(room.way(4, 2), "E2");
    }
    {
        failures.at("ice");
        Room room({
            "########",
            "#.iiii.#",
            "##iiii##",
            "##iiii.#",
            "########",
        });
        is(room.way(6, 1), "sE5");
        is(room.way(6, 3), "-");                    //  he can't stop on the way
        room.add(5, 1);
        is(room.way(6, 3), "sE3 sS2 sE2");
    }
    {
        //  Too slow for the slope he comes back a tile, and from there the same again.
        failures.at("ice that goes up");
        Room room({
            "###",
            "#.#",
            "#i#",
            "#i#",
            "#u#",
            "#.#",
            "###",
        });
        is(room.way(1, 5), "-");
        is(room.way(1, 3), "sS2");
    }
    {
        failures.at("ice that goes up and down");
        Room room({
            "######",
            "#....#",
            "#idid#",
            "#iudd#",
            "#uiui#",
            "#....#",
            "######",
        });
        is(room.way(2, 5), "E1 sS4");               //  down first, and then up
        is(room.way(3, 5), "E2 sS4");
        room.search.avoid = {{2, 1}, {2, 5}, {4, 5}};
        room.search.from = Place{1, 3, 1};
        is(room.way(3, 5), "sS4");
        room.search.from = Place{1, 4, 1};
        room.search.avoid = {{3, 1}};
        room.add(4, 4, 0, 0, 0x76);
        is(room.way(4, 5), "sS4");                  //  fast enough for a snowball
    }
    {
        failures.at("stairs");
        Room room({
            "#######",
            "#.s...#",
            "#.....#",
            "#######",
        });
        is(room.way(3, 1), "S1 E2 N1");
        is(room.way(2, 1), "E1");
    }
    return failures.result();
}


//
//  More that may come between
//

UnitTestResult test_surprises(){
    Failures failures;
    {
        failures.at("the rival may win");
        Faults faults;
        faults.rival_level = 60;
        faults.rival_may_win = true;
        SmallGame game(faults);
        Host host;
        StorySettings settings = from_the_start();
        settings.stop_after = "02";
        const std::string text = replaced(STORY_TEXT, R"x("beaten":[300])x", R"x("perhaps":[300])x");
        const Played played = play(game, host, settings, text);
        failures.check(played.end == StoryEnd::STOPPED_AFTER, "It didn't get to the end. " + played.error + host.all());
        failures.check(game.losses == 1 && host.problems.empty(), "The story goes on after this battle." + host.all());
        failures.check(host.has_line("The story goes on all the same."), "It should say so." + host.all());
    }
    {
        //  For the story file he sees the player for sure, and then he looks away.
        failures.at("a trainer who looks away");
        Faults faults;
        faults.strong = true;
        faults.youngster_looks_away = true;
        SmallGame game(faults);
        Host host;
        StorySettings settings = from_the_start();
        settings.stop_after = "04";
        std::string text = replaced(STORY_TEXT, R"x("beat":[{"object":4,"trainer":301}],)x", "");
        text = replaced(text, R"x("seen_by":true,"perhaps":true)x", R"x("seen_by":true)x");
        const Played played = play(game, host, settings, text);
        failures.check(played.end == StoryEnd::STOPPED_AFTER, "It didn't get to the end. " + played.error + host.all());
        failures.check(game.now.beaten.contains(YOUNGSTER) && host.problems.empty(), "It should have gone up to him." + host.all());
    }
    {
        failures.at("Potions in the field");
        SmallGame game;
        game.now.party[0].hp = 3;
        game.show();
        Host host;
        StorySettings settings = from_the_start();
        settings.stop_after = "01";
        const std::string text = replaced(
            STORY_TEXT, R"x( {"kind":"talk","text":"talk to the old man")x",
            R"x( {"kind":"mend","text":"mend","from":[1,4,5,"S"],"to":[1,4,5,"S"]},
 {"kind":"talk","text":"talk to the old man")x"
        );
        const Played played = play(game, host, settings, text);
        failures.check(played.end == StoryEnd::STOPPED_AFTER, "It didn't get to the end. " + played.error + host.all());
        failures.check(game.potions == 1, "It used " + std::to_string(game.potions) + " Potions." + host.all());
    }
    {
        //  A poisoned Pokemon or an egg, at the very press that should begin a battle.
        failures.at("another text instead of the leader's");
        Faults faults;
        faults.strong = true;
        faults.other_text = true;
        SmallGame game(faults);
        Host host;
        const Played played = play(game, host, from_the_start());
        failures.check(played.end == StoryEnd::HALL_OF_FAME, "It didn't get to the end. " + played.error + host.all());
        failures.check(!game.faults.other_text && host.problems.empty(), "It should press again." + host.all());
    }
    return failures.result();
}


class StoryTest : public UnitTest{
public:
    using Run = UnitTestResult (*)();

    StoryTest(const std::string& name, Run what)
        : UnitTest("AIPlaysAll::DsStory::Runner - " + name)
        , m_run(what)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{ return m_run(); }

private:
    Run m_run;
};


}


void add_tests_DsStoryRunner(UnitTestDatabase& database){
    database.add<StoryTest>("The story file", test_story_file);
    database.add<StoryTest>("Legs of a way", test_legs);
    database.add<StoryTest>("Ways over a map", test_find_way);
    database.add<StoryTest>("The whole story", test_whole_story);
    database.add<StoryTest>("Lost battles", test_lost_battles);
    database.add<StoryTest>("Another state than it should be", test_wrong_state);
    database.add<StoryTest>("Where the story goes on", test_start);
    database.add<StoryTest>("A checkpoint that only shops", test_shopping_only);
    database.add<StoryTest>("Holes that can't be seen", test_holes);
    database.add<StoryTest>("Somebody in the way", test_in_the_way);
    database.add<StoryTest>("Surprises", test_surprises);
    database.add<StoryTest>("A player who stops it", test_stop);
    database.add<StoryTest>("Shiny Pokemon", test_shiny);
}


}
}
}
