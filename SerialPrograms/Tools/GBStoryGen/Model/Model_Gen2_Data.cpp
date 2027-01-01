/*  Game Boy Story Generator: the tables of Gold, Silver, Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <stdexcept>
#include "Model_Gen2_Data.h"

namespace GBStoryGen{
namespace Gen2{


Data::Data(const std::string& checkout, const std::string& edition)
    : m_asm(checkout, edition)
{
    read_letters();
    read_tilesets();
    read_maps();
    read_pokemon();
    read_items();
    read_trainers();
    read_wild();
    read_places();
    write_cartridge(edition);
}

//  The texts between quotes from a label to the next one.
std::vector<std::string> Data::strings(const std::string& label) const{
    const int from = m_asm.find(label);
    if (from < 0){
        throw std::runtime_error("There is no \"" + label + "\".");
    }
    std::vector<std::string> ret;
    const int scope = m_asm.line(from).scope;
    for (int c = from; c < m_asm.size() && m_asm.line(c).scope == scope && m_asm.line(c).word != "end_of_file"; c++){
        const std::string_view word = m_asm.line(c).word;
        if (word == "li" || word == "db" || word == "dname" || word == "rawchar"){
            const std::string_view rest = m_asm.line(c).rest;
            if (!rest.empty() && rest[0] == '"'){
                std::string text = Asm::unquote(Asm::split(rest)[0]);
                while (!text.empty() && text.back() == '@'){
                    text.pop_back();
                }
                ret.push_back(std::move(text));
            }
        }
    }
    return ret;
}


//
//  Letters
//

void Data::read_letters(){
    for (int c = 0; c < m_asm.size(); c++){
        const Line& line = m_asm.line(c);
        if (line.word == "end_of_file" && m_asm.file_name(line.file) == "constants/charmap.asm"){
            break;
        }
        if (line.word != "charmap"){
            continue;
        }
        //  (A quote mark in the text is told apart from the one that ends it by
        //  the comma after that.)
        const size_t close = line.rest.rfind("\",");
        if (close == std::string_view::npos || close < 1){
            continue;
        }
        const std::string text(line.rest.substr(1, close - 1));
        const uint8_t code = (uint8_t)m_asm.value(line.rest.substr(close + 2));
        //  The first entry of a text counts.
        const bool known = std::any_of(m_letters.begin(), m_letters.end(), [&](const std::pair<std::string, uint8_t>& one){
            return one.first == text;
        });
        if (!known && !text.empty()){
            m_letters.emplace_back(text, code);
        }
    }
    std::stable_sort(m_letters.begin(), m_letters.end(), [](const auto& one, const auto& other){
        return one.first.size() > other.first.size();
    });
}
std::vector<uint8_t> Data::encode(const std::string& text) const{
    std::vector<uint8_t> ret;
    size_t c = 0;
    while (c < text.size()){
        //  Most are a letter, a space or a digit.
        const char one = text[c];
        const char next = c + 1 < text.size() ? text[c + 1] : ' ';
        if (one >= 'A' && one <= 'Z'){
            ret.push_back((uint8_t)(0x80 + one - 'A'));
            c++;
            continue;
        }
        if (one >= 'a' && one <= 'z'){
            ret.push_back((uint8_t)(0xa0 + one - 'a'));
            c++;
            continue;
        }
        if (one == ' '){
            ret.push_back(0x7f);
            c++;
            continue;
        }
        if (one >= '0' && one <= '9'){
            ret.push_back((uint8_t)(0xf6 + one - '0'));
            c++;
            continue;
        }
        if (one == '#'){
            for (const uint8_t letter : {0x8f, 0x8e, 0x8a, 0xea}){
                ret.push_back(letter);
            }
            c++;
            continue;
        }
        if (one == '<' && next != ' '){
            const std::string special = text.substr(c, text.find('>', c) - c + 1);
            const std::pair<const char*, const char*> LONG[] = {
                {"<PKMN>", "<PK><MN>"}, {"<POKE>", "<PO><KE>"}, {"<……>", "……"}, {"<PC>", "PC"}, {"<TM>", "TM"},
                {"<TRAINER>", "TRAINER"}, {"<ROCKET>", "ROCKET"}, {"<BSP>", " "}, {"<WBR>", ""},
            };
            const auto longer = std::find_if(std::begin(LONG), std::end(LONG), [&](const auto& pair){ return special == pair.first; });
            if (longer != std::end(LONG)){
                const std::vector<uint8_t> more = encode(longer->second);
                ret.insert(ret.end(), more.begin(), more.end());
                c += special.size();
                continue;
            }
        }
        const auto found = std::find_if(m_letters.begin(), m_letters.end(), [&](const std::pair<std::string, uint8_t>& letter){
            return text.compare(c, letter.first.size(), letter.first) == 0;
        });
        if (found == m_letters.end()){
            ret.push_back(0xe6);
            c++;
            while (c < text.size() && ((unsigned char)text[c] & 0xc0) == 0x80){
                c++;
            }
        }else{
            ret.push_back(found->second);
            c += found->first.size();
        }
    }
    return ret;
}
std::string Data::decode(const uint8_t* bytes, size_t most) const{
    std::string ret;
    for (size_t c = 0; c < most && bytes[c] != 0x50; c++){
        const uint8_t code = bytes[c];
        if (code >= 0x80 && code <= 0x99){
            ret += (char)('A' + code - 0x80);
        }else if (code >= 0xa0 && code <= 0xb9){
            ret += (char)('a' + code - 0xa0);
        }else if (code >= 0xf6){
            ret += (char)('0' + code - 0xf6);
        }else if (code == 0x7f){
            ret += ' ';
        }else{
            //  (The kana have the same numbers.)
            auto found = std::find_if(m_letters.begin(), m_letters.end(), [&](const std::pair<std::string, uint8_t>& letter){
                return letter.second == code && (unsigned char)letter.first[0] < 0x80 && letter.first[0] != '<';
            });
            if (found == m_letters.end()){
                found = std::find_if(m_letters.begin(), m_letters.end(), [&](const std::pair<std::string, uint8_t>& letter){
                    return letter.second == code;
                });
            }
            ret += found == m_letters.end() ? "?" : found->first;
        }
    }
    return ret;
}


//
//  Tilesets and maps
//

void Data::read_tilesets(){
    const int from = m_asm.find("Tilesets");
    if (from < 0){
        throw std::runtime_error("There is no \"Tilesets\".");
    }
    //  Which files belong to which label is in gfx/tilesets.asm, which is not
    //  among the lines: its pictures are of no use here.
    std::string places;
    if (!Asm::load_file(m_asm.folder() + "/gfx/tilesets.asm", places)){
        throw std::runtime_error("There is no gfx/tilesets.asm.");
    }
    const auto file_of = [&](const std::string& label){
        const size_t at = places.find("\n" + label + ":");
        const size_t open = at == std::string::npos ? at : places.find('"', at);
        const size_t close = open == std::string::npos ? open : places.find('"', open + 1);
        return close == std::string::npos ? "" : places.substr(open + 1, close - open - 1);
    };
    for (int c = from; m_asm.line(c).word != "end_of_file"; c++){
        if (m_asm.line(c).word != "tileset"){
            continue;
        }
        Tileset tileset;
        tileset.name = m_asm.arguments(c)[0];
        std::string bytes;
        if (Asm::load_file(m_asm.folder() + "/" + file_of(tileset.name + "Meta"), bytes)){
            tileset.tiles.assign(bytes.begin(), bytes.end());
        }
        const std::string collision = file_of(tileset.name + "Coll");
        std::string text;
        if (!collision.empty() && Asm::load_file(m_asm.folder() + "/" + collision, text)){
            size_t begin = 0;
            while (begin < text.size()){
                size_t end = text.find('\n', begin);
                end = end == std::string::npos ? text.size() : end;
                std::string line = text.substr(begin, std::min(end, text.find(';', begin)) - begin);
                begin = end + 1;
                const size_t word = line.find("tilecoll");
                if (word != std::string::npos){
                    for (const std::string& one : Asm::split(line.substr(word + 8))){
                        tileset.collision.push_back((uint8_t)value("COLL_" + one));
                    }
                }
            }
        }
        tilesets.push_back(std::move(tileset));
    }
}

int Data::map_index(int group, int number) const{
    const auto found = m_map_numbers.find(group << 8 | number);
    return found == m_map_numbers.end() ? -1 : found->second;
}
int Data::map_index(const std::string& name) const{
    const auto found = m_map_names.find(name);
    return found == m_map_names.end() ? -1 : found->second;
}

void Data::read_maps(){
    //  The attributes come first: they have both names of a map.
    std::map<std::string, std::string> files;
    std::map<std::string, int> by_name;
    std::vector<std::pair<int, std::vector<std::string>>> sides;
    for (int c = 0; c < m_asm.size(); c++){
        const Line& line = m_asm.line(c);
        if (line.word == "map_attributes"){
            const std::vector<std::string> words = m_asm.arguments(c);
            Map map;
            map.name = words[0];
            map.constant = words[1];
            map.border = (int)value(words[2]);
            map.group = (int)value("GROUP_" + map.constant);
            map.number = (int)value("MAP_" + map.constant);
            map.width = (int)value(map.constant + "_WIDTH");
            map.height = (int)value(map.constant + "_HEIGHT");
            by_name[map.name] = (int)maps.size();
            m_map_names[map.name] = (int)maps.size();
            m_map_names[map.constant] = (int)maps.size();
            m_map_numbers[map.group << 8 | map.number] = (int)maps.size();
            maps.push_back(std::move(map));
        }else if (line.word == "connection" && !maps.empty()){
            sides.emplace_back((int)maps.size() - 1, m_asm.arguments(c));
        }
    }
    for (const std::pair<int, std::vector<std::string>>& one : sides){
        const std::vector<std::string>& words = one.second;
        const int side = words[0] == "north" ? 0 : words[0] == "south" ? 1 : words[0] == "west" ? 2 : 3;
        Connection& connection = maps[(size_t)one.first].connections[side];
        connection.there = true;
        connection.group = (int)value("GROUP_" + words[2]);
        connection.number = (int)value("MAP_" + words[2]);
        connection.map = map_index(connection.group, connection.number);
        connection.offset = (int)(words.size() > 4 ? value(words[3]) - value(words[4]) : value(words[3]));
    }

    for (int c = 0; c < m_asm.size(); c++){
        const Line& line = m_asm.line(c);
        if (line.word == "map" && m_asm.file_name(line.file) == "data/maps/maps.asm"){
            const std::vector<std::string> words = m_asm.arguments(c);
            const auto found = by_name.find(words[0]);
            if (found == by_name.end() || words.size() < 8){
                continue;
            }
            Map& map = maps[(size_t)found->second];
            map.tileset = (int)value(words[1]);
            map.environment = (int)value(words[2]);
            map.landmark = (int)value(words[3]);
            map.music = (int)value(words[4]);
            map.no_phone = (int)value(words[5]);
            map.palette = (int)value(words[6]);
            map.fish = (int)value(words[7]);
        }
    }
    for (Map& map : maps){
        const int blocks = m_asm.find(map.name + "_Blocks");
        if (blocks >= 0){
            //  (Two maps can share their blocks: two labels, one file.)
            int at = blocks;
            while (at < m_asm.size() && m_asm.line(at).word != "INCBIN" && at < blocks + 5){
                at++;
            }
            std::string bytes;
            if (Asm::load_file(m_asm.folder() + "/" + Asm::unquote(m_asm.line(at).rest), bytes)){
                map.blocks.assign(bytes.begin(), bytes.end());
            }
        }
        map.blocks.resize((size_t)(map.width * map.height), 0);
        read_events(map);
    }
}

void Data::read_events(Map& map){
    const int scripts = m_asm.find(map.name + "_MapScripts");
    const int events = m_asm.find(map.name + "_MapEvents");
    if (scripts < 0 || events < 0){
        return;
    }
    map.events_line = events;
    for (int c = scripts; m_asm.line(c).scope == m_asm.line(scripts).scope; c++){
        const Line& line = m_asm.line(c);
        const std::vector<std::string> words = m_asm.arguments(c);
        if (line.word == "scene_script"){
            map.scenes.push_back(SceneScript{m_asm.whole_label(c, words[0])});
        }else if (line.word == "callback"){
            map.callbacks.push_back(Callback{(int)value(words[0]), m_asm.whole_label(c, words[1])});
        }
    }
    for (int c = events; m_asm.line(c).scope == m_asm.line(events).scope && m_asm.line(c).word != "end_of_file"; c++){
        const Line& line = m_asm.line(c);
        const std::vector<std::string> words = m_asm.arguments(c);
        const auto number = [&](size_t place){ return place < words.size() ? (int)value(words[place]) : 0; };
        if (line.word == "warp_event"){
            Warp warp;
            warp.x = number(0);
            warp.y = number(1);
            warp.group = (int)value("GROUP_" + words[2]);
            warp.number = (int)value("MAP_" + words[2]);
            warp.warp = number(3);
            map.warps.push_back(warp);
        }else if (line.word == "coord_event"){
            map.coords.push_back(CoordEvent{number(2), number(0), number(1), m_asm.whole_label(c, words[3])});
        }else if (line.word == "bg_event"){
            map.signs.push_back(BgEvent{number(0), number(1), number(2), m_asm.whole_label(c, words[3])});
        }else if (line.word == "object_event"){
            ObjectEvent object;
            object.x = number(0);
            object.y = number(1);
            object.sprite = number(2);
            object.movement = number(3);
            object.radius_x = number(4);
            object.radius_y = number(5);
            object.hour_from = number(6);
            object.hour_to = number(7);
            object.palette = number(8);
            object.type = number(9);
            object.range = number(10);
            object.script = m_asm.whole_label(c, words[11]);
            object.flag = number(12);
            map.objects.push_back(std::move(object));
        }
    }
}


//
//  Pokemon, moves, items, trainers
//

void Data::read_pokemon(){
    const std::vector<std::string> names = strings("PokemonNames");
    species.resize(names.size() + 1);
    for (size_t c = 0; c < names.size(); c++){
        species[c + 1].name = names[c];
    }
    const std::vector<std::string> move_names = strings("MoveNames");
    moves.resize(1);
    for (int c = m_asm.find("Moves"); m_asm.line(c).word != "end_of_file"; c++){
        if (m_asm.line(c).word != "move"){
            continue;
        }
        const std::vector<std::string> words = m_asm.arguments(c);
        Move move;
        move.effect = (int)value(words[1]);
        move.power = (int)value(words[2]);
        move.type = (int)value(words[3]);
        move.accuracy = (int)value(words[4]) * 255 / 100;
        move.pp = (int)value(words[5]);
        move.chance = (int)value(words[6]) * 255 / 100;
        move.name = moves.size() - 1 < move_names.size() ? move_names[moves.size() - 1] : "";
        moves.push_back(std::move(move));
    }

    const std::string folder = "data/pokemon/base_stats/";
    Species* current = nullptr;
    int numbers = 0;
    for (int c = 0; c < m_asm.size(); c++){
        const Line& line = m_asm.line(c);
        if (line.word == "end_of_file"){
            current = nullptr;
            continue;
        }
        if (m_asm.file_name(line.file).compare(0, folder.size(), folder) != 0){
            continue;
        }
        const std::vector<std::string> words = m_asm.arguments(c);
        if (current == nullptr){
            const int number = words.empty() ? 0 : (int)value(words[0]);
            if (line.word != "db" || number <= 0 || (size_t)number >= species.size()){
                continue;
            }
            current = &species[(size_t)number];
            numbers = 0;
            continue;
        }
        if (line.word == "tmhm"){
            for (const std::string& one : words){
                current->machines.push_back((int)value(one));
            }
        }else if (line.word == "db"){
            //  The lines below each other, in their order.
            switch (numbers++){
            case 0:
                for (size_t at = 0; at < 6 && at < words.size(); at++){
                    current->base[at] = (int)value(words[at]);
                }
                break;
            case 1:
                current->types[0] = (int)value(words[0]);
                current->types[1] = (int)value(words[1]);
                break;
            case 2: current->catch_rate = (int)value(words[0]); break;
            case 3: current->experience = (int)value(words[0]); break;
            case 4:
                current->items[0] = (int)value(words[0]);
                current->items[1] = (int)value(words[1]);
                break;
            case 5: current->gender = (int)value(words[0]); break;
            case 7: current->hatch = (int)value(words[0]); break;
            case 9: current->growth = (int)value(words[0]); break;
            default: break;
            }
        }
    }

    int number = 1;
    for (int c = m_asm.find("EvosAttacksPointers"); m_asm.line(c).word != "end_of_file" && (size_t)number < species.size(); c++){
        if (m_asm.line(c).word != "dw"){
            continue;
        }
        Species& one = species[(size_t)number++];
        int at = m_asm.find(m_asm.arguments(c)[0]);
        for (; at >= 0 && m_asm.line(at).word == "db"; at++){
            const std::vector<std::string> words = m_asm.arguments(at);
            if (words.size() < 3){
                at++;
                break;
            }
            Species::Evolution evolution;
            evolution.method = (int)value(words[0]);
            evolution.value = (int)value(words[1]);
            evolution.more = words.size() > 3 ? (int)value(words[2]) : 0;
            evolution.species = (int)value(words.back());
            one.evolutions.push_back(evolution);
        }
        for (; at >= 0 && m_asm.line(at).word == "db"; at++){
            const std::vector<std::string> words = m_asm.arguments(at);
            if (words.size() < 2){
                break;
            }
            one.learns.emplace_back((int)value(words[0]), (int)value(words[1]));
        }
    }
    for (int c = m_asm.find("TypeMatchups"); m_asm.line(c).word != "end_of_file"; c++){
        const std::vector<std::string> words = m_asm.arguments(c);
        if (m_asm.line(c).word == "db" && words.size() == 3){
            matchups[{(int)value(words[0]), (int)value(words[1])}] = (int)value(words[2]);
        }
    }
}

void Data::read_items(){
    const std::vector<std::string> names = strings("ItemNames");
    items.resize(1);
    for (int c = m_asm.find("ItemAttributes"); m_asm.line(c).word != "end_of_file"; c++){
        if (m_asm.line(c).word != "item_attribute"){
            continue;
        }
        const std::vector<std::string> words = m_asm.arguments(c);
        Item item;
        item.name = items.size() - 1 < names.size() ? names[items.size() - 1] : "";
        item.price = (int)value(words[0]);
        item.held = (int)value(words[1]);
        item.parameter = (int)value(words[2]);
        item.property = (int)value(words[3]);
        item.pocket = (int)value(words[4]);
        item.field_menu = (int)value(words[5]);
        item.battle_menu = (int)value(words[6]);
        items.push_back(std::move(item));
    }
    items.resize(256);

    const int machines = (int)value("NUM_TMS");
    const int hidden = (int)value("NUM_HMS");
    int item = (int)value("TM01");
    for (int c = 1; c <= machines + hidden; c++){
        const bool is_hidden = c > machines;
        const int number = is_hidden ? c - machines : c;
        const std::string digits = std::string(number < 10 ? "0" : "") + std::to_string(number);
        machine_moves.push_back((int)value((is_hidden ? "HM" : "TM") + digits + "_MOVE"));
        //  Two items that are none stand between the TMs.
        while (item < 256 && m_asm.name_of("ITEM_", item) != "" && m_asm.name_of("TM_", item).empty() && m_asm.name_of("HM_", item).empty()){
            item++;
        }
        machine_items.push_back(item++);
        items[(size_t)machine_items.back()].name = std::string(is_hidden ? "HM" : "TM") + digits;
    }

    std::vector<std::string> shops;
    for (int c = m_asm.find("Marts"); m_asm.line(c).word == "table_width" || m_asm.line(c).word == "dw"; c++){
        if (m_asm.line(c).word == "dw"){
            shops.push_back(m_asm.whole_label(c, m_asm.arguments(c)[0]));
        }
    }
    for (const std::string& shop : shops){
        std::vector<int64_t> numbers = m_asm.numbers(m_asm.find(shop));
        std::vector<int> list;
        for (size_t c = 1; c < numbers.size() && numbers[c] > 0; c++){
            list.push_back((int)numbers[c]);
        }
        marts.push_back(std::move(list));
    }
}

void Data::read_trainers(){
    const std::vector<std::string> names = strings("TrainerClassNames");
    trainers.resize(names.size() + 1);
    size_t at = 1;
    for (int c = m_asm.find("TrainerClassAttributes"); m_asm.line(c).word != "end_of_file" && at < trainers.size(); c++){
        //  Items, reward, two words for its cleverness.
        if (m_asm.line(c).word == "db" && m_asm.line(c + 1).word == "db"){
            const std::vector<std::string> words = m_asm.arguments(c);
            trainers[at].items[0] = (int)value(words[0]);
            trainers[at].items[1] = (int)value(words[1]);
            trainers[at].reward = (int)value(m_asm.arguments(c + 1)[0]);
            if (m_asm.line(c + 3).word == "dw"){
                trainers[at].cleverness = (int)value(m_asm.arguments(c + 2)[0]);
                trainers[at].item_use = (int)value(m_asm.arguments(c + 3)[0]);
            }
            trainers[at].name = names[at - 1];
            at++;
            c++;
        }
    }
    at = 1;
    for (int c = m_asm.find("TrainerClassDVs"); m_asm.line(c).word != "end_of_file" && at < trainers.size(); c++){
        const std::vector<std::string> words = m_asm.arguments(c);
        if (m_asm.line(c).word == "dn" && words.size() == 4){
            for (size_t k = 0; k < 4; k++){
                trainers[at].dvs[k] = (int)value(words[k]);
            }
            at++;
        }
    }

    const int normal = (int)value("TRAINERTYPE_NORMAL");
    const int with_moves = (int)value("TRAINERTYPE_MOVES");
    const int with_item = (int)value("TRAINERTYPE_ITEM");
    at = 1;
    for (int c = m_asm.find("TrainerGroups"); m_asm.line(c).word != "end_of_file" && at < trainers.size(); c++){
        if (m_asm.line(c).word != "dw"){
            continue;
        }
        TrainerClass& group = trainers[at++];
        const int from = m_asm.find(m_asm.arguments(c)[0]);
        if (from < 0){
            continue;
        }
        const int scope = m_asm.line(from).scope;
        int type = normal;
        for (int k = from; m_asm.line(k).scope == scope && m_asm.line(k).word == "db"; k++){
            const std::vector<std::string> words = m_asm.arguments(k);
            if (words[0][0] == '"'){
                Trainer trainer;
                trainer.name = Asm::unquote(words[0]);
                trainer.name = trainer.name.substr(0, trainer.name.find('@'));
                type = words.size() > 1 ? (int)value(words[1]) : normal;
                group.trainers.push_back(std::move(trainer));
                continue;
            }
            if (words.size() < 2 || group.trainers.empty()){
                continue;
            }
            TrainerMon mon;
            mon.level = (int)value(words[0]);
            mon.species = (int)value(words[1]);
            size_t next = 2;
            const bool item = (type & with_item) != 0;
            if (item && next < words.size()){
                mon.item = (int)value(words[next++]);
            }
            mon.own_moves = (type & with_moves) != 0;
            for (size_t move = 0; mon.own_moves && move < 4 && next < words.size(); move++){
                mon.moves[move] = (int)value(words[next++]);
            }
            group.trainers.back().team.push_back(mon);
        }
    }
}


//
//  Wild Pokemon and places
//

void Data::read_wild(){
    for (const char* label : {"JohtoGrassWildMons", "KantoGrassWildMons", "JohtoWaterWildMons", "KantoWaterWildMons"}){
        int map = -1;
        Wild wild;
        bool on_water = false;
        size_t seen = 0;
        for (int c = m_asm.find(label); c >= 0 && m_asm.line(c).word != "end_of_file"; c++){
            const std::string_view word = m_asm.line(c).word;
            const std::vector<std::string> words = m_asm.arguments(c);
            if (word == "def_grass_wildmons" || word == "def_water_wildmons"){
                map = map_index(words[0]);
                on_water = word == "def_water_wildmons";
                wild = Wild();
                seen = 0;
            }else if (word == "end_grass_wildmons" || word == "end_water_wildmons"){
                if (map >= 0){
                    (on_water ? water : grass)[map] = wild;
                }
                map = -1;
            }else if (word == "db" && map >= 0){
                if (seen == 0){
                    for (size_t time = 0; time < 3; time++){
                        wild.rates[time] = (int)value(words[on_water ? 0 : time]);
                    }
                }else{
                    const std::pair<int, int> one((int)value(words[0]), (int)value(words[1]));
                    for (size_t time = 0; time < 3; time++){
                        if (on_water || (seen - 1) / 7 == time){
                            wild.mons[time].push_back(one);
                        }
                    }
                }
                seen++;
            }
        }
    }

    const auto tree_maps = [&](const char* label, std::map<int, int>& to){
        for (int c = m_asm.find(label); c >= 0 && m_asm.line(c).word == "treemon_map"; c++){
            const std::vector<std::string> words = m_asm.arguments(c);
            to[map_index(words[0])] = (int)value(words[1]);
        }
    };
    tree_maps("TreeMonMaps", trees);
    tree_maps("RockMonMaps", rocks);
    for (int c = m_asm.find("TreeMons"); m_asm.line(c).word == "table_width" || m_asm.line(c).word == "dw"; c++){
        if (m_asm.line(c).word != "dw"){
            continue;
        }
        size_t rare = 0;
        std::vector<TreeMon> sets[2];
        for (int k = m_asm.find(m_asm.arguments(c)[0]); k >= 0 && rare < 2 && m_asm.line(k).word == "db"; k++){
            const std::vector<std::string> words = m_asm.arguments(k);
            if (words.size() < 3){
                rare++;
                continue;
            }
            sets[rare].push_back(TreeMon{(int)value(words[0]), (int)value(words[1]), (int)value(words[2])});
        }
        tree_sets[0].push_back(sets[0]);
        tree_sets[1].push_back(sets[1]);
    }

    for (int c = m_asm.find("FishGroups"); c >= 0 && m_asm.line(c).word != "end_of_file"; c++){
        if (m_asm.line(c).word != "fishgroup"){
            continue;
        }
        const std::vector<std::string> words = m_asm.arguments(c);
        fish_bite.push_back((int)value(words[0]));
        for (size_t rod = 0; rod < 3; rod++){
            std::vector<FishMon> list;
            for (int k = m_asm.find_from(c, words[rod + 1]); k >= 0 && m_asm.line(k).word == "db"; k++){
                const std::vector<std::string> entry = m_asm.arguments(k);
                FishMon mon;
                mon.chance = (int)value(entry[0]);
                if (entry[1].rfind("time_group", 0) == 0){
                    mon.level = (int)value(entry[1].substr(10));
                }else{
                    mon.species = (int)value(entry[1]);
                    mon.level = (int)value(entry[2]);
                }
                list.push_back(mon);
                if (mon.chance >= 255){
                    break;
                }
            }
            fish[rod].push_back(std::move(list));
        }
    }
    for (int c = m_asm.find("TimeFishGroups"); c >= 0 && m_asm.line(c).word == "db"; c++){
        const std::vector<std::string> words = m_asm.arguments(c);
        fish_by_time.push_back(FishMon{0, (int)value(words[0]), (int)value(words[1])});
        fish_by_time.push_back(FishMon{0, (int)value(words[2]), (int)value(words[3])});
    }
}

void Data::read_places(){
    for (int c = m_asm.find("SpawnPoints"); m_asm.line(c).word != "end_of_file"; c++){
        if (m_asm.line(c).word == "spawn"){
            const std::vector<std::string> words = m_asm.arguments(c);
            SpawnPoint spawn;
            spawn.group = (int)value("GROUP_" + words[0]);
            spawn.number = (int)value("MAP_" + words[0]);
            spawn.x = (int)value(words[1]);
            spawn.y = (int)value(words[2]);
            spawns.push_back(spawn);
        }
    }
    for (int c = m_asm.find("Flypoints"); m_asm.line(c).word != "end_of_file"; c++){
        const std::vector<std::string> words = m_asm.arguments(c);
        if (m_asm.line(c).word == "db" && words.size() == 2){
            flypoints.emplace_back((int)value(words[0]), (int)value(words[1]));
        }
    }
    for (int c = m_asm.find("Landmarks"); m_asm.line(c).word != "end_of_file"; c++){
        if (m_asm.line(c).word == "landmark"){
            const int name = m_asm.find(m_asm.arguments(c)[2]);
            std::string text = name < 0 ? "" : Asm::unquote(m_asm.line(name).rest);
            landmarks.push_back(text.substr(0, text.find('@')));
        }
    }
    for (int c = m_asm.find("MapScenes"); m_asm.line(c).word != "end_of_file"; c++){
        if (m_asm.line(c).word == "scene_var"){
            const std::vector<std::string> words = m_asm.arguments(c);
            scene_variables[map_index(words[0])] = m_asm.address(words[1]);
        }
    }
    int number = 0;
    for (int c = m_asm.find("EngineFlags"); m_asm.line(c).word != "end_of_file"; c++){
        if (m_asm.line(c).word == "engine_flag"){
            const std::vector<std::string> words = m_asm.arguments(c);
            const int bit = (int)value(words[1]);
            engine_flags[number++] = {(uint16_t)(m_asm.address(words[0]) + bit / 8), (uint8_t)(1 << bit % 8)};
        }
    }
}


}
}
