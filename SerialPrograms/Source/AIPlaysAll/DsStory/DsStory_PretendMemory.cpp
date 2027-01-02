/*  AIPlaysAll Auto Story of the DS games: a made-up memory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include "DsStory_PretendMemory.h"
#include "DsStory_Memory_Layout.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{

namespace{

//  Behind the part of the memory where the game loads its code.
constexpr uint32_t FIRST_PLACE = 0x02280000;
constexpr uint32_t LAST_PLACE = 0x023E0000;

//  As many as the game has room for.
constexpr uint32_t MAX_OBJECTS = 64;

//  The game's pointers to functions are one higher than their addresses.
constexpr uint32_t pointer_to(uint32_t function){
    return function | 1;
}
uint32_t to_fixed_point(double value){
    return (uint32_t)(int32_t)std::lround(value * 4096);
}
constexpr uint32_t bit(bool value, uint32_t place){
    return value ? (uint32_t)1 << place : 0;
}

//  The keys with letters. Only what a made-up game needs: ASCII and the two signs.
std::vector<uint16_t> encode_text(const std::string& text){
    std::vector<uint16_t> codes;
    for (size_t c = 0; c < text.size(); c++){
        const uint8_t byte = (uint8_t)text[c];
        char32_t letter = byte;
        size_t more = 0;
        if (byte >= 0xE0){
            letter = byte & 0x0F;
            more = 2;
        }else if (byte >= 0xC0){
            letter = byte & 0x1F;
            more = 1;
        }
        for (; more > 0 && c + 1 < text.size(); more--){
            c++;
            letter = (letter << 6) | ((uint8_t)text[c] & 0x3F);
        }
        const uint16_t code = gen4_code(letter);
        codes.emplace_back(code == 0 ? gen4_code(U'?') : code);
    }
    return codes;
}

}



//
//  Bytes
//

PretendMemory::PretendMemory(uint8_t revision)
    : PretendMemory(*find_layout("CPUE", 0))
{
    set_game(m_layout->game_code, revision);
}
PretendMemory::PretendMemory(const Gen4Layout& game)
    : m_ram(DsConsole::RAM_BYTES, (uint8_t)0)
    , m_layout(&game)
    , m_next_place(FIRST_PLACE)
{
    const Gen4Layout& at = *m_layout;
    set_game(at.game_code, at.first_revision);

    write_tasks();

    //  The save: its list of blocks, one behind the other.
    const uint32_t save = fresh("save", at.save.bytes);
    write_u32(at.statics.save, save);
    write_u32(at.statics.application + at.application.save, save);
    write_u32(save + at.save.exists, 1);
    const SaveBlock blocks[] = {at.save.player, at.save.party, at.save.bag, at.save.flags, at.save.poketch, at.save.field, at.save.misc, at.save.boxes};
    uint32_t next = 0x64;
    for (const SaveBlock& block : blocks){
        const uint32_t page = save + at.save.pages + block.id * 16;
        write_u32(page, block.id);
        write_u32(page + 4, block.bytes + 4);
        write_u32(page + 8, next);
        next += block.bytes + 4;
    }
    write_u32(at.statics.application + at.application.overlay, ApplicationEntry::NO_OVERLAY);

    set_player(PlayerState());
    set_party({});
    set_bag(Bag());
    set_boxed_pokemon({});
}

void PretendMemory::write_u8(uint32_t address, uint8_t value){
    m_ram.at(address - DsConsole::RAM_ADDRESS) = value;
}
void PretendMemory::write_u16(uint32_t address, uint16_t value){
    write_u8(address, (uint8_t)value);
    write_u8(address + 1, (uint8_t)(value >> 8));
}
void PretendMemory::write_u32(uint32_t address, uint32_t value){
    write_u16(address, (uint16_t)value);
    write_u16(address + 2, (uint16_t)(value >> 16));
}
void PretendMemory::write_text(uint32_t address, const std::string& text, uint32_t max_letters){
    const std::vector<uint16_t> codes = encode_text(text);
    for (uint32_t c = 0; c < max_letters; c++){
        write_u16(address + c * 2, c < codes.size() ? codes[c] : (uint16_t)0xffff);
    }
}

uint32_t PretendMemory::place(const std::string& name, uint32_t bytes){
    auto found = m_places.find(name);
    if (found == m_places.end()){
        const uint32_t size = (bytes + 7) & ~(uint32_t)7;
        if (size > LAST_PLACE - m_next_place){
            throw std::length_error("The made-up memory of the DS is full.");
        }
        found = m_places.emplace(name, m_next_place).first;
        m_next_place += size;
    }
    return found->second;
}
uint32_t PretendMemory::fresh(const std::string& name, uint32_t bytes){
    const uint32_t address = place(name, bytes);
    std::fill_n(m_ram.begin() + (ptrdiff_t)(address - DsConsole::RAM_ADDRESS), bytes, (uint8_t)0);
    return address;
}
uint32_t PretendMemory::save_block(uint32_t id) const{
    const Gen4Layout& at = *m_layout;
    const GameMemory memory(m_ram.data(), m_ram.size());
    const uint32_t save = memory.read_u32(at.statics.save);
    return save + at.save.body + memory.read_u32(save + at.save.pages + id * 16 + 8);
}

void PretendMemory::set_game(const std::string& code, uint8_t revision){
    for (uint32_t c = 0; c < 4; c++){
        write_u8(HeaderAt::ADDRESS + HeaderAt::GAME_CODE + c, c < code.size() ? (uint8_t)code[c] : (uint8_t)0);
    }
    write_u8(HeaderAt::ADDRESS + HeaderAt::MAKER_CODE, '0');
    write_u8(HeaderAt::ADDRESS + HeaderAt::MAKER_CODE + 1, '1');
    write_u8(HeaderAt::ADDRESS + HeaderAt::REVISION, revision);
}



//
//  The save
//

void PretendMemory::set_player(const PlayerState& player){
    const Gen4Layout& at = *m_layout;

    const uint32_t profile = save_block(at.save.player.id);
    write_u16(profile + at.profile.options, (uint16_t)(
        player.options.text_speed | (player.options.sound << 4) | (player.options.battle_style << 6) |
        (player.options.scene_off << 7) | (player.options.buttons << 8) | (player.options.frame << 10)
    ));
    write_text(profile + at.profile.name, player.name, 8);
    write_u32(profile + at.profile.id, player.trainer_id);
    write_u32(profile + at.profile.money, player.money);
    write_u8(profile + at.profile.gender, player.gender);
    write_u8(profile + at.profile.language, 2);
    write_u8(profile + at.profile.badges, player.badges);
    write_u8(profile + at.profile.bits, (uint8_t)(bit(player.game_completed, 0) | bit(player.national_dex, 1)));
    write_u16(profile + at.profile.coins, player.coins);
    write_u16(profile + at.profile.hours, player.hours);
    write_u8(profile + at.profile.minutes, player.minutes);
    write_u8(profile + at.profile.seconds, player.seconds);

    write_u8(save_block(at.save.poketch.id), player.poketch ? 1 : 0);
    set_flag((uint16_t)at.flags.bag_flag, player.has_bag);
    set_var((uint16_t)at.flags.starter_var, player.starter);

    const uint32_t saved = save_block(at.save.field.id);
    write_u32(saved + at.field_save.location + at.location.map, player.place.map);
    write_u32(saved + at.field_save.location + at.location.x, (uint32_t)player.place.x);
    write_u32(saved + at.field_save.location + at.location.z, (uint32_t)player.place.z);
    write_u32(saved + at.field_save.location + at.location.facing, (uint32_t)player.facing);
    write_u16(saved + at.field_save.cycling_gear, player.fast_gear ? 1 : 0);
    write_u16(saved + at.field_save.running_shoes, player.running_shoes ? 1 : 0);
    write_u32(saved + at.field_save.avatar, (uint32_t)player.avatar);
    write_u16(saved + at.field_save.safari_steps, player.safari_steps);
    write_u16(saved + at.field_save.safari_balls, player.safari_balls);
    write_u16(saved + at.field_save.heal_spot, 0);
    for (size_t c = 0; c < at.heal_spots.size(); c++){
        const HealSpot& spot = at.heal_spots[c];
        if (Place{spot.map, spot.x, spot.z} == player.heal_spot){
            write_u16(saved + at.field_save.heal_spot, (uint16_t)(c + 1));
            break;
        }
    }

    //  The object of the player is the first of the list, which other calls fill.
    const uint32_t object = place("objects", MAX_OBJECTS * at.object.bytes);
    std::fill_n(m_ram.begin() + (ptrdiff_t)(object - DsConsole::RAM_ADDRESS), at.object.bytes, (uint8_t)0);
    write_u32(object + at.object.status,
        bit(true, 0) | bit(player.moving, 1)
    );
    write_u32(object + at.object.id, MapObject::PLAYER);
    write_u32(object + at.object.map, player.place.map);
    write_u32(object + at.object.graphics, player.gender == 0 ? 0 : 97);
    write_u32(object + at.object.facing, (uint32_t)player.facing);
    write_u32(object + at.object.x, (uint32_t)player.place.x);
    write_u32(object + at.object.z, (uint32_t)player.place.z);
    write_u32(object + at.object.height, to_fixed_point(player.height));
    write_u16(object + at.object.tile, player.tile);

    const uint32_t avatar = fresh("avatar", at.avatar.bytes);
    write_u32(avatar + at.avatar.motion, (uint32_t)player.motion);
    write_u32(avatar + at.avatar.avatar, (uint32_t)player.avatar);
    write_u32(avatar + at.avatar.gender, player.gender);
    write_u32(avatar + at.avatar.object, object);
}

void PretendMemory::set_flag(uint16_t id, bool value){
    const Gen4Layout& at = *m_layout;
    uint32_t byte = 0;
    uint32_t index = id;
    if (id >= 0x4000 && id < 0x4000 + at.flags.temporary_flags){
        index = id - 0x4000u;
        byte = at.statics.temporary_flags + index / 8;
    }else if (id < at.flags.flag_count){
        byte = save_block(at.save.flags.id) + at.flags.flags + index / 8;
    }else{
        throw std::out_of_range("No such flag: " + std::to_string(id));
    }
    const uint8_t old_value = m_ram.at(byte - DsConsole::RAM_ADDRESS);
    const uint8_t mask = (uint8_t)(1 << (index % 8));
    write_u8(byte, value ? (uint8_t)(old_value | mask) : (uint8_t)(old_value & ~mask));
}
void PretendMemory::set_var(uint16_t id, uint16_t value){
    const Gen4Layout& at = *m_layout;
    if (id < 0x4000 || id >= 0x4000 + at.flags.var_count){
        throw std::out_of_range("No such variable: " + std::to_string(id));
    }
    write_u16(save_block(at.save.flags.id) + at.flags.vars + (id - 0x4000u) * 2, value);
}
void PretendMemory::set_trainer_defeated(uint16_t trainer, bool value){
    set_flag((uint16_t)(m_layout->flags.trainers + trainer), value);
}

void PretendMemory::set_drawn_door(const std::optional<DrawnDoor>& door){
    const Gen4Layout& at = *m_layout;
    if (at.map_puzzle.dark_rooms == Gen4Layout::NOT_THERE){
        return;
    }
    const uint32_t block = save_block(at.save.misc.id);
    const DrawnDoor value = door.value_or(DrawnDoor());
    write_u32(block + at.map_puzzle.id, door ? at.map_puzzle.dark_rooms : 0);
    write_u16(block + at.map_puzzle.drawn, door ? 1 : 0);
    write_u16(block + at.map_puzzle.door, (uint16_t)value.door);
    write_u16(block + at.map_puzzle.mark_x, (uint16_t)value.mark_x);
    write_u16(block + at.map_puzzle.mark_z, (uint16_t)value.mark_z);
}

std::vector<uint8_t> PretendMemory::encode_pokemon(const Pokemon& pokemon, bool in_party){
    std::vector<uint8_t> data(in_party ? 0xEC : 0x88, (uint8_t)0);
    auto put16 = [&data](size_t place, uint32_t value){
        data[place] = (uint8_t)value;
        data[place + 1] = (uint8_t)(value >> 8);
    };
    auto put32 = [&put16](size_t place, uint32_t value){
        put16(place, value & 0xffff);
        put16(place + 2, value >> 16);
    };

    const std::array<uint8_t, 4> places = gen4_block_places(pokemon.personality);
    const size_t growth = 8 + (size_t)places[0] * 0x20;
    const size_t attacks = 8 + (size_t)places[1] * 0x20;
    const size_t name = 8 + (size_t)places[2] * 0x20;
    put16(growth, pokemon.species);
    put16(growth + 2, pokemon.item);
    put32(growth + 4, pokemon.trainer_id);
    put32(growth + 8, pokemon.experience);
    data[growth + 0x0C] = pokemon.friendship;
    data[growth + 0x0D] = pokemon.ability;
    for (size_t c = 0; c < 4; c++){
        put16(attacks + c * 2, pokemon.moves[c].id);
        data[attacks + 8 + c] = pokemon.moves[c].pp;
        data[attacks + 0x0C + c] = pokemon.moves[c].pp_ups;
    }
    uint32_t ivs = bit(pokemon.egg, 30);
    for (size_t c = 0; c < 6; c++){
        ivs |= (pokemon.ivs[c] & 31u) << (c * 5);
    }
    put32(attacks + 0x10, ivs);
    data[attacks + 0x18] = (uint8_t)((pokemon.gender << 1) | (pokemon.form << 3));
    const std::vector<uint16_t> letters = encode_text(pokemon.nickname);
    for (size_t c = 0; c < 11; c++){
        put16(name + c * 2, c < letters.size() && c < 10 ? letters[c] : 0xffffu);
    }

    uint32_t checksum = 0;
    for (size_t c = 8; c < 0x88; c += 2){
        checksum += (uint32_t)(data[c] | (data[c + 1] << 8));
    }
    put32(0, pokemon.personality);
    put16(6, checksum & 0xffff);
    gen4_crypt(data.data() + 8, 0x80, checksum & 0xffff);

    if (in_party){
        put32(0x88, pokemon.status);
        data[0x8C] = pokemon.level;
        put16(0x8E, pokemon.hp);
        put16(0x90, pokemon.max_hp);
        for (size_t c = 0; c < 5; c++){
            put16(0x92 + c * 2, pokemon.stats[c]);
        }
        gen4_crypt(data.data() + 0x88, 0x64, pokemon.personality);
    }
    return data;
}

void PretendMemory::write_party(uint32_t address, const std::vector<Pokemon>& party){
    const Gen4Layout& at = *m_layout;
    write_u32(address + at.party.capacity, 6);
    write_u32(address + at.party.count, (uint32_t)std::min<size_t>(party.size(), 6));
    for (uint32_t c = 0; c < 6; c++){
        const std::vector<uint8_t> data = encode_pokemon(c < party.size() ? party[c] : Pokemon(), true);
        std::copy(data.begin(), data.end(), m_ram.begin() + (ptrdiff_t)(address + at.party.pokemon + c * at.party.pokemon_bytes - DsConsole::RAM_ADDRESS));
    }
}
void PretendMemory::set_party(const std::vector<Pokemon>& party){
    write_party(save_block(m_layout->save.party.id), party);
}

void PretendMemory::set_bag(const Bag& bag){
    const Gen4Layout& at = *m_layout;
    const uint32_t block = save_block(at.save.bag.id);
    for (size_t pocket = 0; pocket < bag.pockets.size(); pocket++){
        for (uint32_t c = 0; c < at.bag.room[pocket]; c++){
            const ItemStack stack = c < bag.pockets[pocket].size() ? bag.pockets[pocket][c] : ItemStack();
            write_u16(block + at.bag.place[pocket] + c * 4, stack.item);
            write_u16(block + at.bag.place[pocket] + c * 4 + 2, stack.count);
        }
    }
    write_u32(block + at.bag.registered, bag.registered);
}

void PretendMemory::set_boxed_pokemon(const std::vector<Pokemon>& pokemon){
    const Gen4Layout& at = *m_layout;
    const uint32_t block = save_block(at.save.boxes.id);
    for (uint32_t c = 0; c < at.boxes.boxes * 30; c++){
        const std::vector<uint8_t> data = encode_pokemon(c < pokemon.size() ? pokemon[c] : Pokemon(), false);
        std::copy(data.begin(), data.end(), m_ram.begin() + (ptrdiff_t)(block + at.boxes.pokemon + c * at.party.boxed_bytes - DsConsole::RAM_ADDRESS));
    }
}


void PretendMemory::set_save_info(const SaveInfo& info){
    const Gen4Layout& at = *m_layout;
    const uint32_t save = place("save", at.save.bytes);
    write_u32(save + at.save.exists, info.exists ? 1 : 0);
    write_u32(save + at.save.new_game, info.new_game ? 1 : 0);
    write_u32(save + at.save.count, info.count);
}



//
//  Buttons, fades, texts, tasks
//

void PretendMemory::set_frame(const UiFrame& frame){
    const Gen4Layout& at = *m_layout;
    const uint32_t sys = at.statics.system;
    write_u32(sys + at.system.loops, frame.loops);
    write_u32(sys + at.system.held, frame.held);
    write_u32(sys + at.system.pressed, frame.pressed);
    write_u16(sys + at.system.touch_held, frame.touching ? 1 : 0);
    write_u16(sys + at.system.touch_x, frame.touch_x);
    write_u16(sys + at.system.touch_y, frame.touch_y);
    write_u16(at.statics.fade + at.fade.active, frame.fade_running ? 1 : 0);
    write_u8(at.statics.text_flags, (uint8_t)bit(frame.text_goes_on_by_itself, 2));

    auto put_printer = [this, &at](uint32_t index, bool active, uint8_t state){
        const std::string number = std::to_string(index);
        const uint32_t printer = fresh("printer " + number, at.text_printer.bytes);
        const uint32_t task = fresh("printer task " + number, at.system_task.bytes);
        write_u8(printer + at.text_printer.active, 1);
        write_u8(printer + at.text_printer.state, state);
        write_u32(task + at.system_task.data, printer);
        write_u32(at.statics.text_printers + index * 4, active ? task : 0);
    };
    put_printer(0, frame.text_printing, 0);
    put_printer(1, frame.text_waits_for_button, 2);
}

void PretendMemory::set_task(uint32_t function, uint32_t data){
    m_tasks[function] = data;
    write_tasks();
}
void PretendMemory::write_tasks(){
    const Gen4Layout& at = *m_layout;
    const uint32_t list = fresh("tasks", at.task_list.bytes);
    write_u32(at.statics.system + at.system.tasks, list);
    const uint32_t first = list + at.task_list.first;
    write_u32(first + at.system_task.list, list);
    uint32_t last = first;
    uint32_t index = 0;
    for (const auto& [function, data] : m_tasks){
        const uint32_t task = fresh("task " + std::to_string(index++), at.system_task.bytes);
        write_u32(task + at.system_task.list, list);
        write_u32(task + at.system_task.function, pointer_to(function));
        write_u32(task + at.system_task.data, data);
        write_u32(last + at.system_task.next, task);
        last = task;
    }
    write_u32(last + at.system_task.next, first);
}
//  The questions of a battle, and an evolution. The menus of scripts go with
//  the script.
void PretendMemory::remove_screen_tasks(){
    const auto& functions = m_layout->functions;
    const uint32_t screens[] = {
        functions.evolution, functions.battle_command, functions.battle_moves, functions.battle_target,
        functions.battle_yes_no, functions.battle_bag, functions.battle_party, functions.battle_experience,
        functions.battle_catch,
    };
    for (uint32_t function : screens){
        m_tasks.erase(function);
    }
    write_tasks();
}



//
//  Applications
//

void PretendMemory::write_manager(uint32_t manager, Scene scene, uint32_t state, bool running, uint32_t data, uint32_t arguments){
    const Gen4Layout& at = *m_layout;
    uint32_t function = 0x02000000;     //  no screen that is known
    uint32_t overlay = ApplicationEntry::NO_OVERLAY;
    if (scene == Scene::FIELD){
        function = at.functions.field_map;
        overlay = 5;
    }
    for (const ApplicationEntry& entry : at.applications){
        if (entry.scene == scene){
            function = entry.function;
            overlay = entry.overlay == ApplicationEntry::ANY_OVERLAY ? ApplicationEntry::NO_OVERLAY : entry.overlay;
            break;
        }
    }
    write_u32(manager + at.manager.init, pointer_to(function));
    write_u32(manager + at.manager.overlay, overlay);
    write_u32(manager + at.manager.phase, running ? 2 : 1);
    write_u32(manager + at.manager.state, state);
    write_u32(manager + at.manager.arguments, arguments);
    write_u32(manager + at.manager.data, data);
}

//  The field, on which all the screens of the story but the first few stand.
//  It has either its map or a child, never both.
void PretendMemory::write_field(uint32_t map, uint32_t child){
    const Gen4Layout& at = *m_layout;
    const uint32_t field = fresh("field", at.field.bytes);
    const uint32_t processes = fresh("processes", at.processes.bytes);
    const uint32_t manager = fresh("field application", at.manager.bytes);
    write_u32(manager + at.manager.init, pointer_to(at.functions.continue_field));
    write_u32(manager + at.manager.overlay, ApplicationEntry::NO_OVERLAY);
    write_u32(manager + at.manager.phase, 2);
    write_u32(manager + at.manager.data, field);
    write_u32(at.statics.application + at.application.overlay, ApplicationEntry::NO_OVERLAY);
    write_u32(at.statics.application + at.application.current, manager);
    write_u32(at.statics.field_system, field);

    write_u32(processes + at.processes.map, map);
    write_u32(processes + at.processes.child, child);
    write_u32(processes + at.processes.pause, m_field.paused ? 1 : 0);
    write_u32(field + at.field.processes, processes);
    write_u32(field + at.field.save, place("save", at.save.bytes));
    write_u32(field + at.field.location, save_block(at.save.field.id) + at.field_save.location);
    write_u32(field + at.field.running, map != 0 && m_field.loaded ? 1 : 0);
    write_u32(field + at.field.map_type, m_field.map_type);
    write_u32(field + at.field.avatar, place("avatar", at.avatar.bytes));

    const uint32_t objects = fresh("object manager", at.objects.bytes);
    write_u32(objects + at.objects.room, MAX_OBJECTS);
    write_u32(objects + at.objects.list, place("objects", MAX_OBJECTS * at.object.bytes));
    write_u32(field + at.field.objects, objects);
    if (m_has_map){
        write_u32(field + at.field.land, place("land", at.land.bytes));
        write_u32(field + at.field.matrix, place("matrix", at.matrix.bytes));
    }

    //  What goes on, from the inside out.
    uint32_t link = field + at.field.task;
    for (size_t c = 0; c < m_field.tasks.size(); c++){
        const FieldTask kind = m_field.tasks[c];
        const uint32_t task = fresh("field task " + std::to_string(c), at.field_task.bytes);
        uint32_t function = 0x02000000;
        for (const FieldTaskEntry& entry : at.field_tasks){
            if (entry.task == kind){
                function = entry.function;
                break;
            }
        }
        write_u32(task + at.field_task.function, pointer_to(function));
        if (kind == FieldTask::SCRIPT){
            write_u32(task + at.field_task.data, place("script", at.script.bytes));
        }else if (kind == FieldTask::START_MENU){
            write_u32(task + at.field_task.data, place("start menu", at.start_menu.bytes));
        }else if (kind == FieldTask::SHOP){
            write_u32(task + at.field_task.data, place("shop", at.shop.bytes));
        }
        write_u32(link, task);
        link = task + at.field_task.outer;
    }
}

void PretendMemory::open(Scene scene, uint32_t state, bool running, uint32_t data, uint32_t arguments){
    const Gen4Layout& at = *m_layout;
    remove_screen_tasks();
    const uint32_t manager = fresh("screen", at.manager.bytes);
    write_manager(manager, scene, state, running, data, arguments);

    switch (scene){
    case Scene::UNKNOWN:
    case Scene::LOADING:
        write_u32(at.statics.application + at.application.current, 0);
        break;
    case Scene::OPENING:
    case Scene::TITLE:
    case Scene::MAIN_MENU:
    case Scene::ROWAN_INTRO:
    case Scene::ROWAN_INTRO_TV:{
        //  Before the field there is nothing below them, and their overlay is
        //  written beside the application.
        const uint32_t overlay = manager + at.manager.overlay;
        write_u32(at.statics.application + at.application.overlay, GameMemory(m_ram.data(), m_ram.size()).read_u32(overlay));
        write_u32(overlay, ApplicationEntry::NO_OVERLAY);
        write_u32(at.statics.application + at.application.current, manager);
        break;
    }
    case Scene::FIELD:
        write_field(manager, 0);
        break;
    default:
        write_field(0, manager);
        break;
    }
}

void PretendMemory::show(Scene scene, uint32_t state, bool running){
    if (scene == Scene::EVOLUTION){
        show(EvolutionState());
        return;
    }
    open(scene, state, running, 0, 0);
}

void PretendMemory::show_field(const FieldState& field){
    m_field = field;
    open(Scene::FIELD, 0, field.loaded, 0, 0);
}

void PretendMemory::set_objects(const std::vector<MapObject>& objects){
    const Gen4Layout& at = *m_layout;
    const uint32_t list = place("objects", MAX_OBJECTS * at.object.bytes);
    uint32_t index = 1;
    for (const MapObject& object : objects){
        if (object.id == MapObject::PLAYER || index >= MAX_OBJECTS){
            continue;
        }
        const uint32_t to = list + index * at.object.bytes;
        index++;
        write_u32(to + at.object.status, bit(true, 0) | bit(object.moving, 1) | bit(object.hidden, 9));
        write_u32(to + at.object.id, object.id);
        write_u32(to + at.object.map, object.map);
        write_u32(to + at.object.graphics, object.graphics);
        write_u32(to + at.object.movement, object.movement);
        write_u32(to + at.object.trainer_type, object.trainer_type);
        write_u32(to + at.object.flag, object.flag);
        write_u32(to + at.object.script, object.script);
        write_u32(to + at.object.facing, (uint32_t)object.facing);
        write_u32(to + at.object.data, (uint32_t)object.sight);
        write_u32(to + at.object.x, (uint32_t)object.x);
        write_u32(to + at.object.z, (uint32_t)object.z);
        write_u32(to + at.object.height, to_fixed_point(object.height));
    }
    for (; index < MAX_OBJECTS; index++){
        write_u32(list + index * at.object.bytes + at.object.status, 0);
    }
}

void PretendMemory::set_map(
    const MapGrid& grid, int x, int z,
    const std::function<Tile(int x, int z)>& tile,
    const std::function<double(int x, int z)>& height,
    const std::function<double(int x, int z)>& slope
){
    const Gen4Layout& at = *m_layout;
    m_has_map = true;
    const uint32_t matrix = fresh("matrix", at.matrix.bytes);
    write_u8(matrix + at.matrix.width, (uint8_t)grid.width);
    write_u8(matrix + at.matrix.height, (uint8_t)grid.height);
    write_u8(matrix + at.matrix.id, grid.id);
    for (uint32_t c = 0; c < grid.maps.size() && c < at.matrix.room; c++){
        write_u16(matrix + at.matrix.headers + c * 2, grid.maps[c]);
    }

    const uint32_t land = fresh("land", at.land.bytes);
    write_u32(land + at.land.width, (uint32_t)grid.width);
    write_u32(land + at.land.height, (uint32_t)grid.height);
    //  The piece with the player and the three that are closest to him.
    const int first_x = (x + 16) / 32 - 1;
    const int first_z = (z + 16) / 32 - 1;
    for (int c = 0; c < 4; c++){
        const int block_x = first_x + c % 2;
        const int block_z = first_z + c / 2;
        if (block_x < 0 || block_x >= grid.width || block_z < 0 || block_z >= grid.height){
            continue;
        }
        const std::string number = std::to_string(c);
        const uint32_t map = fresh("map " + number, at.loaded_map.bytes);
        write_u32(land + at.land.maps + (uint32_t)c * 4, map);
        write_u32(map + at.loaded_map.valid, 1);
        write_u32(map + at.loaded_map.index, (uint32_t)(block_z * grid.width + block_x));
        for (int cell = 0; cell < 1024; cell++){
            const Tile here = tile(block_x * 32 + cell % 32, block_z * 32 + cell / 32);
            write_u16(map + at.loaded_map.tiles + (uint32_t)cell * 2, (uint16_t)(here.behaviour | (here.blocked ? 0x8000 : 0)));
        }

        const OfTile height_at = [&](int column, int row){
            return height ? height(block_x * 32 + column, block_z * 32 + row) : 0.;
        };
        const OfTile slope_at = [&](int column, int row){
            return slope ? slope(block_x * 32 + column, block_z * 32 + row) : 0.;
        };
        write_u32(
            map + at.loaded_map.heights,
            at.triangles.used ? write_triangles(number, height_at, slope_at) : write_plates(number, height_at, slope_at)
        );
    }
}

//  A strip for each row of tiles, and in it a plate for each piece of the same
//  height and slope.
uint32_t PretendMemory::write_plates(const std::string& number, const OfTile& height_at, const OfTile& slope_at){
    const Gen4Layout& at = *m_layout;
    const uint32_t floor = fresh("floor " + number, at.heights.bytes);
    const uint32_t plates = fresh("plates " + number, 1024 * 8);
    const uint32_t constants = fresh("constants " + number, 1024 * 4);
    const uint32_t strips = fresh("strips " + number, 32 * 8);
    const uint32_t access = fresh("access " + number, 1024 * 2);
    const uint32_t points = fresh("points " + number, 2048 * 8);
    const uint32_t normals = fresh("normals " + number, 1024 * 12);
    write_u32(floor + at.heights.plates, plates);
    write_u32(floor + at.heights.constants, constants);
    write_u32(floor + at.heights.strips, strips);
    write_u32(floor + at.heights.access, access);
    write_u32(floor + at.heights.points, points);
    write_u32(floor + at.heights.normals, normals);
    write_u32(floor + at.heights.loaded, 1);
    write_u32(floor + at.heights.strip_count, 32);
    uint32_t plate = 0;
    for (int row = 0; row < 32; row++){
        const uint32_t strip = strips + (uint32_t)row * 8;
        const uint32_t start = plate;
        for (int column = 0; column < 32;){
            const double level = height_at(column, row);
            const double rises = slope_at(column, row);
            int end = column + 1;
            while (end < 32 && height_at(end, row) == level && slope_at(end, row) == rises){
                end++;
            }
            write_u32(points + plate * 16, to_fixed_point(column * 16 - 256));
            write_u32(points + plate * 16 + 4, to_fixed_point(row * 16 - 256));
            write_u32(points + plate * 16 + 8, to_fixed_point(end * 16 - 256));
            write_u32(points + plate * 16 + 12, to_fixed_point(row * 16 - 240));
            write_u16(plates + plate * 8, (uint16_t)(plate * 2));
            write_u16(plates + plate * 8 + 2, (uint16_t)(plate * 2 + 1));
            write_u16(plates + plate * 8 + 4, (uint16_t)plate);
            write_u16(plates + plate * 8 + 6, (uint16_t)plate);
            write_u32(normals + plate * 12 + 4, to_fixed_point(1));
            write_u32(normals + plate * 12 + 8, to_fixed_point(-rises / 16));
            write_u32(constants + plate * 4, to_fixed_point(-level + rises / 16 * (row * 16 - 248)));
            write_u16(access + plate * 2, (uint16_t)plate);
            plate++;
            column = end;
        }
        write_u32(strip, to_fixed_point(row * 16 - 240));
        write_u16(strip + 4, (uint16_t)(plate - start));
        write_u16(strip + 6, (uint16_t)start);
    }
    return floor;
}

//  Four cells of 16 x 16 tiles, in each of them a strip for each row, and in it
//  two triangles for each piece of the same height and slope.
uint32_t PretendMemory::write_triangles(const std::string& number, const OfTile& height_at, const OfTile& slope_at){
    const Gen4Layout& at = *m_layout;
    const uint32_t floor = fresh("floor " + number, at.triangles.bytes);
    const uint32_t grid = fresh("grid " + number, at.triangles.grid_bytes);
    const uint32_t plates = fresh("plates " + number, 2048 * 12);
    const uint32_t cells = fresh("cells " + number, 4 * 4);
    const uint32_t strips = fresh("strips " + number, 4 * 16 * 10);
    const uint32_t access = fresh("access " + number, 2048 * 2);
    const uint32_t points = fresh("points " + number, 4096 * 12);
    const uint32_t normals = fresh("normals " + number, 1024 * 12);
    write_u32(floor + at.triangles.grid, grid);
    write_u32(floor + at.triangles.plates, plates);
    write_u32(floor + at.triangles.cells, cells);
    write_u32(floor + at.triangles.strips, strips);
    write_u32(floor + at.triangles.access, access);
    write_u32(floor + at.triangles.points, points);
    write_u32(floor + at.triangles.normals, normals);
    write_u32(floor + at.triangles.loaded, 1);
    write_u16(grid + at.triangles.columns, 2);
    write_u16(grid + at.triangles.rows, 2);
    write_u32(grid + at.triangles.min_x, to_fixed_point(-256));
    write_u32(grid + at.triangles.min_z, to_fixed_point(-256));
    write_u32(grid + at.triangles.cell_x, to_fixed_point(256));
    write_u32(grid + at.triangles.cell_z, to_fixed_point(256));
    uint32_t piece = 0;
    uint32_t strip = 0;
    for (int cell = 0; cell < 4; cell++){
        const int west = cell % 2 * 16;
        const int north = cell / 2 * 16;
        write_u16(cells + (uint32_t)cell * 4, 16);
        write_u16(cells + (uint32_t)cell * 4 + 2, (uint16_t)strip);
        for (int row = north; row < north + 16; row++, strip++){
            const uint32_t start = piece;
            for (int column = west; column < west + 16;){
                const double level = height_at(column, row);
                const double rises = slope_at(column, row);
                int end = column + 1;
                while (end < west + 16 && height_at(end, row) == level && slope_at(end, row) == rises){
                    end++;
                }
                for (uint32_t corner = 0; corner < 4; corner++){
                    const uint32_t point = points + (piece * 4 + corner) * 12;
                    write_u32(point, to_fixed_point((corner % 2 == 0 ? column : end) * 16 - 256));
                    write_u32(point + 8, to_fixed_point((corner < 2 ? row : row + 1) * 16 - 256));
                }
                const uint32_t corners[2][3] = {{0, 2, 1}, {3, 1, 2}};
                for (uint32_t half = 0; half < 2; half++){
                    const uint32_t plate = plates + (piece * 2 + half) * 12;
                    for (uint32_t corner = 0; corner < 3; corner++){
                        write_u16(plate + corner * 2, (uint16_t)(piece * 4 + corners[half][corner]));
                    }
                    write_u16(plate + 6, (uint16_t)piece);
                    write_u32(plate + 8, to_fixed_point(-level + rises / 16 * (row * 16 - 248)));
                    write_u16(access + (piece * 2 + half) * 2, (uint16_t)(piece * 2 + half));
                }
                write_u32(normals + piece * 12 + 4, to_fixed_point(1));
                write_u32(normals + piece * 12 + 8, to_fixed_point(-rises / 16));
                piece++;
                column = end;
            }
            write_u16(strips + strip * 10, (uint16_t)((piece - start) * 2));
            write_u32(strips + strip * 10 + 2, to_fixed_point(row * 16 - 240));
            write_u32(strips + strip * 10 + 6, start * 2);
        }
    }
    return floor;
}



//
//  Menus and scripts
//

uint32_t PretendMemory::write_menu(const std::string& name, const MenuState& menu){
    const Gen4Layout& at = *m_layout;
    const uint32_t to = fresh(name, at.menu.bytes);
    const uint32_t choices = fresh(name + ", choices", 64 * 8);
    const uint32_t count = (uint32_t)std::min<size_t>(menu.values.size(), 64);
    for (uint32_t c = 0; c < count; c++){
        write_u32(choices + c * 8 + 4, (uint32_t)menu.values[c]);
    }
    write_u32(to + at.menu.choices, choices);
    write_u8(to + at.menu.columns, (uint8_t)menu.columns);
    write_u8(to + at.menu.rows, (uint8_t)(count / (uint32_t)menu.columns));
    write_u8(to + at.menu.bits, menu.wraps ? 1 << 6 : 0);
    write_u32(to + at.menu.cancel_keys, menu.cancel_with_b ? BUTTON_B : BUTTON_NONE);
    write_u8(to + at.menu.cursor, (uint8_t)menu.cursor);
    return to;
}
uint32_t PretendMemory::write_list(const std::string& name, const MenuState& menu){
    const Gen4Layout& at = *m_layout;
    const uint32_t to = fresh(name, at.list_menu.bytes);
    const uint32_t choices = fresh(name + ", choices", 256 * 8);
    const uint32_t count = (uint32_t)std::min<size_t>(menu.values.size(), 256);
    for (uint32_t c = 0; c < count; c++){
        write_u32(choices + c * 8 + 4, (uint32_t)menu.values[c]);
    }
    write_u32(to + at.list_menu.choices, choices);
    write_u16(to + at.list_menu.count, (uint16_t)count);
    write_u16(to + at.list_menu.rows, (uint16_t)menu.visible);
    write_u16(to + at.list_menu.bits, (uint16_t)(menu.pager << 7));
    write_u16(to + at.list_menu.scroll, (uint16_t)menu.scroll);
    write_u16(to + at.list_menu.cursor, (uint16_t)menu.cursor);
    return to;
}

void PretendMemory::write_script_context(const std::string& name, uint32_t context, ScriptWait wait, uint32_t function, uint32_t position){
    const Gen4Layout& at = *m_layout;
    //  Of the script only the last commands are there.
    const uint32_t now = fresh(name + ", commands", 24) + 16;
    write_u8(context + at.context.state, wait == ScriptWait::NONE ? 1 : 2);
    write_u32(context + at.context.scripts, now - position);
    write_u32(context + at.context.position, now);
    if (wait == ScriptWait::NONE){
        return;
    }
    //  The function that was asked for, when it is one of this kind.
    uint32_t first = 0;
    bool known = false;
    for (const ScriptWaitEntry& entry : at.script_waits){
        if (entry.wait == wait){
            first = first == 0 ? entry.function : first;
            known = known || entry.function == function;
        }
    }
    write_u32(context + at.context.wait, pointer_to(known || first == 0 ? function : first));
}

void PretendMemory::write_script_text(const std::string& name, uint32_t context, ScriptWait wait, uint16_t bank, int message){
    const Gen4Layout& at = *m_layout;
    const uint32_t texts = fresh(name + ", texts", at.context.texts_bank + 2);
    write_u16(texts + at.context.texts_bank, bank);
    write_u32(context + at.context.texts, texts);

    uint32_t end = GameMemory(m_ram.data(), m_ram.size()).read_u32(context + at.context.position);
    if (wait == ScriptWait::YES_NO){
        end -= 4;
        write_u16(end, at.context.ask_yes_no);
        write_u16(end + 2, (uint16_t)at.script.result);
    }
    if (message >= 0){
        write_u8(end - 3, (uint8_t)at.context.show_text);
        write_u8(end - 2, (uint8_t)(at.context.show_text >> 8));
        write_u8(end - 1, (uint8_t)message);
    }
}
void PretendMemory::set_script(const ScriptState& script){
    const Gen4Layout& at = *m_layout;
    const uint32_t to = fresh("script", at.script.bytes);
    write_u32(to + at.script.magic, at.script.magic_number);
    write_u16(to + at.script.script, script.id);
    write_u8(to + at.script.message_open, script.message_open ? 1 : 0);
    write_u8(to + at.script.sub_context, script.has_sub_script ? 1 : 0);
    write_u16(to + at.script.vars + (at.script.result - 0x8000) * 2, script.result);
    write_u16(to + at.script.vars + (at.script.last_talked - 0x8000) * 2, script.last_talked);
    for (uint32_t c = 0; c < 2; c++){
        write_u32(to + at.script.trainers + c * at.script.trainer_bytes + at.script.trainer_id, script.trainers[c]);
    }
    if (script.target != 0){
        const uint32_t object = fresh("script target", at.object.bytes);
        write_u32(object + at.object.id, script.target);
        write_u32(to + at.script.target, object);
    }

    const uint32_t context = fresh("script context", at.context.bytes);
    write_script_context("script context", context, script.wait, script.wait_function, script.position);
    write_u32(to + at.script.contexts, context);
    if (script.has_sub_script){
        const uint32_t second = fresh("second script context", at.context.bytes);
        write_script_context("second script context", second, script.sub_wait, script.wait_function, script.sub_position);
        write_u32(to + at.script.contexts + 4, second);
        if (script.wait == ScriptWait::NONE || script.wait == ScriptWait::SUB_CONTEXT){
            write_script_text("second script context", second, script.sub_wait, script.bank, script.message);
        }
    }
    if (!script.has_sub_script || (script.wait != ScriptWait::NONE && script.wait != ScriptWait::SUB_CONTEXT)){
        write_script_text("script context", context, script.wait, script.bank, script.message);
    }

    m_tasks.erase(at.functions.script_menu);
    m_tasks.erase(at.functions.script_list);
    m_tasks.erase(at.functions.tutor_list);
    if (script.menu && script.asks() == ScriptWait::YES_NO){
        write_u32(to + at.script.yes_no, write_menu("script yes/no", *script.menu));
    }else if (script.menu && script.wait_function == at.functions.tutor_wait){
        const uint32_t manager = fresh("tutor list", at.tutor_list.bytes);
        write_u8(manager + at.tutor_list.bits, script.menu->cancel_with_b ? 1 : 0);
        write_u8(manager + at.tutor_list.delay, script.menu->accepts_input ? 0 : 3);
        write_u32(manager + at.tutor_list.list, write_list("script list", *script.menu));
        m_tasks[at.functions.tutor_list] = manager;
    }else if (script.menu){
        const uint32_t manager = fresh("script menu manager", at.script_menu.bytes);
        write_u8(manager + at.script_menu.bits, script.menu->cancel_with_b ? 1 : 0);
        write_u8(manager + at.script_menu.delay, script.menu->accepts_input ? 0 : 3);
        if (script.menu->list){
            write_u32(manager + at.script_menu.list, write_list("script list", *script.menu));
            m_tasks[at.functions.script_list] = manager;
        }else{
            write_u32(manager + at.script_menu.menu, write_menu("script menu", *script.menu));
            m_tasks[at.functions.script_menu] = manager;
        }
    }
    write_tasks();
}

void PretendMemory::set_start_menu(const StartMenuState& menu){
    const Gen4Layout& at = *m_layout;
    const uint32_t to = fresh("start menu", at.start_menu.bytes);
    MenuState rows;
    for (uint32_t c = 0; c < menu.entries.size() && c < at.start_menu.max_entries; c++){
        write_u8(to + at.start_menu.entries + c, (uint8_t)menu.entries[c]);
        rows.values.emplace_back((int32_t)c);
    }
    rows.cursor = menu.cursor;
    rows.wraps = rows.values.size() >= 4;
    rows.cancel_with_b = true;
    write_u32(to + at.start_menu.menu, write_menu("start menu box", rows));
    write_u16(to + at.start_menu.cursor, (uint16_t)menu.cursor);
    write_u16(to + at.start_menu.state, menu.accepts_input ? 1 : 0);
}

void PretendMemory::set_shop(const ShopState& shop){
    const Gen4Layout& at = *m_layout;
    const uint32_t to = fresh("shop", at.shop.bytes);
    uint8_t state = 0;
    switch (shop.phase){
    case ShopPhase::BUSY:               state = 0; break;
    case ShopPhase::CHOOSE_ACTION:      state = 1; break;
    case ShopPhase::CHOOSE_ITEM:        state = 4; break;
    case ShopPhase::COUNT:              state = 6; break;
    case ShopPhase::PRINTING_CONFIRM:   state = 7; break;
    case ShopPhase::CONFIRM:            state = 8; break;
    case ShopPhase::MESSAGE:            state = 9; break;
    case ShopPhase::SELLING:            state = 16; break;
    case ShopPhase::GOODBYE:            state = 20; break;
    }
    write_u8(to + at.shop.state, state);
    write_u8(to + at.shop.kind, shop.kind);
    const uint32_t items = fresh("shop items", 256 * 2);
    const uint32_t count = (uint32_t)std::min<size_t>(shop.items.size(), 255);
    for (uint32_t c = 0; c < count; c++){
        write_u16(items + c * 2, shop.items[c]);
    }
    write_u32(to + at.shop.items, items);
    write_u8(to + at.shop.item_count, (uint8_t)count);
    if (shop.menu && shop.menu->list){
        write_u32(to + at.shop.list, write_list("shop list", *shop.menu));
    }else if (shop.menu){
        write_u32(to + at.shop.menu, write_menu("shop menu", *shop.menu));
    }
    write_u16(to + at.shop.item, shop.item);
    write_u16(to + at.shop.amount, (uint16_t)shop.count);
    write_u16(to + at.shop.amount_max, (uint16_t)shop.max_count);
    write_u32(to + at.shop.price, shop.price);
}



//
//  Screens
//

void PretendMemory::show(const BagMenuState& bag){
    const Gen4Layout& at = *m_layout;
    const uint32_t data = fresh("bag screen", at.bag_menu.bytes);
    const uint32_t context = fresh("bag screen, context", at.bag_menu.context_bytes);
    write_u32(data + at.bag_menu.context, context);
    write_u8(context + at.bag_menu.mode, (uint8_t)bag.mode);

    //  The pockets that the cursor goes round: the open one and the first others.
    const uint32_t save = save_block(at.save.bag.id);
    uint32_t index = 0;
    int others = 0;
    for (uint32_t type = 0; type < 8; type++){
        const bool open_pocket = type == (uint32_t)bag.pocket;
        if (!open_pocket && ++others >= bag.pocket_count){
            continue;
        }
        const uint32_t pocket = context + at.bag_menu.pockets + index * at.bag_menu.pocket_bytes;
        write_u32(pocket, save + at.bag.place[type]);
        write_u8(pocket + at.bag_menu.pocket_type, (uint8_t)type);
        if (open_pocket){
            write_u8(context + at.bag_menu.pocket, (uint8_t)index);
        }
        index++;
    }

    //  The list: an empty row, the items, "close", an empty row.
    const GameMemory memory(m_ram.data(), m_ram.size());
    const std::optional<Bag> contents = memory.bag();
    const int count = contents ? (int)(*contents)[bag.pocket].size() : 0;
    MenuState list;
    list.values.emplace_back(MenuState::HEADER);
    for (int c = 0; c < count; c++){
        list.values.emplace_back(c);
    }
    list.values.emplace_back(MenuState::CANCEL);
    list.values.emplace_back(MenuState::HEADER);
    const int row = bag.selected >= 0 && bag.selected < count ? bag.selected + 1 : count + 1;
    list.visible = 9;
    list.scroll = std::max(0, row - 4);
    list.cursor = row - list.scroll;
    write_u32(data + at.bag_menu.list, write_list("bag screen, list", list));

    uint32_t state = 0;
    switch (bag.phase){
    case BagPhase::BUSY:                state = 0; break;
    case BagPhase::CHOOSE_ITEM:         state = bag.mode == BagMode::GIVE ? 14 : bag.mode == BagMode::SELL ? 16 : 1; break;
    case BagPhase::MOVE_ITEM:           state = 3; break;
    case BagPhase::CHOOSE_ACTION:       state = 4; break;
    case BagPhase::THROW_AWAY_COUNT:    state = 7; break;
    case BagPhase::CONFIRM_THROW_AWAY:  state = 9; break;
    case BagPhase::MESSAGE:             state = 12; break;
    case BagPhase::USING_ITEM:          state = 13; break;
    case BagPhase::SELL_COUNT:          state = 18; break;
    case BagPhase::CONFIRM_SALE:        state = 20; break;
    }

    MenuState menu = bag.menu.value_or(MenuState());
    if (!bag.actions.empty()){
        menu.values.clear();
        for (BagAction action : bag.actions){
            uint32_t value = action == BagAction::CANCEL ? (uint32_t)MenuState::CANCEL : pointer_to(0x02000000);
            for (const BagActionEntry& entry : at.bag_actions){
                if (entry.action == action){
                    value = pointer_to(entry.function);
                }
            }
            menu.values.emplace_back((int32_t)value);
        }
    }
    if (!menu.values.empty()){
        write_u32(data + at.bag_menu.menu, write_menu("bag screen, menu", menu));
    }
    write_u16(data + at.bag_menu.count, (uint16_t)bag.count);
    write_u16(data + at.bag_menu.limit, (uint16_t)bag.max_count);
    open(Scene::BAG, state, true, data, context);
}

void PretendMemory::show(const PartyMenuState& party){
    const Gen4Layout& at = *m_layout;
    const uint32_t data = fresh("party screen", at.party_menu.bytes);
    const uint32_t arguments = fresh("party screen, arguments", at.party_menu.arguments_bytes);
    write_u32(data + at.party_menu.arguments, arguments);
    write_u32(arguments, save_block(at.save.party.id));
    write_u8(arguments + at.party_menu.mode, party.mode);
    write_u16(arguments + at.party_menu.item, party.item);
    write_u16(arguments + at.party_menu.move, party.move);
    write_u8(data + at.party_menu.cursor, (uint8_t)party.slot);
    write_u8(data + at.party_menu.target, (uint8_t)((party.target & 0x3F) | (party.cannot_cancel ? 0x80 : 0)));

    //  The first step of this kind in the game's table. 0: it waits for nobody.
    uint32_t state = 0;
    for (const PartyStepEntry& entry : at.party_steps){
        if (state == 0 && entry.phase == party.phase){
            state = entry.step;
        }
    }
    if (party.mode == 5 && (party.phase == PartyPhase::BUSY || party.phase == PartyPhase::MESSAGE)){
        //  An item at work, and then its text.
        write_u32(data + at.party_menu.callback, pointer_to(party.phase == PartyPhase::BUSY ? 0x02000000 : at.functions.party_message));
        state = at.party_menu.step_item;
    }
    if (party.phase == PartyPhase::YES_NO){
        state = party.question == PartyQuestion::SWAP_ITEMS ? at.party_menu.step_swap_items : at.party_menu.step_question;
    }
    if (party.phase == PartyPhase::YES_NO && (party.question == PartyQuestion::FORGET_MOVE || party.question == PartyQuestion::GIVE_UP_MOVE)){
        const uint32_t (&functions)[2] = party.question == PartyQuestion::FORGET_MOVE ? at.functions.party_forget : at.functions.party_give_up;
        write_u32(data + at.party_menu.if_yes, pointer_to(functions[party.mode == 6 || party.mode == 7 ? 1 : 0]));
    }
    MenuState menu = party.menu.value_or(MenuState());
    if (!party.actions.empty()){
        menu.values.clear();
        for (PartyAction action : party.actions){
            uint32_t value = action == PartyAction::CANCEL ? (uint32_t)MenuState::CANCEL : pointer_to(0x02000000);
            for (const PartyActionEntry& entry : at.party_actions){
                if (entry.action == action){
                    value = pointer_to(entry.function);
                }
            }
            menu.values.emplace_back((int32_t)value);
        }
    }
    if (!menu.values.empty()){
        write_u32(data + at.party_menu.menu, write_menu("party screen, menu", menu));
    }
    open(Scene::PARTY_MENU, state, true, data, arguments);
}

void PretendMemory::show(const OptionsState& options){
    const Gen4Layout& at = *m_layout;
    const uint32_t data = fresh("options screen", at.options.bytes);
    write_u32(data + at.options.state, options.accepts_input ? 2 : options.asks_to_save && at.options.asks_to_save ? 5 : 1);
    write_u32(data + at.options.cursor, (uint32_t)options.cursor << 2);
    uint32_t saved =
        (uint32_t)options.values[0] | ((uint32_t)options.values[1] << 4) | ((uint32_t)options.values[2] << 6) |
        ((uint32_t)options.values[3] << 7) | ((uint32_t)options.values[4] << 8) | ((uint32_t)options.values[5] << 10);
    if (options.changed){
        saved ^= 1;
    }
    write_u16(data + at.options.saved, (uint16_t)saved);
    for (uint32_t c = 0; c < 6; c++){
        write_u16(data + at.options.entries + at.options.rows[c] * at.options.entry_bytes + 2, options.values[c]);
    }
    open(Scene::OPTIONS, 0, true, data, 0);
}

void PretendMemory::show(const StarterState& starter){
    const Gen4Layout& at = *m_layout;
    const uint32_t data = fresh("starter screen", at.starter.bytes);
    write_u32(data + at.starter.cursor, (uint32_t)starter.cursor);
    write_u32(data + at.starter.phase, starter.phase == StarterPhase::CHOOSE ? 3 : starter.phase == StarterPhase::CONFIRM ? 4 : 0);
    write_u32(data + at.starter.step, starter.phase == StarterPhase::CHOOSE ? 8 : starter.phase == StarterPhase::CONFIRM ? 3 : 0);
    if (starter.menu){
        write_u32(data + at.starter.yes_no, write_menu("starter screen, menu", *starter.menu));
    }
    open(Scene::CHOOSE_STARTER, 0, true, data, 0);
}

void PretendMemory::show(const MainMenuState& menu){
    const Gen4Layout& at = *m_layout;
    const uint32_t data = fresh("main menu", at.main_menu.bytes);
    write_u32(data + at.main_menu.cursor, (uint32_t)menu.cursor);
    for (uint32_t c = 0; c < at.main_menu.option_count && c < menu.present.size(); c++){
        write_u32(data + at.main_menu.options + c * 4, menu.present[c] ? c + 1 : 0);
    }
    write_u32(data + at.main_menu.alert, menu.alert_open ? 18 : 15);
    open(Scene::MAIN_MENU, menu.confirms_new_game ? 6 : menu.accepts_input || menu.alert_open ? 5 : 1, true, data, 0);
}

void PretendMemory::show(const RowanIntroState& intro){
    const Gen4Layout& at = *m_layout;
    const uint32_t data = fresh("introduction", at.rowan.bytes);
    write_u32(data + at.rowan.state, intro.state);
    write_u32(data + at.rowan.gender, intro.gender);
    if (intro.menu){
        write_u32(data + at.rowan.list_state, 1);
        write_u32(data + at.rowan.list, write_list("introduction, list", *intro.menu));
    }
    open(Scene::ROWAN_INTRO, 0, true, data, 0);
}

void PretendMemory::show(const MoveTutorState& tutor){
    const Gen4Layout& at = *m_layout;
    const uint32_t data = fresh("move tutor", at.move_tutor.bytes);
    const uint32_t input = fresh("move tutor, input", at.move_tutor.data_bytes);
    const uint32_t moves = fresh("move tutor, moves", 256 * 2);
    write_u32(data + at.move_tutor.data, input);
    write_u32(input + at.move_tutor.moves, moves);
    const uint32_t count = (uint32_t)std::min<size_t>(tutor.moves.size(), 255);
    for (uint32_t c = 0; c < count; c++){
        write_u16(moves + c * 2, tutor.moves[c]);
    }
    write_u8(data + at.move_tutor.move_count, (uint8_t)count);
    uint32_t state = 0;
    switch (tutor.phase){
    case MoveTutorPhase::BUSY:          state = 0; break;
    case MoveTutorPhase::CHOOSE_MOVE:   state = 1; break;
    case MoveTutorPhase::YES_NO:        state = 4; break;
    case MoveTutorPhase::SUMMARY:       state = 11; break;
    }
    if (tutor.menu && tutor.menu->list){
        write_u32(data + at.move_tutor.list, write_list("move tutor, list", *tutor.menu));
    }else if (tutor.menu){
        write_u32(data + at.move_tutor.yes_no, write_menu("move tutor, menu", *tutor.menu));
    }
    open(Scene::MOVE_TUTOR, state, true, data, input);
}

void PretendMemory::show(const TownMapState& map){
    const Gen4Layout& at = *m_layout;
    const uint32_t data = fresh("town map", at.town_map.bytes);
    const uint32_t graphics = fresh("town map, graphics", at.town_map.graphics_bytes);
    write_u32(data + at.town_map.graphics, graphics);
    write_u8(data + at.town_map.mode, (uint8_t)map.mode);
    write_u32(data + at.town_map.map, map.map);
    write_u32(graphics + at.town_map.cursor_x, (uint32_t)map.cursor_x);
    write_u32(graphics + at.town_map.cursor_z, (uint32_t)map.cursor_z);
    open(Scene::TOWN_MAP, map.accepts_input ? 4 : 3, true, data, 0);
}

void PretendMemory::show(const NamingState& naming, Scene below){
    const Gen4Layout& at = *m_layout;
    const uint32_t data = fresh("naming screen", at.naming.bytes);
    write_u32(data + at.naming.type, (uint32_t)naming.kind);
    write_u32(data + at.naming.max_length, (uint32_t)naming.max_length);
    write_u32(data + at.naming.page, (uint32_t)naming.page);
    write_u32(data + at.naming.cursor_x, (uint32_t)naming.cursor_x);
    write_u32(data + at.naming.cursor_y, (uint32_t)naming.cursor_y);
    for (uint32_t y = 0; y < (uint32_t)NamingState::ROWS; y++){
        for (uint32_t x = 0; x < (uint32_t)NamingState::COLUMNS; x++){
            write_u16(data + at.naming.keys + (y * (uint32_t)NamingState::COLUMNS + x) * 2, naming.keys[y][x]);
        }
    }
    write_text(data + at.naming.text, naming.text, 32);
    write_u16(data + at.naming.length, (uint16_t)std::min<size_t>(encode_text(naming.text).size(), 32));
    write_u32(data + at.naming.state, naming.accepts_input ? 4 : 0);
    const uint32_t state = naming.accepts_input ? 2 : 0;

    if (below == Scene::FIELD){
        open(Scene::NAMING, state, true, data, 0);
        return;
    }
    const uint32_t manager = fresh("inner screen", at.manager.bytes);
    write_manager(manager, Scene::NAMING, state, true, data, 0);
    if (below == Scene::BATTLE){
        const uint32_t task = fresh("catching", at.ask.script_bytes);
        write_u32(task + at.ask.script_state, at.ask.naming);
        write_u32(task + at.ask.script_pointer, manager);
        remove_screen_tasks();
        set_task(at.functions.battle_catch, task);
    }else if (below == Scene::ROWAN_INTRO){
        write_u32(place("introduction", at.rowan.bytes) + at.rowan.naming, manager);
    }
}

void PretendMemory::show(const SummaryState& summary, Scene below){
    const Gen4Layout& at = *m_layout;
    const uint32_t data = fresh("summary", at.summary.bytes);
    const uint32_t arguments = fresh("summary, arguments", at.summary.arguments_bytes);
    write_u32(data + at.summary.arguments, arguments);
    write_u8(arguments + at.summary.mode, summary.selecting_move ? 2 : 0);
    write_u8(arguments + at.summary.pokemon, (uint8_t)summary.pokemon);
    write_u16(arguments + at.summary.move, summary.new_move);
    write_u8(data + at.summary.page, (uint8_t)summary.page);
    write_u8(data + at.summary.cursor, (uint8_t)summary.cursor);
    const uint32_t state = summary.message ? 10 : !summary.accepts_input ? 0 : summary.selecting_move ? 9 : 2;

    if (below == Scene::FIELD){
        open(Scene::SUMMARY, state, true, data, arguments);
        return;
    }
    const uint32_t manager = fresh("inner screen", at.manager.bytes);
    write_manager(manager, Scene::SUMMARY, state, true, data, arguments);
    if (below == Scene::EVOLUTION){
        write_u32(place("evolution", at.evolution.bytes) + at.evolution.summary, manager);
    }else if (below == Scene::MOVE_TUTOR){
        write_u32(place("move tutor", at.move_tutor.bytes) + at.move_tutor.summary, manager);
        write_u32(place("screen", at.manager.bytes) + at.manager.state, 11);
    }
}

void PretendMemory::show(const EvolutionState& evolution, Scene below){
    const Gen4Layout& at = *m_layout;
    const uint32_t data = fresh("evolution", at.evolution.bytes);
    write_u16(data + at.evolution.from, evolution.from);
    write_u16(data + at.evolution.into, evolution.into);
    write_u16(data + at.evolution.move, evolution.new_move);
    write_u32(data + at.evolution.bits, evolution.b_stops_it ? 1 : 0);
    uint8_t state = 0;
    switch (evolution.step){
    case EvolutionStep::BUSY:                   state = 10; break;
    case EvolutionStep::PRINTING:               state = 5; break;
    case EvolutionStep::ANIMATING:              state = 8; break;
    case EvolutionStep::LEARN_MOVE_YES_NO:      state = 21; break;
    case EvolutionStep::CHOOSE_MOVE:            state = 23; break;
    case EvolutionStep::STOP_LEARNING_YES_NO:   state = 35; break;
    case EvolutionStep::ENDING:                 state = 40; break;
    }
    write_u8(data + at.evolution.state, state);
    if (evolution.menu){
        write_u32(data + at.evolution.menu, write_menu("evolution, menu", *evolution.menu));
    }
    remove_screen_tasks();
    if (below == Scene::BATTLE){
        write_u32(place("screen", at.manager.bytes) + at.manager.state, 14);
    }else{
        write_field(0, 0);
    }
    set_task(at.functions.evolution, data);
}



//
//  Battle
//

void PretendMemory::write_battler(uint32_t context, const Battler& battler){
    const Gen4Layout& at = *m_layout;
    const uint32_t to = context + at.battle_context.pokemon + battler.id * at.battle_context.pokemon_bytes;
    write_u8(context + at.battle_context.party_slot + battler.id, battler.party_slot);
    write_u16(context + at.battle_context.last_move + battler.id * 2u, battler.last_move);
    write_u16(to + at.battler.species, battler.species);
    write_u8(to + at.battler.form, (uint8_t)(battler.form | bit(battler.shiny, 5)));
    write_u8(to + at.battler.gender, battler.gender);
    write_u8(to + at.battler.level, battler.level);
    write_u32(to + at.battler.hp, (uint32_t)battler.hp);
    write_u32(to + at.battler.max_hp, (uint32_t)battler.max_hp);
    write_u32(to + at.battler.status, battler.status);
    for (uint32_t c = 0; c < 5; c++){
        write_u16(to + at.battler.stats + c * 2, battler.stats[c]);
    }
    write_u8(to + at.battler.stages, 6);
    for (uint32_t c = 0; c < 7; c++){
        write_u8(to + at.battler.stages + 1 + c, (uint8_t)(battler.stages[c] + 6));
    }
    for (uint32_t c = 0; c < 2; c++){
        write_u8(to + at.battler.types + c, battler.types[c]);
    }
    write_u8(to + at.battler.ability, battler.ability);
    write_u16(to + at.battler.item, battler.item);
    for (uint32_t c = 0; c < 4; c++){
        write_u16(to + at.battler.moves + c * 2, battler.moves[c].id);
        write_u8(to + at.battler.pp + c, battler.moves[c].pp);
        write_u8(to + at.battler.pp_ups + c, battler.moves[c].pp_ups);
    }
    write_u16(to + at.battler.disabled_move, battler.disabled_move);
    write_u16(to + at.battler.encored_move, battler.encored_move);
    write_u16(to + at.battler.choice_move, battler.choice_move);

    const bool mean_look = battler.trapped && !battler.ingrained && ((battler.conditions >> 13) & 7) == 0;
    write_u32(to + at.battler.conditions,
        battler.conditions |
        (battler.confused & 7u) |
        bit(battler.locked && (battler.conditions & 0x1F70) == 0, 12) |
        bit(battler.infatuated && (battler.conditions & 0xF0000) == 0, 16) |
        bit(battler.focus_energy, 20) | bit(battler.transformed, 21) | bit(battler.must_recharge, 22) |
        bit(battler.substitute, 24) | bit(mean_look, 26) | bit(battler.nightmare, 27) |
        bit(battler.cursed, 28) | bit(battler.tormented, 31)
    );
    write_u32(to + at.battler.effects,
        battler.effects |
        bit(battler.leech_seed, 2) | bit(battler.perish_count != 0, 5) |
        bit(battler.out_of_reach && (battler.effects & 0x200400C0) == 0, 6) |
        bit(battler.ingrained, 10) | bit(battler.drowsy && (battler.effects & 0x1800) == 0, 11) |
        bit(battler.ability_suppressed, 21) | bit(battler.aqua_ring, 24) | bit(battler.heal_blocked, 25) |
        bit(battler.embargoed, 26) | bit(battler.magnet_rise, 27)
    );
    write_u32(to + at.battler.turns,
        (battler.disable_turns & 7u) | ((battler.encore_turns & 7u) << 3) | ((battler.taunt_turns & 7u) << 8) |
        (battler.perish_count == 0 ? 0u : ((battler.perish_count - 1u) & 3u) << 13)
    );
}

void PretendMemory::show(const BattleState& battle){
    const Gen4Layout& at = *m_layout;
    const uint32_t setup = fresh("battle setup", at.battle_setup.bytes);
    uint32_t type = battle.type_bits | bit(battle.doubles, 1) | bit(battle.has_partner, 3);
    switch (battle.kind){
    case BattleKind::WILD:          break;
    case BattleKind::TRAINER:       type |= 0x001; break;
    case BattleKind::CATCH_LESSON:  type |= 0x400; break;
    case BattleKind::SAFARI:        type |= 0x020; break;
    case BattleKind::PAL_PARK:      type |= 0x200; break;
    case BattleKind::LINK:          type |= 0x004; break;
    case BattleKind::FRONTIER:      type |= 0x080; break;
    }
    const uint32_t status = battle.status_bits | bit(battle.first_battle, 0) | bit(battle.cannot_run && (type & 1) == 0, 2);
    write_u32(setup + at.battle_setup.type, type);
    write_u32(setup + at.battle_setup.status, status);
    write_u32(setup + at.battle_setup.result, (uint32_t)battle.result);
    for (uint32_t c = 0; c < 4; c++){
        write_u32(setup + at.battle_setup.trainers + c * 4, battle.trainers[c]);
    }

    uint32_t state = 0;
    switch (battle.phase){
    case BattlePhase::STARTING:     state = 3; break;
    case BattlePhase::RUNNING:      state = 9; break;
    case BattlePhase::ENDING:       state = 10; break;
    case BattlePhase::EVOLVING:     state = 13; break;
    case BattlePhase::DONE:         state = 15; break;
    }

    const uint32_t data = fresh("battle", at.battle.bytes);
    const uint32_t context = fresh("battle context", at.battle_context.bytes);
    const uint32_t subscreen = fresh("battle lower screen", at.subscreen.bytes);
    write_u32(data + at.battle.type, type);
    write_u32(data + at.battle.status, status);
    write_u32(data + at.battle.context, context);
    write_u32(data + at.battle.subscreen, subscreen);
    write_u32(data + at.battle.battler_count, (uint32_t)battle.battlers.size());
    write_u8(data + at.battle.result, (uint8_t)battle.result);
    for (uint32_t c = 0; c < 4; c++){
        //  The second Pokemon of a trainer has no party of its own.
        const bool own_party = c < 2 || battle.has_partner || (c == 3 && (type & 0x10) != 0);
        if (own_party){
            const uint32_t party = fresh("battle party " + std::to_string(c), at.save.party.bytes);
            write_party(party, battle.parties[c]);
            write_u32(data + at.battle.parties + c * 4, party);
        }
    }
    write_u32(context + at.battle_context.turns, battle.turn);
    uint32_t conditions = bit(battle.gravity, 12) | bit(battle.trick_room, 16);
    switch (battle.weather){
    case Weather::NONE:         break;
    case Weather::RAIN:         conditions |= 1u << 0; break;
    case Weather::SANDSTORM:    conditions |= 1u << 2; break;
    case Weather::SUN:          conditions |= 1u << 4; break;
    case Weather::HAIL:         conditions |= 1u << 6; break;
    case Weather::FOG:          conditions |= 1u << 15; break;
    }
    write_u32(context + at.battle_context.field_conditions, conditions);
    write_u32(context + at.battle_context.weather_turns, battle.weather_turns);
    for (uint32_t c = 0; c < 2; c++){
        const BattleSide& side = battle.sides[c];
        write_u32(context + at.battle_context.side_mask + c * 4,
            bit(side.reflect, 0) | bit(side.light_screen, 1) | bit(side.spikes != 0, 2) | bit(side.safeguard, 3) |
            bit(side.mist, 6) | bit(side.stealth_rock, 7) | bit(side.tailwind, 8) | bit(side.toxic_spikes != 0, 10) |
            bit(side.lucky_chant, 12)
        );
        write_u32(context + at.battle_context.side + c * 8 + 4, (side.spikes & 3u) | ((side.toxic_spikes & 3u) << 2));
    }
    for (const Battler& battler : battle.battlers){
        write_battler(context, battler);
    }

    open(Scene::BATTLE, state, true, data, setup);
    write_question(battle, subscreen);
}

void PretendMemory::write_question(const BattleState& battle, uint32_t subscreen){
    const Gen4Layout& at = *m_layout;
    write_u8(subscreen + at.subscreen.cursor_visible, battle.cursor_visible ? 1 : 0);
    const uint32_t cursor = fresh("battle cursor", at.battle_cursor.bytes);
    write_u8(cursor + at.battle_cursor.visible, battle.cursor_visible ? 1 : 0);

    //  The bag and the party are tasks of their own that know where they are.
    auto put_bag = [&](uint8_t state){
        const uint32_t bag = fresh("battle bag", at.battle_bag.bytes);
        const uint32_t context = fresh("battle bag, context", at.battle_bag.context_bytes);
        write_u32(bag + at.battle_bag.context, context);
        write_u32(bag + at.battle_bag.cursor, cursor);
        write_u8(bag + at.battle_bag.state, state);
        write_u8(bag + at.battle_bag.pocket, battle.bag_pocket);
        const uint32_t count = (uint32_t)std::min<size_t>(battle.bag_items.size(), 36);
        write_u8(bag + at.battle_bag.counts + battle.bag_pocket, (uint8_t)count);
        write_u8(bag + at.battle_bag.last_pages + battle.bag_pocket, (uint8_t)(battle.bag_pages == 0 ? 0 : battle.bag_pages - 1));
        for (uint32_t c = 0; c < count; c++){
            const uint32_t item = bag + at.battle_bag.items + (battle.bag_pocket * 36u + c) * 4;
            write_u16(item, battle.bag_items[c].item);
            write_u16(item + 2, battle.bag_items[c].count);
        }
        write_u32(context + at.battle_bag.battler, battle.asked_battler);
        write_u16(context + at.battle_bag.selected, battle.bag_selected);
        write_u16(context + at.battle_bag.last_item, battle.bag_last_used);
        write_u8(context + at.battle_bag.pages + battle.bag_pocket, battle.bag_page);
        set_task(at.functions.battle_bag, bag);
    };
    auto put_party = [&](uint8_t state){
        const uint32_t party = fresh("battle party screen", at.battle_party.bytes);
        const uint32_t context = fresh("battle party screen, context", at.battle_party.context_bytes);
        write_u32(party + at.battle_party.context, context);
        write_u32(party + at.battle_party.cursor, cursor);
        write_u8(party + at.battle_party.state, state);
        write_u32(context + at.battle_party.battler, battle.asked_battler);
        write_u8(context + at.battle_party.mode, (uint8_t)battle.party_mode);
        write_u8(context + at.battle_party.selected, battle.party_selected);
        write_u16(context + at.battle_party.move, battle.new_move);
        write_u16(context + at.battle_party.item, battle.bag_selected);
        for (uint32_t c = 0; c < 6; c++){
            write_u8(context + at.battle_party.order + c, battle.party_order[c]);
        }
        set_task(at.functions.battle_party, party);
    };
    //  The others are tasks with a few numbers.
    const uint32_t task = fresh("battle question", at.ask.script_bytes);
    auto put_script = [&](uint32_t function, uint32_t state){
        write_u32(task + at.ask.script_state, state);
        set_task(function, task);
    };

    switch (battle.ask){
    case BattleAsk::BUSY:
        break;
    case BattleAsk::COMMAND:
        write_u8(task + at.ask.command_battler, battle.asked_battler);
        write_u8(task + at.ask.command_state, (uint8_t)at.ask.command_open);
        set_task(at.functions.battle_command, task);
        break;
    case BattleAsk::MOVE:
        write_u8(task + at.ask.moves_battler, battle.asked_battler);
        write_u8(task + at.ask.moves_state, (uint8_t)at.ask.moves_open);
        for (uint32_t c = 0; c < 4; c++){
            write_u8(task + at.ask.moves_max_pp + c, battle.max_pp[c]);
        }
        set_task(at.functions.battle_moves, task);
        break;
    case BattleAsk::TARGET:
        write_u8(task + at.ask.target_battler, battle.asked_battler);
        write_u8(task + at.ask.target_state, (uint8_t)at.ask.target_open);
        for (uint32_t c = 0; c < 4; c++){
            write_u8(task + at.ask.target_list + c * 8 + 1, battle.targets[c] ? 1 << 2 : 0);
        }
        set_task(at.functions.battle_target, task);
        break;
    case BattleAsk::YES_NO:
        write_u8(task + at.ask.yes_no_battler, battle.asked_battler);
        write_u8(task + at.ask.yes_no_state, (uint8_t)at.ask.yes_no_open);
        write_u8(task + at.ask.yes_no_kind, (uint8_t)battle.yes_no);
        write_u16(task + at.ask.yes_no_move, battle.new_move);
        set_task(at.functions.battle_yes_no, task);
        break;
    case BattleAsk::BAG_POCKET:         put_bag(1); break;
    case BattleAsk::BAG_ITEM:           put_bag(2); break;
    case BattleAsk::BAG_USE:            put_bag(3); break;
    case BattleAsk::PARTY_LIST:         put_party(1); break;
    case BattleAsk::PARTY_POKEMON:      put_party(2); break;
    case BattleAsk::PARTY_SUMMARY:      put_party(3); break;
    case BattleAsk::PARTY_MOVES:        put_party(4); break;
    case BattleAsk::PARTY_MOVE_SUMMARY: put_party(5); break;
    case BattleAsk::PARTY_LEARN_MOVE:   put_party(19); break;
    case BattleAsk::PARTY_CONFIRM_MOVE: put_party(20); break;
    case BattleAsk::PARTY_RESTORE_PP:   put_party(21); break;
    case BattleAsk::SUB_MENU_MESSAGE:   put_party(18); break;
    case BattleAsk::LEVEL_UP_BOX:       put_script(at.functions.battle_experience, at.ask.level_up_1); break;
    case BattleAsk::DEX_PAGE:           put_script(at.functions.battle_catch, at.ask.dex_page); break;
    case BattleAsk::NAMING:             put_script(at.functions.battle_catch, at.ask.naming); break;
    }
}


}
}
}
