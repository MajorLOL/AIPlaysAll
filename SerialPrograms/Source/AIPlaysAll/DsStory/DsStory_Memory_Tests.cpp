/*  AIPlaysAll Auto Story of the DS games: tests of what is read from the memory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  With a made-up memory (DsStory_PretendMemory), so without a game: what is
 *  written there must be read back, a wrong cartridge must be told in words, and
 *  a memory full of rubbish must never bring the program down.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <functional>
#include <iterator>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "DsStory_Memory.h"
#include "DsStory_Memory_Layout.h"
#include "DsStory_PretendMemory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{

namespace{


class Failures{
public:
    void check(bool ok, const std::string& what){
        if (!ok){
            m_text += what + "\n";
        }
    }
    UnitTestResult result() const{
        if (m_text.empty()){
            return true;
        }
        return m_text;
    }

private:
    std::string m_text;
};

GameMemory reader(const PretendMemory& memory){
    return GameMemory(memory.ram(), memory.bytes());
}



//
//  Things to write
//

Pokemon pokemon_of(uint16_t species, uint8_t level, uint32_t personality){
    Pokemon pokemon;
    pokemon.personality = personality;
    pokemon.trainer_id = 0x12345678;
    pokemon.species = species;
    pokemon.form = (uint8_t)(personality % 4);
    pokemon.item = (uint16_t)(personality % 400);
    pokemon.experience = (uint32_t)level * level * level;
    pokemon.friendship = 70;
    pokemon.ability = 65;
    for (uint32_t c = 0; c < 4; c++){
        pokemon.moves[c] = MoveSlot{(uint16_t)(33 + c * 10), (uint8_t)(10 + c), (uint8_t)(c % 4)};
    }
    for (uint32_t c = 0; c < 6; c++){
        pokemon.ivs[c] = (uint8_t)((personality >> c) & 31);
    }
    pokemon.gender = (uint8_t)(personality % 3);
    pokemon.nickname = "Mon " + std::to_string(level);
    pokemon.level = level;
    pokemon.hp = (uint16_t)(level * 2);
    pokemon.max_hp = (uint16_t)(level * 3);
    pokemon.status = 1u << (3 + personality % 5);
    pokemon.stats = {11, 12, 13, 14, 15};
    return pokemon;
}
std::vector<Pokemon> party_of(uint32_t count, uint32_t seed){
    std::vector<Pokemon> party;
    for (uint32_t c = 0; c < count; c++){
        //  So that all the 24 orders of the parts come by.
        party.emplace_back(pokemon_of((uint16_t)(387 + c), (uint8_t)(5 + c), (seed + c) * 0x2000 + c * 7));
    }
    return party;
}

PlayerState some_player(){
    PlayerState player;
    player.on_map = true;
    player.place = Place{411, 116, 886};
    player.height = 24.5;
    player.facing = Facing::LEFT;
    player.avatar = Avatar::CYCLING;
    player.tile = 0x69;
    player.name = "Robin";
    player.gender = 1;
    player.trainer_id = 0xCAFE1234;
    player.money = 3000;
    player.coins = 50;
    player.badges = 0x07;
    player.hours = 12;
    player.minutes = 34;
    player.seconds = 56;
    player.options = GameOptions{2, 1, 1, 1, 2, 19};
    player.running_shoes = true;
    player.fast_gear = true;
    player.poketch = true;
    player.national_dex = true;
    player.has_bag = true;
    player.starter = 393;
    player.heal_spot = Place{420, 8, 6};
    player.safari_steps = 500;
    player.safari_balls = 30;
    return player;
}

MapGrid some_grid(){
    MapGrid grid;
    grid.id = 3;
    grid.width = 30;
    grid.height = 30;
    for (uint32_t c = 0; c < 900; c++){
        grid.maps.emplace_back((uint16_t)(c == 27 * 30 + 3 ? 411 : 1000 + c));
    }
    return grid;
}
Tile some_tile(int x, int z){
    return Tile{(x + z) % 3 == 0, (uint8_t)(x * 7 + z)};
}
double some_height(int x, int z){
    return (x / 5) * 16. + (z % 2) * 8.;
}

MenuState some_menu(std::vector<int32_t> values, int cursor){
    MenuState menu;
    menu.values = std::move(values);
    menu.visible = (int)menu.values.size();
    menu.cursor = cursor;
    menu.wraps = true;
    menu.cancel_with_b = true;
    menu.accepts_input = true;
    return menu;
}
MenuState some_list(int count, int visible, int scroll, int cursor){
    MenuState menu;
    menu.list = true;
    for (int c = 0; c < count; c++){
        menu.values.emplace_back(c * 3);
    }
    menu.visible = visible;
    menu.scroll = scroll;
    menu.cursor = cursor;
    menu.pager = 1;
    menu.cancel_with_b = true;
    menu.accepts_input = true;
    return menu;
}

Battler some_battler(uint8_t id){
    Battler battler;
    battler.id = id;
    battler.party_slot = (uint8_t)(id / 2);
    battler.species = (uint16_t)(400 + id);
    battler.form = 1;
    battler.gender = 1;
    battler.shiny = id == 1;
    battler.level = (uint8_t)(20 + id);
    battler.hp = 40;
    battler.max_hp = 55;
    battler.status = 1u << 6;
    battler.stats = {30, 31, 32, 33, 34};
    battler.stages = {1, -1, 6, -6, 0, 2, -3};
    battler.types = {10, 2};
    battler.ability = 66;
    battler.item = 155;
    for (uint32_t c = 0; c < 4; c++){
        battler.moves[c] = BattleMove{(uint16_t)(50 + c), (uint8_t)(c * 5), 1, c != 0};
    }
    battler.last_move = 51;
    return battler;
}
BattleState some_battle(){
    BattleState battle;
    battle.phase = BattlePhase::RUNNING;
    battle.kind = BattleKind::TRAINER;
    battle.doubles = true;
    battle.cannot_run = true;
    battle.trainers = {0, 77, 0, 78};
    battle.turn = 4;
    for (uint8_t c = 0; c < 4; c++){
        battle.battlers.emplace_back(some_battler(c));
    }
    battle.parties[0] = party_of(3, 5);
    battle.parties[1] = party_of(6, 9);
    battle.parties[2] = battle.parties[0];
    battle.parties[3] = battle.parties[1];
    battle.weather = Weather::SANDSTORM;
    battle.weather_turns = 3;
    battle.trick_room = true;
    battle.sides[0].reflect = true;
    battle.sides[0].tailwind = true;
    battle.sides[1].spikes = 3;
    battle.sides[1].toxic_spikes = 2;
    battle.sides[1].stealth_rock = true;
    battle.type_bits = 0x03;
    return battle;
}

//  A field with everything in it.
void fill(PretendMemory& memory){
    memory.set_player(some_player());
    memory.set_party(party_of(6, 0));
    Bag bag;
    bag[Pocket::ITEMS] = {{17, 5}, {18, 99}, {79, 1}};
    bag[Pocket::BALLS] = {{4, 12}};
    bag[Pocket::KEY_ITEMS] = {{450, 1}, {431, 1}};
    bag.registered = 450;
    memory.set_bag(bag);
    memory.set_map(some_grid(), 116, 886, some_tile, some_height);
    MapObject trainer;
    trainer.id = 5;
    trainer.map = 411;
    trainer.graphics = 33;
    trainer.movement = 15;
    trainer.trainer_type = 1;
    trainer.sight = 4;
    trainer.script = 3000 + 120 - 1;
    trainer.trainer = 120;
    trainer.x = 118;
    trainer.z = 880;
    trainer.facing = Facing::RIGHT;
    MapObject hidden = trainer;
    hidden.id = 6;
    hidden.trainer_type = 0;
    hidden.sight = 0;
    hidden.script = 12;
    hidden.trainer = 0;
    hidden.flag = 390;
    hidden.hidden = true;
    hidden.moving = true;
    hidden.x = 110;
    memory.set_objects({trainer, hidden});
}
FieldState field_with(std::vector<FieldTask> tasks){
    FieldState field;
    field.loaded = true;
    field.tasks = std::move(tasks);
    return field;
}
//  Where the made-up memory keeps the first script that runs.
uint32_t script_context(const PretendMemory& memory){
    const GameMemory read(memory.ram(), memory.bytes());
    const Gen4Layout& at = *read.layout();
    const uint32_t field = read.read_u32(at.statics.field_system);
    const uint32_t task = read.read_u32(field + at.field.task);
    const uint32_t script = read.read_u32(task + at.field_task.data);
    return read.read_u32(script + at.script.contexts);
}
ScriptState some_script(){
    ScriptState script;
    script.id = 12;
    script.position = 0x345;
    script.wait = ScriptWait::MENU;
    script.message_open = true;
    script.result = 0xEEEE;
    script.last_talked = 5;
    script.target = 5;
    script.trainers = {120, 0};
    script.menu = some_menu({0, 1, 2, -2}, 2);
    return script;
}

//  Asks everything. Returns something that depends on all the answers, so that
//  none of it is left out by the compiler.
size_t ask_everything(const GameMemory& memory){
    size_t sum = memory.problem().size() + (memory.ready() ? 1 : 0);
    sum += (size_t)memory.scene().scene + memory.frame().loops;
    if (auto field = memory.field()){
        sum += field->tasks.size();
    }
    if (auto player = memory.player()){
        sum += (size_t)player->place.map + player->name.size() + (size_t)player->badge_count();
    }
    sum += memory.objects().size();
    if (auto script = memory.script()){
        sum += script->position + (script->menu ? script->menu->values.size() : 0);
    }
    for (uint32_t id = 0; id < 0x10000; id += 97){
        sum += memory.flag((uint16_t)id).value_or(false) ? 1 : 0;
        sum += memory.var((uint16_t)id).value_or((uint16_t)0);
        sum += memory.trainer_defeated((uint16_t)id).value_or(false) ? 1 : 0;
    }
    sum += memory.all_flags().size() + memory.all_vars().size();
    for (int c = -3; c < 1100; c += 13){
        const std::optional<Tile> tile = memory.tile(c, 886);
        sum += tile ? tile->behaviour : 0;
        sum += memory.height(c, 886, 0) ? 1 : 0;
        sum += memory.tile(116, c) ? 1 : 0;
        sum += memory.height(116, c, 100) ? 1 : 0;
    }
    if (auto grid = memory.grid()){
        sum += grid->maps.size() + grid->map_at(116, 886);
    }
    if (auto party = memory.party()){
        for (const Pokemon& pokemon : *party){
            sum += pokemon.species + (pokemon.shiny() ? 1u : 0u) + pokemon.nature() + (size_t)pokemon.ailment();
        }
    }
    if (auto bag = memory.bag()){
        sum += bag->count(17);
    }
    sum += (size_t)memory.boxed_pokemon().value_or(0);
    if (auto battle = memory.battle()){
        sum += battle->battlers.size() + battle->bag_items.size() + (size_t)battle->ask;
        for (uint8_t c = 0; c < 4; c++){
            sum += (size_t)battle->able_pokemon(c);
        }
    }
    sum += memory.drawn_door() ? 1 : 0;
    sum += memory.start_menu() ? 1 : 0;
    if (auto bag = memory.bag_menu()){
        sum += bag->actions.size() + bag->item;
    }
    if (auto party = memory.party_menu()){
        sum += party->actions.size();
    }
    sum += memory.summary() ? 1 : 0;
    sum += memory.options() ? 1 : 0;
    if (auto naming = memory.naming()){
        sum += naming->text.size();
    }
    sum += memory.starter() ? 1 : 0;
    sum += memory.main_menu() ? 1 : 0;
    sum += memory.rowan_intro() ? 1 : 0;
    if (auto shop = memory.shop()){
        sum += shop->items.size();
    }
    sum += memory.evolution() ? 1 : 0;
    if (auto tutor = memory.move_tutor()){
        sum += tutor->moves.size();
    }
    sum += memory.town_map() ? 1 : 0;
    return sum;
}



//
//  The tests
//

//  The same test for each game that is known.
class GameTest : public UnitTest{
public:
    GameTest(const std::string& name, const Gen4Layout& game)
        : UnitTest(&game == &gen4_layouts()[0] ? name : name + " (" + game.game_code + ")")
        , m_game(game)
    {}

protected:
    const Gen4Layout& m_game;
};


class Test_Cartridge : public UnitTest{
public:
    Test_Cartridge() : UnitTest("AIPlaysAll::DsStory::Memory - which cartridge"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        {
            const GameMemory none(nullptr, 0);
            failures.check(!none.problem().empty() && !none.ready() && none.layout() == nullptr, "No memory");
            const std::vector<uint8_t> small(1000);
            failures.check(!GameMemory(small.data(), small.size()).problem().empty(), "Too little memory");
            const std::vector<uint8_t> empty(DsConsole::RAM_BYTES);
            const GameMemory off(empty.data(), empty.size());
            failures.check(off.problem().empty() && !off.ready(), "A DS that was just turned on is no problem");
            failures.check(off.scene().scene == Scene::UNKNOWN, "A DS that was just turned on shows nothing");
        }
        for (uint8_t revision = 0; revision < 2; revision++){
            PretendMemory memory(revision);
            failures.check(reader(memory).problem().empty() && reader(memory).ready(), "Revision " + std::to_string(revision) + ": " + reader(memory).problem());
            failures.check(reader(memory).scene().scene == Scene::LOADING, "Nothing is shown yet");
        }
        for (const Gen4Layout& game : gen4_layouts()){
            PretendMemory memory(game);
            for (uint8_t revision : {game.first_revision, game.last_revision}){
                memory.set_game(game.game_code, revision);
                failures.check(
                    reader(memory).problem().empty() && reader(memory).ready() && reader(memory).layout() == &game,
                    std::string(game.name) + ", revision " + std::to_string(revision) + ": " + reader(memory).problem()
                );
            }
        }
        auto told = [&](const std::string& code, uint8_t revision, const std::string& part){
            PretendMemory memory;
            memory.set_game(code, revision);
            const std::string text = reader(memory).problem();
            failures.check(text.find(part) != std::string::npos, code + ": instead of \"" + part + "\": " + text);
            failures.check(!reader(memory).ready() && !reader(memory).party() && !reader(memory).player(), code + " is not read");
        };
        told("CPUE", 2, "revision 2");
        told("CPUD", 0, "another language");
        told("CPUE", 2, "only knows revision 0 to 1 of it");
        told("ADAE", 0, "This is revision 0 of Pokemon Diamond (US). Auto Story only knows revision 5 of it.");
        told("ADAE", 6, "revision 6");
        told("APAE", 4, "only knows revision 5 of it");
        told("APAJ", 5, "another language");
        told("BXXE", 0, "does not know this game");
        told("\x01\x02\x03\x04", 0, "????");

        //  The right cartridge with something else in the memory.
        auto broken = [&](const std::string& what, const std::string& part, const std::function<void(PretendMemory& memory, const Gen4Layout& at)>& change){
            for (const Gen4Layout& game : gen4_layouts()){
                PretendMemory memory(game);
                fill(memory);
                memory.show_field(field_with({}));
                failures.check(reader(memory).problem().empty(), what + ", before");
                change(memory, game);
                const std::string text = reader(memory).problem();
                failures.check(text.find(part) != std::string::npos, what + ": " + text);
                failures.check(!reader(memory).ready() && reader(memory).scene().scene == Scene::UNKNOWN, what + ": not read");
            }
        };
        broken("Tasks elsewhere", "running tasks", [](PretendMemory& memory, const Gen4Layout& at){
            memory.write_u32(at.statics.system + at.system.tasks, 0x02123457);
        });
        broken("Tasks of something else", "running tasks", [](PretendMemory& memory, const Gen4Layout& at){
            memory.write_u32(at.statics.system + at.system.tasks, 0x02000000);
        });
        broken("Save outside the memory", "save data", [](PretendMemory& memory, const Gen4Layout& at){
            memory.write_u32(at.statics.save, 0x023FFFF0);
        });
        broken("Another save", "save data", [](PretendMemory& memory, const Gen4Layout& at){
            const uint32_t save = reader(memory).read_u32(at.statics.save);
            memory.write_u32(save + at.save.pages + at.save.bag.id * 16 + 4, 0x700);
        });
        broken("Another application", "application", [](PretendMemory& memory, const Gen4Layout& at){
            memory.write_u32(at.statics.application + at.application.save, 0x02300000);
        });
        {
            PretendMemory memory;
            const Gen4Layout& at = *reader(memory).layout();
            memory.write_u32(at.statics.save, 0);
            failures.check(reader(memory).problem().empty() && !reader(memory).ready(), "Before the save is read there is no problem");
        }
        return failures.result();
    }
};


class Test_Player : public GameTest{
public:
    explicit Test_Player(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Memory - player, field and map", game){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        PretendMemory memory(m_game);
        fill(memory);
        const PlayerState player = some_player();

        memory.show_field(field_with({}));
        failures.check(reader(memory).player() == player, "The player on the map");
        failures.check(reader(memory).player()->badge_count() == 3, "Three badges");
        failures.check(reader(memory).scene().scene == Scene::FIELD && reader(memory).scene().running, "The field is shown");
        FieldState expected = field_with({});
        expected.player_free = true;
        failures.check(reader(memory).field() == expected, "The player is free");

        //  Each of these alone takes the control away.
        {
            PlayerState moving = player;
            moving.moving = true;
            moving.motion = Motion::MOVING;
            memory.set_player(moving);
            failures.check(reader(memory).player() == moving, "The player walks");
            failures.check(!reader(memory).field()->player_free, "Not free while walking");
            memory.set_player(player);
        }
        {
            UiFrame frame;
            frame.fade_running = true;
            memory.set_frame(frame);
            failures.check(!reader(memory).field()->player_free, "Not free in a fade");
            memory.set_frame(UiFrame());
        }
        {
            FieldState paused = field_with({});
            paused.paused = true;
            memory.show_field(paused);
            failures.check(reader(memory).field() == paused, "Not free when paused");
        }
        {
            FieldState loading = field_with({FieldTask::MAP_CHANGE});
            loading.loaded = false;
            memory.show_field(loading);
            const std::optional<FieldState> read = reader(memory).field();
            failures.check(read && !read->loaded && !read->player_free && read->task() == FieldTask::MAP_CHANGE, "Not free while a map is loaded");
            failures.check(!reader(memory).scene().running, "The field isn't running yet");
            failures.check(!reader(memory).player()->on_map && reader(memory).player()->place == player.place, "Where he was last");
            failures.check(!reader(memory).tile(116, 886) && !reader(memory).grid() && reader(memory).objects().empty(), "No map while it is loaded");
        }
        for (FieldTask task : {
            FieldTask::SCRIPT, FieldTask::START_MENU, FieldTask::SHOP, FieldTask::MAP_CHANGE, FieldTask::ENCOUNTER,
            FieldTask::BLACK_OUT, FieldTask::APPLICATION, FieldTask::FIELD_MOVE, FieldTask::BICYCLE, FieldTask::ESCAPE,
            FieldTask::HEALING, FieldTask::GAME_COMPLETE, FieldTask::ITEM_MESSAGE, FieldTask::OTHER,
        }){
            memory.show_field(field_with({task, FieldTask::SCRIPT}));
            const std::optional<FieldState> read = reader(memory).field();
            failures.check(
                read && !read->player_free && read->task() == task && read->tasks.size() == 2 && read->has_task(FieldTask::SCRIPT),
                std::string("Task: ") + to_string(task)
            );
        }

        //  The map.
        memory.show_field(field_with({}));
        failures.check(reader(memory).grid() == some_grid(), "The grid");
        failures.check(reader(memory).grid()->map_at(116, 886) == 411 && reader(memory).grid()->map_at(960, 0) == 0xffff, "The map of a tile");
        //  116 lies in the eastern half of the piece from 96 to 127, so the next one
        //  is loaded too; 886 in the same way in the one from 864 to 895.
        int seen = 0;
        for (int z = 840; z < 940; z++){
            for (int x = 80; x < 180; x++){
                const bool loaded = x >= 96 && x < 160 && z >= 864 && z < 928;
                const std::optional<Tile> tile = reader(memory).tile(x, z);
                if (tile.has_value() != loaded || (tile && *tile != some_tile(x, z))){
                    failures.check(false, "The tile at " + std::to_string(x) + ", " + std::to_string(z));
                }
                if (loaded && (x + z) % 7 == 0){
                    const std::optional<double> height = reader(memory).height(x, z, 0);
                    if (!height || *height != some_height(x, z)){
                        failures.check(false, "The height at " + std::to_string(x) + ", " + std::to_string(z));
                    }
                }
                seen += tile ? 1 : 0;
            }
        }
        failures.check(seen == 64 * 64, "Four pieces of 32 x 32 tiles");
        failures.check(!reader(memory).tile(-1, 0) && !reader(memory).tile(100000, 5), "Outside the world");

        //  The people.
        const std::vector<MapObject> objects = reader(memory).objects();
        failures.check(objects.size() == 3, "Three objects");
        if (objects.size() == 3){
            failures.check(objects[0].id == MapObject::PLAYER && objects[0].x == 116 && objects[0].z == 886, "The first is the player");
            failures.check(objects[1].id == 5 && objects[1].trainer == 120 && objects[1].sight == 4 && objects[1].x == 118 && objects[1].facing == Facing::RIGHT, "A trainer");
            failures.check(objects[2].hidden && objects[2].moving && objects[2].trainer == 0 && objects[2].sight == 0 && objects[2].flag == 390, "Somebody who isn't drawn");
        }

        //  A small house at the edge of its grid.
        MapGrid house;
        house.id = 40;
        house.width = 1;
        house.height = 1;
        house.maps = {414};
        memory.set_map(house, 8, 8, some_tile);
        memory.show_field(field_with({}));
        failures.check(reader(memory).tile(31, 31) == some_tile(31, 31) && !reader(memory).tile(32, 0), "A map of one piece");
        failures.check(reader(memory).height(8, 8, 50) == 0., "A flat floor");

        //  Of a slope the height in the middle of the tile, or beside it.
        memory.set_map(
            house, 8, 8, some_tile,
            [](int, int z){ return z == 9 ? 24. : z > 9 ? 32. : 16.; },
            [](int, int z){ return z == 9 ? 16. : 0.; }
        );
        failures.check(reader(memory).height(8, 9, 0) == 24., "The middle of a slope");
        failures.check(reader(memory).height(8, 9, 0, 0, 4) == 28. && reader(memory).height(8, 9, 0, 0, -4) == 20., "Higher and lower on the slope");
        failures.check(reader(memory).height(8, 9, 0, 4) == 24., "A slope to the south is level from west to east");
        failures.check(reader(memory).height(8, 10, 0, 0, -4) == 32. && reader(memory).height(8, 8, 0, 0, 4) == 16., "Level floors beside it");
        return failures.result();
    }
};


class Test_Save : public GameTest{
public:
    explicit Test_Save(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Memory - flags, party and bag", game){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        PretendMemory memory(m_game);

        //  Flags and variables, with a look at what changed.
        const std::vector<bool> flags = reader(memory).all_flags();
        const std::vector<uint16_t> vars = reader(memory).all_vars();
        failures.check(flags.size() == 2912 && vars.size() == 288, "All flags and variables");
        memory.set_flag(1, true);
        memory.set_flag(2911, true);
        memory.set_flag(0x4005, true);
        memory.set_trainer_defeated(120, true);
        memory.set_var(0x4000, 7);
        memory.set_var(0x411F, 0xffff);
        failures.check(reader(memory).flag(1) == true && reader(memory).flag(2) == false && reader(memory).flag(2911) == true, "Flags");
        failures.check(reader(memory).flag(0) == false && !reader(memory).flag(2912) && !reader(memory).flag(0x4040), "Flags that don't exist");
        failures.check(reader(memory).flag(0x4005) == true && reader(memory).flag(0x4006) == false, "Flags of this map");
        failures.check(reader(memory).trainer_defeated(120) == true && reader(memory).trainer_defeated(121) == false && !reader(memory).trainer_defeated(0), "Trainers");
        failures.check(reader(memory).var(0x4000) == 7 && reader(memory).var(0x411F) == 0xffff && !reader(memory).var(0x4120) && !reader(memory).var(5), "Variables");
        failures.check(!reader(memory).var(0x800C), "No variables of a script without a script");

        //  The dark rooms of a Gym.
        failures.check(!reader(memory).drawn_door(), "No dark room");
        memory.set_drawn_door(DrawnDoor{6, 14, 21});
        if (m_game.map_puzzle.dark_rooms == Gen4Layout::NOT_THERE){
            failures.check(!reader(memory).drawn_door(), "A game without dark rooms");
        }else{
            failures.check(reader(memory).drawn_door() == DrawnDoor{6, 14, 21}, "The right door of the dark room");
        }
        memory.set_drawn_door(std::nullopt);
        failures.check(!reader(memory).drawn_door(), "No dark room any more");
        int changed = 0;
        const std::vector<bool> now = reader(memory).all_flags();
        for (size_t c = 0; c < now.size(); c++){
            changed += now[c] != flags[c] ? 1 : 0;
        }
        failures.check(changed == 3, "Three flags of the save changed");

        failures.check(reader(memory).save_info() == SaveInfo{true, false, 0}, "The save of this game");
        memory.set_save_info(SaveInfo{true, true, 77});
        failures.check(reader(memory).save_info() == SaveInfo{true, true, 77}, "A new game over another save");
        failures.check(reader(memory).ready() && reader(memory).problem().empty(), "The rest of the save is still there");
        memory.set_save_info(SaveInfo{false, true, 0});
        failures.check(reader(memory).save_info() == SaveInfo{false, true, 0}, "A new game without a save");
        memory.set_save_info(SaveInfo{true, false, 0});

        //  All orders of the parts of a Pokemon.
        for (uint32_t seed = 0; seed < 32; seed += 6){
            const std::vector<Pokemon> party = party_of(6, seed);
            memory.set_party(party);
            failures.check(reader(memory).party() == party, "A party, " + std::to_string(seed));
        }
        memory.set_party({});
        failures.check(reader(memory).party() == std::vector<Pokemon>(), "Nobody in the party");
        Pokemon egg = pokemon_of(172, 1, 99);
        egg.egg = true;
        egg.nickname = "\xC3\x89\xE2\x99\x80 a.b";     //  a letter with an accent and the female sign
        memory.set_party({egg});
        failures.check(reader(memory).party() == std::vector<Pokemon>{egg}, "An egg");

        //  One that was put together by hand, by another program than this one.
        {
            const std::string hex =
                "e9313d7a0000d3ac05732c959ab46bbe9a08908c8071a6cdd5edf61046fb5731"
                "823f8354c5b832c0370949b3045bb76fb8d5266a075c13c7742cc1bac99f3839"
                "28b3ad664a25ebc9bfb2872e41d1fbbbc4ee596712e09afc3ab350c90200cb3b"
                "c080ec5449883868525c6fa4c1a7794f64fca96b46925b18215b3d8ffbab8f06"
                "853c869924f76843397410042d8fec744d2b9083755253f5ca2badcee41e43a3"
                "44bf7ba83a181dfd395db4bdbd606f46f489183b8fe180e96848ef27dd8e4f40"
                "0d022b9a63acc4f80709ba1734d6278887181bb9bbd1d561717733e1fc6a30e5"
                "3fa1619e1fe2d6362499cf08";
            const Gen4Layout& at = *reader(memory).layout();
            const uint32_t save = reader(memory).read_u32(at.statics.save);
            const uint32_t party = save + at.save.body + reader(memory).read_u32(save + at.save.pages + at.save.party.id * 16 + 8);
            for (uint32_t c = 0; c < 0xEC; c++){
                memory.write_u8(party + at.party.pokemon + c, (uint8_t)std::stoul(hex.substr(c * 2, 2), nullptr, 16));
            }
            const std::optional<std::vector<Pokemon>> read = reader(memory).party();
            failures.check(read && read->size() == 1, "A Pokemon put together by hand");
            if (read && read->size() == 1){
                const Pokemon& mon = (*read)[0];
                failures.check(mon.species == 387 && mon.item == 155 && mon.trainer_id == 0x5B3A1234 && mon.experience == 1059, "By hand: species");
                failures.check(mon.friendship == 72 && mon.ability == 65 && mon.nickname == "Twig", "By hand: name");
                failures.check(mon.moves[1] == MoveSlot{110, 40, 1} && mon.moves[2] == MoveSlot{71, 20, 2} && mon.moves[3] == MoveSlot{}, "By hand: moves");
                failures.check(mon.ivs == std::array<uint8_t, 6>{31, 5, 17, 9, 30, 1} && !mon.egg, "By hand: IVs");
                failures.check(mon.level == 12 && mon.hp == 21 && mon.max_hp == 36 && mon.stats == std::array<uint16_t, 5>{20, 22, 13, 15, 17}, "By hand: stats");
                failures.check(mon.ailment() == Ailment::PARALYSIS, "By hand: paralysis");
            }
            //  Opened by the game, or half written: not now.
            memory.write_u16(party + at.party.pokemon + 4, 1);
            failures.check(!reader(memory).party(), "A Pokemon that the game works on");
            memory.write_u16(party + at.party.pokemon + 4, 0);
            memory.write_u16(party + at.party.pokemon + 0x20, 0x1234);
            failures.check(!reader(memory).party(), "A Pokemon whose sum is wrong");
        }
        {
            Pokemon shiny = pokemon_of(130, 30, 0);
            shiny.personality = 0x00050002;
            shiny.trainer_id = 0x00030003;
            failures.check(shiny.shiny() && shiny.nature() == 0x00050002 % 25, "Shiny");
            shiny.personality = 0x01050002;
            failures.check(!shiny.shiny(), "Not shiny");
        }

        Bag bag;
        for (size_t pocket = 0; pocket < 8; pocket++){
            for (uint16_t c = 0; c < 10; c++){
                bag.pockets[pocket].emplace_back(ItemStack{(uint16_t)(pocket * 50 + c + 1), (uint16_t)(c + 1)});
            }
        }
        bag.registered = 450;
        memory.set_bag(bag);
        failures.check(reader(memory).bag() == bag, "The bag");
        failures.check(bag.count(53) == 3 && bag.count(900) == 0, "How many of an item");

        failures.check(reader(memory).boxed_pokemon() == 0, "Empty boxes");
        memory.set_boxed_pokemon(party_of(6, 3));
        failures.check(reader(memory).boxed_pokemon() == 6, "Six in the boxes");
        return failures.result();
    }
};


class Test_Scripts : public GameTest{
public:
    explicit Test_Scripts(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Memory - scripts, texts and menus", game){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        PretendMemory memory(m_game);
        fill(memory);

        failures.check(!reader(memory).script(), "No script yet");
        memory.show_field(field_with({FieldTask::SCRIPT}));
        ScriptState script = some_script();
        auto check = [&](const std::string& what){
            memory.set_script(script);
            std::optional<ScriptState> read = reader(memory).script();
            if (read){
                read->wait_function = script.wait_function;
            }
            failures.check(read == script, what);
        };
        check("A menu of a script");
        failures.check(reader(memory).var(0x800C) == 0xEEEE && reader(memory).var(0x800D) == 5, "The variables of a script");
        failures.check(reader(memory).script()->menu->value() == 2 && reader(memory).script()->menu->row_of(-2) == 3, "The choices of a menu");
        script.menu->accepts_input = false;
        check("A menu that was only just drawn");
        script.menu = some_menu({0, 1, 2, 3, 4, 5}, 4);
        script.menu->columns = 2;
        script.menu->visible = 3;
        script.menu->cancel_with_b = false;
        check("A menu of two columns without B");
        script.menu = some_list(20, 8, 5, 3);
        check("A list of a script");
        failures.check(reader(memory).script()->menu->selected() == 8 && reader(memory).script()->menu->value() == 24, "The row in a list");
        if (m_game.functions.tutor_wait != Gen4Layout::NOT_THERE){
            script.wait_function = m_game.functions.tutor_wait;
            script.menu = some_list(9, 1, 5, 2);
            script.menu->values.back() = 0xFFFE;
            memory.set_script(script);
            script.menu->values.back() = MenuState::CANCEL;
            failures.check(reader(memory).script() == script, "The moves of a tutor");
            script.menu->accepts_input = false;
            memory.set_script(script);
            failures.check(reader(memory).script() == script, "The moves of a tutor that were only just drawn");
        }
        script.wait_function = 0;
        script.wait = ScriptWait::YES_NO;
        script.menu = some_menu({0, -2}, 1);
        check("Yes or no");
        script.menu.reset();
        for (ScriptWait wait : {
            ScriptWait::NONE, ScriptWait::PRINTING, ScriptWait::BUTTON, ScriptWait::BUTTON_OR_PAD, ScriptWait::TIMER_OR_BUTTON,
            ScriptWait::SIGNPOST, ScriptWait::MOVEMENT, ScriptWait::TIMER, ScriptWait::SOUND, ScriptWait::FADE,
            ScriptWait::APPLICATION_EXIT, ScriptWait::OTHER,
        }){
            script.wait = wait;
            check(std::string("Waits for ") + to_string(wait));
        }
        script.wait = ScriptWait::SUB_CONTEXT;
        script.has_sub_script = true;
        script.sub_wait = ScriptWait::YES_NO;
        script.sub_position = 0x20;
        script.menu = some_menu({0, -2}, 0);
        check("A second script that asks");
        failures.check(reader(memory).script()->asks() == ScriptWait::YES_NO, "The second script is the one that asks");
        script.wait = ScriptWait::OTHER;
        script.wait_function = 0x02049A20;
        script.has_sub_script = false;
        script.sub_wait = ScriptWait::NONE;
        script.sub_position = 0;
        script.menu.reset();
        memory.set_script(script);
        failures.check(reader(memory).script() == script, "The function of a wait that isn't known");

        //  Which text it is.
        script = some_script();
        script.menu.reset();
        script.bank = 543;
        script.message = 200;
        script.wait = ScriptWait::PRINTING;
        check("The number of a text");
        script.wait = ScriptWait::YES_NO;
        script.menu = some_menu({0, -2}, 0);
        check("The text before a yes/no");
        script.wait = ScriptWait::SUB_CONTEXT;
        script.has_sub_script = true;
        script.sub_wait = ScriptWait::YES_NO;
        script.sub_position = 0x20;
        script.message = 0;
        check("The text of the second script");
        script = some_script();
        script.menu.reset();
        script.wait = ScriptWait::PRINTING;
        memory.set_script(script);
        {
            const Gen4Layout& at = *reader(memory).layout();
            const uint32_t end = reader(memory).read_u32(script_context(memory) + at.context.position);
            memory.write_u16(end - 4, at.context.show_text_var);
            memory.write_u16(end - 2, 77);
            failures.check(reader(memory).script()->message == 77, "The number of a text that stands as a variable, a plain number");
            memory.write_u16(end - 2, 0x4123 - 0x100);
            memory.set_var(0x4023, 0x105);
            failures.check(reader(memory).script()->message == 5, "The number of a text in a variable");
            memory.write_u16(end - 4, 0x123);
            failures.check(reader(memory).script()->message == -1, "Another command that prints");
        }
        script = some_script();
        script.wait = ScriptWait::OTHER;
        script.wait_function = 0x02049A20;
        script.menu.reset();
        memory.set_script(script);

        //  A battle on top of the script.
        memory.show_field(field_with({FieldTask::ENCOUNTER, FieldTask::SCRIPT}));
        failures.check(reader(memory).script() == script, "The script below a battle");
        memory.show_field(field_with({}));
        failures.check(!reader(memory).script(), "The script is over");

        //  Texts and input.
        UiFrame frame;
        frame.loops = 123456;
        frame.held = BUTTON_A | BUTTON_LEFT;
        frame.pressed = BUTTON_A;
        frame.touching = true;
        frame.touch_x = 200;
        frame.touch_y = 100;
        memory.set_frame(frame);
        failures.check(reader(memory).frame() == frame, "Buttons and touch");
        //  The number next to it starts again in every loop.
        const uint32_t system = std::string(m_game.game_code) == "CPUE" ? 0x021BF67C : 0x021C48B8;
        failures.check(reader(memory).read_u32(system + 0x2C) == 123456, "The place of the counter");
        frame = UiFrame();
        frame.text_printing = true;
        memory.set_frame(frame);
        failures.check(reader(memory).frame() == frame, "A text is printed");
        frame = UiFrame();
        frame.text_waits_for_button = true;
        memory.set_frame(frame);
        failures.check(reader(memory).frame() == frame, "A text waits for a button");
        frame.text_goes_on_by_itself = true;
        memory.set_frame(frame);
        failures.check(!reader(memory).frame().text_waits_for_button && reader(memory).frame().text_printing, "A text that goes on by itself");
        memory.set_frame(UiFrame());

        //  The menus of the field.
        memory.show_field(field_with({FieldTask::START_MENU}));
        StartMenuState menu;
        menu.entries = {StartMenuEntry::POKEDEX, StartMenuEntry::POKEMON, StartMenuEntry::BAG, StartMenuEntry::TRAINER_CARD, StartMenuEntry::SAVE, StartMenuEntry::OPTIONS, StartMenuEntry::EXIT};
        menu.cursor = 4;
        menu.accepts_input = true;
        memory.set_start_menu(menu);
        failures.check(reader(memory).start_menu() == menu, "The start menu");
        failures.check(!reader(memory).field()->player_free && !reader(memory).shop(), "Only the start menu");
        menu.accepts_input = false;
        memory.set_start_menu(menu);
        failures.check(reader(memory).start_menu() == StartMenuState(), "The start menu is busy");

        memory.show_field(field_with({FieldTask::SHOP, FieldTask::SCRIPT}));
        ShopState shop;
        shop.phase = ShopPhase::CHOOSE_ITEM;
        shop.items = {4, 17, 18, 22};
        shop.menu = some_list(5, 7, 0, 4);
        memory.set_shop(shop);
        failures.check(reader(memory).shop() == shop, "The list of a shop");
        shop.phase = ShopPhase::CHOOSE_ACTION;
        shop.menu = some_menu({ShopState::BUY, ShopState::SELL, MenuState::CANCEL}, 1);
        memory.set_shop(shop);
        failures.check(reader(memory).shop() == shop && shop.menu->value() == ShopState::SELL, "Buy or sell");
        for (ShopPhase phase : {ShopPhase::COUNT, ShopPhase::PRINTING_CONFIRM, ShopPhase::MESSAGE}){
            shop.phase = phase;
            shop.menu.reset();
            shop.item = 4;
            shop.count = 10;
            shop.max_count = 15;
            shop.price = 200;
            memory.set_shop(shop);
            failures.check(reader(memory).shop() == shop, "How many in a shop");
        }
        return failures.result();
    }
};


class Test_Battle : public GameTest{
public:
    explicit Test_Battle(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Memory - battle", game){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        PretendMemory memory(m_game);
        fill(memory);
        memory.show_field(field_with({FieldTask::ENCOUNTER, FieldTask::SCRIPT}));
        BattleState battle = some_battle();
        auto check = [&](const std::string& what){
            memory.show(battle);
            failures.check(reader(memory).battle() == battle, what);
        };
        check("A double battle");
        failures.check(reader(memory).scene().scene == Scene::BATTLE && reader(memory).scene().below == Scene::FIELD, "The battle is shown");
        failures.check(reader(memory).field()->task() == FieldTask::ENCOUNTER && !reader(memory).field()->loaded, "The field waits");
        //  The party of three: the two in front have 40 HP, the third has its own.
        failures.check(battle.able_pokemon(0) == 3 && battle.able_pokemon(1) == 6, "Who can still fight");
        battle.battlers[0].hp = 0;
        failures.check(battle.able_pokemon(0) == 2 && battle.able_pokemon(2) == 2, "One fainted");
        battle.battlers[0].hp = 40;

        //  Each question alone.
        battle.asked_battler = 2;
        battle.ask = BattleAsk::COMMAND;
        check("Command");
        battle.ask = BattleAsk::MOVE;
        battle.max_pp = {35, 40, 15, 5};
        check("Move");
        battle.max_pp = {};
        battle.ask = BattleAsk::TARGET;
        battle.targets = {false, true, false, true};
        check("Target");
        battle.targets = {};
        battle.ask = BattleAsk::YES_NO;
        for (BattleQuestion question : {BattleQuestion::USE_NEXT_POKEMON, BattleQuestion::SWITCH_POKEMON, BattleQuestion::NICKNAME, BattleQuestion::FORGET_MOVE, BattleQuestion::GIVE_UP_MOVE}){
            battle.yes_no = question;
            battle.new_move = question == BattleQuestion::FORGET_MOVE || question == BattleQuestion::GIVE_UP_MOVE ? (uint16_t)89 : (uint16_t)0;
            check("Yes or no, " + std::to_string((int)question));
        }
        battle.yes_no = BattleQuestion::OTHER;
        battle.new_move = 0;
        battle.cursor_visible = true;
        battle.bag_last_used = 4;
        battle.ask = BattleAsk::BAG_POCKET;
        check("The pockets of the bag");
        battle.ask = BattleAsk::BAG_ITEM;
        battle.bag_pocket = 2;
        battle.bag_page = 1;
        battle.bag_pages = 2;
        battle.bag_items = {{4, 12}, {3, 1}, {2, 5}, {1, 1}, {13, 2}, {14, 1}, {15, 9}};
        check("The items of the bag");
        battle.ask = BattleAsk::BAG_USE;
        battle.bag_selected = 15;
        check("Use an item");
        battle.bag_selected = 0;
        battle.bag_pocket = 0;
        battle.bag_page = 0;
        battle.bag_pages = 0;
        battle.bag_items.clear();
        battle.bag_last_used = 0;
        battle.party_order = {0, 2, 1, 3, 4, 5};
        for (BattleAsk ask : {BattleAsk::PARTY_LIST, BattleAsk::PARTY_POKEMON, BattleAsk::PARTY_SUMMARY, BattleAsk::PARTY_MOVES, BattleAsk::PARTY_MOVE_SUMMARY, BattleAsk::SUB_MENU_MESSAGE}){
            battle.ask = ask;
            battle.party_mode = BattlePartyMode::MUST_CHOOSE;
            battle.party_selected = 1;
            check(std::string("Party: ") + to_string(ask));
        }
        for (BattleAsk ask : {BattleAsk::PARTY_LEARN_MOVE, BattleAsk::PARTY_CONFIRM_MOVE}){
            battle.ask = ask;
            battle.party_mode = BattlePartyMode::LEARN_MOVE;
            battle.new_move = 89;
            check(std::string("Party: ") + to_string(ask));
        }
        battle.new_move = 0;
        battle.ask = BattleAsk::PARTY_RESTORE_PP;
        battle.party_mode = BattlePartyMode::USE_ITEM;
        battle.bag_selected = 38;
        check("Party: an Ether");
        battle = some_battle();
        battle.ask = BattleAsk::LEVEL_UP_BOX;
        check("A level up");
        battle.ask = BattleAsk::DEX_PAGE;
        check("A page of the Pokedex");
        battle.ask = BattleAsk::BUSY;

        //  A menu that still slides into the screen takes nothing.
        {
            battle.ask = BattleAsk::MOVE;
            memory.show(battle);
            const Gen4Layout& at = *reader(memory).layout();
            const uint32_t field = reader(memory).read_u32(at.statics.field_system);
            const uint32_t child = reader(memory).read_u32(reader(memory).read_u32(field + at.field.processes) + at.processes.child);
            const uint32_t data = reader(memory).read_u32(child + at.manager.data);
            memory.write_u8(reader(memory).read_u32(data + at.battle.subscreen) + at.subscreen.sliding, 1);
            failures.check(reader(memory).battle()->ask == BattleAsk::BUSY, "A menu that still slides in");
            battle.ask = BattleAsk::BUSY;
        }

        //  What keeps a Pokemon back.
        {
            BattleState held = battle;
            Battler& battler = held.battlers[0];
            battler.confused = 3;
            battler.trapped = true;
            battler.leech_seed = true;
            battler.substitute = true;
            battler.perish_count = 3;
            battler.taunt_turns = 2;
            battler.disable_turns = 4;
            battler.disabled_move = 51;
            battler.tormented = true;
            battler.last_move = 52;
            memory.show(held);
            const std::optional<BattleState> state = reader(memory).battle();
            failures.check(state && state->battlers.size() == 4, "A Pokemon in trouble");
            if (state && state->battlers.size() == 4){
                const Battler& read = state->battlers[0];
                failures.check(read.confused == 3 && read.trapped && read.leech_seed && read.substitute && read.perish_count == 3 && read.taunt_turns == 2, "Conditions");
                //  50 has no PP, 51 is disabled, 52 was the last one under Torment.
                failures.check(!read.moves[0].usable && !read.moves[1].usable && !read.moves[2].usable && read.moves[3].usable, "Moves that can be used");
                failures.check(!read.locked && !read.must_recharge && !read.cursed && !read.embargoed, "Conditions that it doesn't have");
            }
            battler = some_battler(0);
            battler.encore_turns = 2;
            battler.encored_move = 53;
            memory.show(held);
            const std::array<BattleMove, 4> encore = reader(memory).battle()->battlers[0].moves;
            failures.check(!encore[1].usable && !encore[2].usable && encore[3].usable, "Encore");
            battler = some_battler(0);
            battler.item = 220;
            battler.choice_move = 52;
            memory.show(held);
            const std::array<BattleMove, 4> choice = reader(memory).battle()->battlers[0].moves;
            failures.check(!choice[1].usable && choice[2].usable && !choice[3].usable, "A Choice item");
            battler.item = 155;
            memory.show(held);
            failures.check(reader(memory).battle()->battlers[0].choice_move == 0, "The Choice item is gone");
        }

        //  The other kinds.
        BattleState wild;
        wild.phase = BattlePhase::RUNNING;
        wild.battlers = {some_battler(0), some_battler(1)};
        wild.parties[0] = party_of(2, 1);
        wild.parties[1] = party_of(1, 2);
        wild.result = BattleResult::CAUGHT;
        battle = wild;
        check("A wild Pokemon");
        battle.kind = BattleKind::CATCH_LESSON;
        battle.type_bits = 0x400;
        battle.ask = BattleAsk::COMMAND;
        memory.show(battle);
        failures.check(reader(memory).battle()->kind == BattleKind::CATCH_LESSON && reader(memory).battle()->ask == BattleAsk::BUSY, "The lesson never asks");
        battle = BattleState();
        battle.kind = BattleKind::TRAINER;
        battle.type_bits = 1;
        battle.cannot_run = true;
        battle.trainers = {0, 77, 0, 0};
        for (BattlePhase phase : {BattlePhase::STARTING, BattlePhase::ENDING, BattlePhase::EVOLVING, BattlePhase::DONE}){
            battle.phase = phase;
            battle.result = phase == BattlePhase::STARTING ? BattleResult::NONE : BattleResult::LOST;
            check("Phase " + std::to_string((int)phase));
        }
        //  Two trainers on the other side have two parties, the player one.
        battle = some_battle();
        battle.type_bits = 0x13;
        battle.parties[3] = party_of(2, 20);
        check("Two trainers");
        battle.type_bits = 0x4B;
        battle.has_partner = true;
        battle.parties[2] = party_of(1, 21);
        check("With a partner");

        //  Screens on top of a battle.
        memory.show(some_battle());
        NamingState naming;
        naming.kind = NamingKind::POKEMON;
        naming.max_length = 10;
        naming.text = "Ab";
        naming.accepts_input = true;
        memory.show(naming, Scene::BATTLE);
        failures.check(reader(memory).naming() == naming && reader(memory).scene().scene == Scene::NAMING && reader(memory).scene().below == Scene::BATTLE, "The keyboard after a catch");
        failures.check(reader(memory).battle()->ask == BattleAsk::NAMING, "The battle waits for the keyboard");
        EvolutionState evolution;
        evolution.from = 387;
        evolution.into = 388;
        evolution.step = EvolutionStep::ANIMATING;
        evolution.b_stops_it = true;
        memory.show(evolution, Scene::BATTLE);
        failures.check(reader(memory).evolution() == evolution && reader(memory).scene().scene == Scene::EVOLUTION && reader(memory).scene().below == Scene::BATTLE, "An evolution after a battle");
        failures.check(reader(memory).battle()->phase == BattlePhase::EVOLVING && !reader(memory).naming(), "The battle waits for the evolution");
        evolution.step = EvolutionStep::CHOOSE_MOVE;
        evolution.new_move = 89;
        memory.show(evolution, Scene::BATTLE);
        SummaryState summary;
        summary.selecting_move = true;
        summary.accepts_input = true;
        summary.cursor = 4;
        summary.page = 3;
        summary.new_move = 89;
        memory.show(summary, Scene::EVOLUTION);
        failures.check(reader(memory).summary() == summary && reader(memory).scene().scene == Scene::SUMMARY && reader(memory).evolution() == evolution, "Which move to forget");
        return failures.result();
    }
};


class Test_Screens : public GameTest{
public:
    explicit Test_Screens(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Memory - screens", game){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        PretendMemory memory(m_game);
        fill(memory);
        memory.show_field(field_with({}));

        for (uint8_t c = 0; c <= (uint8_t)Scene::OTHER_SCREEN; c++){
            const Scene scene = (Scene)c;
            if (scene == Scene::UNKNOWN || scene == Scene::LOADING || scene == Scene::EVOLUTION){
                continue;
            }
            memory.show(scene, 3);
            SceneInfo info = reader(memory).scene();
            failures.check(info.scene == scene && info.running && info.state == 3, std::string("Scene: ") + to_string(scene) + " is read as " + to_string(info.scene));
            memory.show(scene, 0, false);
            info = reader(memory).scene();
            failures.check(info.scene == scene && !info.running, std::string("Being built: ") + to_string(scene));
        }
        memory.show_field(field_with({FieldTask::START_MENU}));

        BagMenuState bag;
        bag.pocket = Pocket::ITEMS;
        bag.pocket_count = 8;
        bag.phase = BagPhase::CHOOSE_ITEM;
        bag.selected = 1;
        bag.item = 18;
        memory.show(bag);
        failures.check(reader(memory).bag_menu() == bag, "The bag");
        failures.check(reader(memory).field()->task() == FieldTask::START_MENU && !reader(memory).start_menu(), "The bag on top of the start menu");
        bag.selected = -1;
        bag.item = 0;
        memory.show(bag);
        failures.check(reader(memory).bag_menu() == bag, "On \"close bag\"");
        bag.pocket = Pocket::KEY_ITEMS;
        bag.pocket_count = 3;
        bag.selected = 0;
        bag.item = 450;
        bag.phase = BagPhase::CHOOSE_ACTION;
        bag.actions = {BagAction::USE, BagAction::REGISTER, BagAction::CANCEL};
        bag.menu = some_menu({}, 1);
        memory.show(bag);
        {
            std::optional<BagMenuState> read = reader(memory).bag_menu();
            failures.check(read && read->menu && read->menu->cursor == 1 && read->menu->values.size() == 3, "The menu of an item");
            if (read){
                read->menu = bag.menu;
            }
            failures.check(read == bag, "What can be done with an item");
        }
        bag.actions.clear();
        bag.menu.reset();
        bag.mode = BagMode::SELL;
        bag.pocket = Pocket::BALLS;
        bag.item = 4;
        bag.phase = BagPhase::SELL_COUNT;
        bag.count = 3;
        bag.max_count = 12;
        memory.show(bag);
        failures.check(reader(memory).bag_menu() == bag, "How many to sell");

        PartyMenuState party;
        for (PartyQuestion question : {PartyQuestion::OTHER, PartyQuestion::FORGET_MOVE, PartyQuestion::GIVE_UP_MOVE, PartyQuestion::SWAP_ITEMS}){
            for (uint8_t mode : {(uint8_t)5, (uint8_t)6}){
                party.mode = mode;
                party.phase = PartyPhase::YES_NO;
                party.question = question;
                party.menu = some_menu({0, -2}, 1);
                memory.show(party);
                failures.check(reader(memory).party_menu() == party, "A question of the party screen, mode " + std::to_string(mode) + ", question " + std::to_string((int)question));
            }
        }
        party = PartyMenuState();
        party.mode = 0;
        party.phase = PartyPhase::CONTEXT_MENU;
        party.slot = 3;
        party.actions = {PartyAction::SUMMARY, PartyAction::FLY, PartyAction::SWITCH, PartyAction::ITEM, PartyAction::CANCEL};
        party.menu = some_menu({}, 2);
        memory.show(party);
        {
            std::optional<PartyMenuState> read = reader(memory).party_menu();
            failures.check(read && read->menu && read->menu->cursor == 2, "The menu of a Pokemon");
            if (read){
                read->menu = party.menu;
            }
            failures.check(read == party, "What can be done with a Pokemon");
        }
        party.actions.clear();
        party.menu.reset();
        party.mode = 6;
        party.item = 328;
        party.move = 264;
        party.cannot_cancel = true;
        party.target = 2;
        party.phase = PartyPhase::CHOOSE_POKEMON;
        party.slot = PartyMenuState::CANCEL_SLOT;
        memory.show(party);
        failures.check(reader(memory).party_menu() == party, "Teach a move");
        for (uint8_t mode : {(uint8_t)0, (uint8_t)5}){
            for (PartyPhase phase : {PartyPhase::BUSY, PartyPhase::MESSAGE, PartyPhase::SWITCH_TARGET}){
                party.mode = mode;
                party.phase = phase;
                memory.show(party);
                failures.check(reader(memory).party_menu() == party, "The party screen, mode " + std::to_string(mode) + ", phase " + std::to_string((int)phase));
            }
        }

        SummaryState summary;
        summary.accepts_input = true;
        summary.page = 2;
        summary.pokemon = 4;
        memory.show(summary);
        failures.check(reader(memory).summary() == summary, "The summary");
        summary.selecting_move = true;
        summary.accepts_input = false;
        summary.message = true;
        memory.show(summary);
        failures.check(reader(memory).summary() == summary, "A move that can't be forgotten");

        OptionsState options;
        options.cursor = 6;
        options.values = {2, 1, 1, 1, 0, 19};
        options.accepts_input = true;
        options.b_forgets = !m_game.options.asks_to_save;
        std::copy(std::begin(m_game.options.rows), std::end(m_game.options.rows), options.rows.begin());
        memory.show(options);
        failures.check(reader(memory).options() == options, "The options");
        options.changed = true;
        options.accepts_input = false;
        options.asks_to_save = m_game.options.asks_to_save;
        memory.show(options);
        failures.check(reader(memory).options() == options, "Changed options");

        NamingState naming;
        naming.kind = NamingKind::RIVAL;
        naming.page = 1;
        naming.cursor_x = 12;
        naming.cursor_y = 5;
        naming.max_length = 7;
        naming.text = "Pearl 9";
        for (uint32_t y = 0; y < 6; y++){
            for (uint32_t x = 0; x < 13; x++){
                naming.keys[y][x] = y == 0 ? NamingState::KEY_SKIP : gen4_code((char32_t)(U'A' + (y * 13 + x) % 26));
            }
        }
        naming.keys[0][12] = NamingState::KEY_OK;
        naming.accepts_input = true;
        memory.show(naming);
        failures.check(reader(memory).naming() == naming, "The keyboard");

        StarterState starter;
        starter.phase = StarterPhase::CHOOSE;
        starter.cursor = 2;
        memory.show(starter);
        failures.check(reader(memory).starter() == starter, "The briefcase");
        starter.phase = StarterPhase::CONFIRM;
        starter.menu = some_menu({0, -2}, 0);
        memory.show(starter);
        failures.check(reader(memory).starter() == starter, "This one?");

        MainMenuState main_menu;
        main_menu.cursor = 1;
        main_menu.present = {true, true, false, false, true, false, false, false};
        main_menu.accepts_input = true;
        memory.show(main_menu);
        failures.check(reader(memory).main_menu() == main_menu && !reader(memory).field(), "The main menu");
        main_menu.accepts_input = false;
        main_menu.alert_open = true;
        memory.show(main_menu);
        failures.check(reader(memory).main_menu() == main_menu, "A box in the main menu");

        RowanIntroState intro;
        intro.state = 7;
        intro.need = RowanNeed::INFO_MENU;
        intro.menu = some_list(3, 3, 0, 2);
        intro.menu->cancel_with_b = false;
        memory.show(intro);
        failures.check(reader(memory).rowan_intro() == intro, "The first question of the introduction");
        intro.menu.reset();
        intro.gender = 1;
        for (const auto& [state, need] : {
            std::pair<uint32_t, RowanNeed>{0, RowanNeed::NOTHING}, {2, RowanNeed::PRESS_A}, {33, RowanNeed::PRESS_A_OR_B},
            {22, RowanNeed::TOUCH_YES_NO}, {47, RowanNeed::TOUCH_BALL}, {67, RowanNeed::CHOOSE_GENDER}, {108, RowanNeed::NOTHING},
        }){
            intro.state = state;
            intro.need = need;
            memory.show(intro);
            failures.check(reader(memory).rowan_intro() == intro, "The introduction, " + std::to_string(state));
        }
        intro.state = 77;
        intro.need = RowanNeed::NAMING;
        memory.show(intro);
        naming.kind = NamingKind::PLAYER;
        memory.show(naming, Scene::ROWAN_INTRO);
        failures.check(reader(memory).naming() == naming && reader(memory).rowan_intro() == intro && reader(memory).scene().below == Scene::ROWAN_INTRO, "The keyboard in the introduction");

        MoveTutorState tutor;
        tutor.phase = MoveTutorPhase::CHOOSE_MOVE;
        tutor.moves = {33, 45, 71};
        tutor.menu = some_list(4, 7, 0, 1);
        memory.show(tutor);
        failures.check(reader(memory).move_tutor() == tutor, "The move tutor");
        tutor.phase = MoveTutorPhase::SUMMARY;
        tutor.menu.reset();
        memory.show(tutor);
        memory.show(summary, Scene::MOVE_TUTOR);
        failures.check(reader(memory).move_tutor() == tutor && reader(memory).summary() == summary, "The move tutor's summary");

        TownMapState map;
        map.mode = TownMapMode::FLY;
        map.accepts_input = true;
        map.cursor_x = 5;
        map.cursor_z = 25;
        map.map = 3;
        memory.show(map);
        failures.check(reader(memory).town_map() == map, "The town map");

        EvolutionState evolution;
        evolution.from = 25;
        evolution.into = 26;
        evolution.step = EvolutionStep::LEARN_MOVE_YES_NO;
        evolution.menu = some_menu({0, -2}, 0);
        memory.show(evolution);
        failures.check(reader(memory).evolution() == evolution && reader(memory).scene().scene == Scene::EVOLUTION, "An evolution by a stone");

        //  Another screen: nothing of the old ones is left.
        memory.show_field(field_with({}));
        const GameMemory now = reader(memory);
        failures.check(
            now.field()->player_free && !now.battle() && !now.evolution() && !now.bag_menu() && !now.party_menu() && !now.summary() && !now.options() &&
            !now.naming() && !now.starter() && !now.main_menu() && !now.rowan_intro() && !now.move_tutor() && !now.town_map() && !now.start_menu() && !now.shop() && !now.script(),
            "Back in the field"
        );
        return failures.result();
    }
};


class Test_Touch : public UnitTest{
public:
    Test_Touch() : UnitTest("AIPlaysAll::DsStory::Memory - buttons on the lower screen"){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        //  What is on the screen together must not lie on top of each other.
        auto screen = [&](const std::string& name, const std::vector<TouchBox>& boxes){
            for (size_t a = 0; a < boxes.size(); a++){
                const Touch middle = boxes[a].middle();
                failures.check(boxes[a].bottom <= 192 && boxes[a].top < boxes[a].bottom && boxes[a].left < boxes[a].right, name + ": a rectangle");
                for (size_t b = 0; b < boxes.size(); b++){
                    failures.check(boxes[b].contains(middle.x, middle.y) == (a == b), name + ": " + std::to_string(a) + " and " + std::to_string(b));
                }
            }
        };
        namespace T = BattleTouch;
        screen("Command", {T::FIGHT, T::BAG, T::POKEMON, T::RUN});
        screen("Moves", {T::MOVES[0], T::MOVES[1], T::MOVES[2], T::MOVES[3], T::MOVE_CANCEL});
        screen("Targets", {T::TARGETS[0], T::TARGETS[1], T::TARGETS[2], T::TARGETS[3], T::TARGET_CANCEL});
        screen("Yes or no", {T::YES, T::NO});
        screen("Pockets", {T::BAG_POCKETS[0], T::BAG_POCKETS[1], T::BAG_POCKETS[2], T::BAG_POCKETS[3], T::BAG_LAST_USED, T::CANCEL});
        screen("Items", {T::BAG_ITEMS[0], T::BAG_ITEMS[1], T::BAG_ITEMS[2], T::BAG_ITEMS[3], T::BAG_ITEMS[4], T::BAG_ITEMS[5], T::PREVIOUS_PAGE, T::NEXT_PAGE, T::CANCEL});
        screen("Use", {T::USE, T::CANCEL});
        screen("Party", {T::PARTY[0], T::PARTY[1], T::PARTY[2], T::PARTY[3], T::PARTY[4], T::PARTY[5], T::CANCEL});
        screen("Shift", {T::SHIFT, T::SUMMARY, T::CHECK_MOVES, T::CANCEL});
        screen("Learn", {T::MOVES[0], T::MOVES[1], T::MOVES[2], T::MOVES[3], T::NEW_MOVE, T::CANCEL});
        screen("Forget", {T::FORGET, T::CANCEL});
        screen("Introduction", {RowanTouch::YES, RowanTouch::NO});
        failures.check(RowanTouch::BALL.contains(128, 100), "The ball");
        return failures.result();
    }
};


class Test_Rubbish : public GameTest{
public:
    explicit Test_Rubbish(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Memory - rubbish in the memory", game){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::mt19937 random(20260101);
        size_t sum = 0;

        //  Every screen that has anything to read.
        const std::vector<std::function<void(PretendMemory&)>> screens = {
            [](PretendMemory& memory){
                memory.show_field(field_with({FieldTask::SCRIPT}));
                memory.set_script(some_script());
            },
            [](PretendMemory& memory){
                memory.show_field(field_with({FieldTask::SHOP, FieldTask::START_MENU}));
                StartMenuState menu;
                menu.entries = {StartMenuEntry::BAG, StartMenuEntry::SAVE};
                menu.accepts_input = true;
                memory.set_start_menu(menu);
                ShopState shop;
                shop.phase = ShopPhase::CHOOSE_ITEM;
                shop.items = {4, 17, 18, 22};
                shop.menu = some_list(5, 7, 0, 4);
                memory.set_shop(shop);
            },
            [](PretendMemory& memory){
                BattleState battle = some_battle();
                battle.ask = BattleAsk::BAG_ITEM;
                battle.bag_items = {{4, 12}, {3, 1}};
                battle.bag_pages = 1;
                memory.show(battle);
            },
            [](PretendMemory& memory){
                BattleState battle = some_battle();
                battle.ask = BattleAsk::PARTY_LIST;
                memory.show(battle);
            },
            [](PretendMemory& memory){
                memory.show(some_battle());
                memory.show(NamingState(), Scene::BATTLE);
            },
            [](PretendMemory& memory){
                BagMenuState bag;
                bag.pocket_count = 8;
                bag.phase = BagPhase::CHOOSE_ACTION;
                bag.actions = {BagAction::USE, BagAction::CANCEL};
                memory.show(bag);
            },
            [](PretendMemory& memory){
                PartyMenuState party;
                party.phase = PartyPhase::CONTEXT_MENU;
                party.actions = {PartyAction::SUMMARY, PartyAction::CANCEL};
                memory.show(party);
            },
            [](PretendMemory& memory){
                MoveTutorState tutor;
                tutor.phase = MoveTutorPhase::SUMMARY;
                tutor.moves = {33, 45};
                memory.show(tutor);
                memory.show(SummaryState(), Scene::MOVE_TUTOR);
            },
            [](PretendMemory& memory){
                memory.show(TownMapState());
            },
            [](PretendMemory& memory){
                RowanIntroState intro;
                intro.state = 7;
                intro.menu = some_list(3, 3, 0, 2);
                memory.show(intro);
            },
        };

        PretendMemory memory(m_game);
        fill(memory);
        for (const std::function<void(PretendMemory&)>& screen : screens){
            screen(memory);
            sum += ask_everything(reader(memory));
            const std::vector<uint8_t> good(memory.ram(), memory.ram() + memory.bytes());

            //  Pointers of the game that lead anywhere: into the memory, just
            //  before its end, outside it, not on a whole word.
            std::vector<uint32_t> pointers;
            for (uint32_t address = DsConsole::RAM_ADDRESS; address < 0x023E0000; address += 4){
                const uint32_t value = reader(memory).read_u32(address);
                if (value >= 0x02000000 && value < 0x02400000){
                    pointers.emplace_back(address);
                }
            }
            for (int round = 0; round < 12; round++){
                std::vector<uint8_t> ram = good;
                for (int c = 0; c < 6; c++){
                    const uint32_t address = pointers[random() % pointers.size()] - DsConsole::RAM_ADDRESS;
                    const uint32_t values[] = {
                        0, 0xffffffff, 0x023FFFFC, 0x023FFFFF, 0x02400000, 0x01FFFFFC, (uint32_t)random(),
                        0x02000000 + ((uint32_t)random() & 0x3FFFFC), 0x02280000 + ((uint32_t)random() & 0xFFFFC),
                    };
                    const uint32_t value = values[random() % std::size(values)];
                    for (uint32_t b = 0; b < 4; b++){
                        ram[address + b] = (uint8_t)(value >> (b * 8));
                    }
                }
                sum += ask_everything(GameMemory(ram.data(), ram.size()));
            }
            //  Rubbish all over the structures.
            for (int round = 0; round < 6; round++){
                std::vector<uint8_t> ram = good;
                for (int c = 0; c < 4000 << round; c++){
                    ram[0x280000 + random() % 0x80000] = (uint8_t)random();
                }
                sum += ask_everything(GameMemory(ram.data(), ram.size()));
            }
        }

        //  Nothing but rubbish, below the right header.
        for (int round = 0; round < 3; round++){
            std::vector<uint8_t> ram(DsConsole::RAM_BYTES);
            for (uint8_t& byte : ram){
                byte = (uint8_t)random();
            }
            for (uint32_t c = 0x3FFE00; c < 0x400000; c++){
                ram[c] = memory.ram()[c];
            }
            sum += ask_everything(GameMemory(ram.data(), ram.size()));
        }
        return sum != 0;
    }
};


//  What is different in Diamond and Pearl.
class Test_DiamondPearl : public GameTest{
public:
    explicit Test_DiamondPearl(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Memory - only in Diamond and Pearl", game){}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        PretendMemory memory(m_game);
        fill(memory);

        //  The League wakes the player up further to the south than in Platinum.
        PlayerState player = some_player();
        player.heal_spot = Place{175, 4, 6};
        memory.set_player(player);
        failures.check(reader(memory).player()->heal_spot == Place{175, 4, 6}, "The last of the places to wake up");
        failures.check(reader(memory).read_u16(save_block(memory, m_game.save.field) + m_game.field_save.heal_spot) == 20, "Its number");

        //  Shops and healing are in an overlay that is longer in Pearl.
        const bool pearl = std::string(m_game.game_code) == "APAE";
        memory.show_field(field_with({FieldTask::SHOP}));
        const uint32_t task = reader(memory).read_u32(reader(memory).read_u32(m_game.statics.field_system) + m_game.field.task);
        auto kind_of = [&](uint32_t function){
            memory.write_u32(task + m_game.field_task.function, function + 1);
            return reader(memory).field()->task();
        };
        failures.check(kind_of(pearl ? 0x0223D4B8 : 0x0223D4AC) == FieldTask::SHOP, "A shop");
        failures.check(kind_of(pearl ? 0x0223D4AC : 0x0223D4B8) == FieldTask::OTHER, "The shop of the other version");
        failures.check(kind_of(pearl ? 0x0224C300 : 0x0224C2F4) == FieldTask::HEALING, "A Pokemon Center");
        failures.check(kind_of(0x02038D48) == FieldTask::SCRIPT && kind_of(0x0203E950) == FieldTask::OTHER, "A script, and that of Platinum");

        //  The steps of the party screen, by the numbers of these games.
        PartyMenuState party;
        party.menu = some_menu({0, -2}, 0);
        memory.show(party);
        const uint32_t processes = reader(memory).read_u32(reader(memory).read_u32(m_game.statics.field_system) + m_game.field.processes);
        const uint32_t manager = reader(memory).read_u32(processes + m_game.processes.child);
        const std::pair<uint32_t, PartyPhase> steps[] = {
            {1, PartyPhase::CHOOSE_POKEMON}, {2, PartyPhase::CONTEXT_MENU}, {3, PartyPhase::MESSAGE}, {5, PartyPhase::BUSY},
            {6, PartyPhase::MOVE_LIST}, {10, PartyPhase::YES_NO}, {12, PartyPhase::BUSY}, {13, PartyPhase::CONTEXT_MENU},
            {15, PartyPhase::MESSAGE}, {17, PartyPhase::CHOOSE_POKEMON}, {20, PartyPhase::BUSY}, {21, PartyPhase::MESSAGE},
            {23, PartyPhase::YES_NO}, {24, PartyPhase::SWITCH_TARGET}, {26, PartyPhase::HP_TRANSFER}, {27, PartyPhase::BUSY}, {30, PartyPhase::BUSY},
        };
        for (const auto& [step, phase] : steps){
            memory.write_u32(manager + m_game.manager.state, step);
            const std::optional<PartyMenuState> read = reader(memory).party_menu();
            failures.check(read && read->phase == phase, "Step " + std::to_string(step) + " of the party screen");
        }

        //  The rows of the options: text speed, scene, style, sound, buttons, frame.
        memory.show(OptionsState());
        const uint32_t options = reader(memory).read_u32(
            reader(memory).read_u32(reader(memory).read_u32(reader(memory).read_u32(m_game.statics.field_system) + m_game.field.processes) + m_game.processes.child) + m_game.manager.data
        );
        for (uint16_t c = 0; c < 6; c++){
            memory.write_u16(options + 0x5C + c * 0x54u + 2, (uint16_t)(c + 10));
        }
        failures.check(reader(memory).options() && reader(memory).options()->values == std::array<uint8_t, 6>{10, 13, 11, 12, 14, 15}, "The order of the options");
        check_main_menu(failures);
        check_save(failures);
        check_triangles(failures);
        return failures.result();
    }

private:
    //  Seven rows: what lies behind them isn't one.
    void check_main_menu(Failures& failures) const{
        PretendMemory memory(m_game);
        MainMenuState menu;
        menu.present[MainMenuState::CONTINUE] = true;
        menu.accepts_input = true;
        memory.show(menu);
        const uint32_t manager = reader(memory).read_u32(m_game.statics.application + m_game.application.current);
        const uint32_t data = reader(memory).read_u32(manager + m_game.manager.data);
        for (uint32_t c = 6; c < 9; c++){
            memory.write_u32(data + 0xCC + c * 4, 1);
        }
        const std::optional<MainMenuState> read = reader(memory).main_menu();
        failures.check(read && read->present == std::array<bool, 8>{true, false, false, false, false, false, true, false}, "The rows of the main menu");
    }

    //  The save data by the numbers themselves: a memory that is written by the
    //  same table as it is read by wouldn't show a wrong number in the table.
    void check_save(Failures& failures) const{
        PretendMemory memory(m_game);
        fill(memory);
        const auto read = reader(memory);
        const uint32_t save = read.read_u32(0x021C59C8);
        auto block = [&](uint32_t id, uint32_t bytes){
            const uint32_t page = save + 0x20224 + id * 16;
            const uint32_t size = read.read_u32(page + 4);
            failures.check(read.read_u32(page) == id && size >= bytes && size <= bytes + 4, "Block " + std::to_string(id) + " of the save data");
            return save + 0x214 + read.read_u32(page + 8);
        };
        failures.check(read.read_u32(block(1, 0x2C) + 0x18) == some_player().money, "The money");
        failures.check(read.read_u32(block(2, 0x590) + 4) == 6, "The size of the party");
        failures.check(read.read_u16(block(3, 0x774)) == 17, "The first item of the bag");
        failures.check(read.read_u16(block(6, 0xA0) + 0x8E) == 1, "The running shoes");
        block(4, 0x3AC);
        block(5, 0xE8);
        block(10, 0x74C);
        block(35, 0x121C8);
    }
    static uint32_t save_block(const PretendMemory& memory, const SaveBlock& block){
        const Gen4Layout& at = memory.layout();
        const uint32_t save = reader(memory).read_u32(at.statics.save);
        return save + at.save.body + reader(memory).read_u32(save + at.save.pages + block.id * 16 + 8);
    }

    //  A floor that was put together by hand, in the way of these games: a slope
    //  that rises to the east in the cell in the northwest, a bridge over it, and
    //  a cell without anything.
    void check_triangles(Failures& failures) const{
        PretendMemory memory(m_game);
        fill(memory);
        MapGrid house;
        house.id = 40;
        house.width = 1;
        house.height = 1;
        house.maps = {414};
        memory.set_map(house, 8, 8, some_tile);
        memory.show_field(field_with({}));
        const uint32_t land = reader(memory).read_u32(reader(memory).read_u32(m_game.statics.field_system) + m_game.field.land);
        uint32_t map = 0;
        for (uint32_t c = 0; c < 4; c++){
            map = std::max(map, reader(memory).read_u32(land + m_game.land.maps + c * 4));
        }
        constexpr uint32_t PLACE = 0x023D0000;
        constexpr uint32_t ONE = 4096;
        const uint32_t part[] = {PLACE, PLACE + 0x100, PLACE + 0x200, PLACE + 0x300, PLACE + 0x400, PLACE + 0x500, PLACE + 0x600, PLACE + 0x700};
        for (uint32_t c = 0; c < 7; c++){
            memory.write_u32(part[7] + c * 4, part[c]);
        }
        memory.write_u32(part[7] + 0x1C, 1);
        memory.write_u32(map + m_game.loaded_map.heights, part[7]);
        //  Two cells of 256 x 512 units beside each other.
        memory.write_u16(part[0], 2);
        memory.write_u16(part[0] + 2, 1);
        memory.write_u32(part[0] + 4, (uint32_t)-256 * ONE);
        memory.write_u32(part[0] + 8, (uint32_t)-256 * ONE);
        memory.write_u32(part[0] + 0x14, 256 * ONE);
        memory.write_u32(part[0] + 0x18, 512 * ONE);
        //  Plates: two of the slope, two of the bridge.
        const uint16_t plates[4][4] = {{1, 0, 2, 0}, {3, 1, 2, 0}, {0, 2, 1, 1}, {3, 1, 2, 1}};
        const int32_t constants[4] = {-64, -64, -100, -100};
        for (uint32_t c = 0; c < 4; c++){
            for (uint32_t i = 0; i < 4; i++){
                memory.write_u16(part[1] + c * 12 + i * 2, plates[c][i]);
            }
            memory.write_u32(part[1] + c * 12 + 8, (uint32_t)(constants[c] * (int32_t)ONE));
        }
        //  Cells: three strips, and none.
        memory.write_u16(part[2], 3);
        memory.write_u16(part[2] + 2, 1);
        //  Strips from number 1 on: ends, how many plates, from where.
        const int32_t ends[3] = {-128, 0, 256};
        const uint16_t counts[3] = {2, 4, 0};
        const uint32_t starts[3] = {0, 2, 6};
        for (uint32_t c = 0; c < 3; c++){
            const uint32_t strip = part[3] + (c + 1) * 10;
            memory.write_u16(strip, counts[c]);
            memory.write_u32(strip + 2, (uint32_t)(ends[c] * (int32_t)ONE));
            memory.write_u32(strip + 6, starts[c]);
        }
        const int32_t points[4][2] = {{-256, -256}, {0, -256}, {-256, 0}, {0, 0}};
        for (uint32_t c = 0; c < 4; c++){
            memory.write_u32(part[4] + c * 12, (uint32_t)(points[c][0] * (int32_t)ONE));
            memory.write_u32(part[4] + c * 12 + 8, (uint32_t)(points[c][1] * (int32_t)ONE));
        }
        //  A quarter up for each step to the east, and flat.
        memory.write_u32(part[5], (uint32_t)-(int32_t)(ONE / 4));
        memory.write_u32(part[5] + 4, ONE);
        memory.write_u32(part[5] + 12 + 4, ONE);
        const uint16_t access[6] = {0, 1, 0, 1, 2, 3};
        for (uint32_t c = 0; c < 6; c++){
            memory.write_u16(part[6] + c * 2, access[c]);
        }

        const GameMemory read = reader(memory);
        //  A tile lies 16 x its number + 8 - 256 from the middle.
        failures.check(read.height(0, 0, 0) == 64 - 248 / 4., "A slope to the east, in the west");
        failures.check(read.height(15, 7, 0) == 64 - 8 / 4., "A slope to the east, in the east");
        failures.check(read.height(7, 8, 0) == 64 - 136 / 4. && read.height(7, 8, 90) == 100., "Under the bridge, and on it");
        failures.check(read.height(7, 7, 90) == 64 - 136 / 4., "North of the bridge");
        //  On the line between the two triangles: both have it.
        failures.check(read.height(8, 7, 0) == 64 - 120 / 4., "On an edge");
        failures.check(!read.height(7, 20, 0), "A strip without a floor");
        failures.check(!read.height(20, 7, 0), "A cell without a floor");

        //  A strip that ends at the middle of a tile: the tile is in the next one.
        memory.write_u32(part[3] + 10 + 2, (uint32_t)(-136 * (int32_t)ONE));
        failures.check(read.height(7, 7, 90) == 100. && read.height(7, 6, 90) == 64 - 136 / 4., "On the line between two strips");
        //  Only one triangle of the two: no floor behind its long side.
        memory.write_u16(part[3] + 10, 1);
        failures.check(read.height(0, 0, 0) == 64 - 248 / 4. && !read.height(15, 6, 0), "Behind the long side of a triangle");
    }
};


}

void add_tests_DsStoryMemory(UnitTestDatabase& database){
    database.add<Test_Cartridge>();
    database.add<Test_Touch>();
    for (const Gen4Layout& game : gen4_layouts()){
        database.add<Test_Player>(game);
        database.add<Test_Save>(game);
        database.add<Test_Scripts>(game);
        database.add<Test_Battle>(game);
        database.add<Test_Screens>(game);
        database.add<Test_Rubbish>(game);
        if (game.triangles.used){
            database.add<Test_DiamondPearl>(game);
        }
    }
}


}
}
}
