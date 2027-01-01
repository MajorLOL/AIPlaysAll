/*  Game Boy Story Generator: what the program reads of a Gold, Silver, Crystal cartridge
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The program knows the world from the tables of the cartridge. There is no
 *  cartridge here: these tables are made in memory from the maps that were read
 *  as text, at the places that the symbol file tells. Everything else in it is
 *  zero, and it is never written anywhere.
 *
 */

#include <algorithm>
#include "Model_Gen2_Data.h"

namespace GBStoryGen{
namespace Gen2{


namespace{

const size_t BANK = 0x4000;

void add_word(std::vector<uint8_t>& to, int64_t value){
    to.push_back((uint8_t)(value & 0xff));
    to.push_back((uint8_t)(value >> 8 & 0xff));
}

}


std::vector<uint8_t> Data::cartridge(int bank, uint16_t address, size_t bytes) const{
    std::vector<uint8_t> ret(bytes, 0);
    for (size_t c = 0; c < bytes; c++){
        const size_t at = (size_t)address + c;
        if (at >= 2 * BANK){
            break;
        }
        const size_t place = at < BANK ? at : (size_t)bank * BANK + (at - BANK);
        ret[c] = place < m_image.size() ? m_image[place] : 0;
    }
    return ret;
}
void Data::put(int bank, uint16_t address, const std::vector<uint8_t>& bytes){
    for (size_t c = 0; c < bytes.size(); c++){
        const size_t at = (size_t)address + c;
        const size_t place = at < BANK ? at : (size_t)bank * BANK + (at - BANK);
        if (place < m_image.size()){
            m_image[place] = bytes[c];
        }
    }
}
void Data::put(const std::string& label, const std::vector<uint8_t>& bytes){
    if (const Symbol* const symbol = m_asm.symbol(label)){
        put(symbol->bank, symbol->address, bytes);
    }
}

void Data::write_cartridge(const std::string& edition){
    m_image.assign(128 * BANK, 0);

    //  Two short places by which the program tells an English edition.
    std::vector<uint8_t> loop = {0xaf, 0xea};
    add_word(loop, m_asm.address("wMapStatus"));
    loop.push_back(0xfa);
    add_word(loop, m_asm.address("wMapStatus"));
    put("OverworldLoop", loop);
    std::vector<uint8_t> delay = {0x3e, 0x01, 0xea};
    add_word(delay, m_asm.address("wVBlankOccurred"));
    put("DelayFrame", delay);

    //  The header: title, code, a Game Boy Color game, outside of Japan.
    std::vector<uint8_t> header(0x1c, 0);
    const std::string title = edition == "Gold" ? "POKEMON_GLD" : edition == "Silver" ? "POKEMON_SLV" : "PM_CRYSTAL";
    const std::string code = edition == "Gold" ? "AAUE" : edition == "Silver" ? "AAXE" : "BYTE";
    std::copy(title.begin(), title.end(), header.begin());
    std::copy(code.begin(), code.end(), header.begin() + 11);
    header[0x0f] = edition == "Crystal" ? 0xc0 : 0x80;
    header[0x13] = 0x10;
    header[0x14] = 0x06;
    header[0x15] = 0x03;
    header[0x16] = 0x01;
    header[0x17] = 0x33;
    uint8_t check = 0;
    for (size_t c = 0; c < 0x19; c++){
        check = (uint8_t)(check - header[c] - 1);
    }
    header[0x19] = check;
    put(0, 0x0134, header);

    //  The tilesets, 15 bytes each.
    if (const Symbol* const table = m_asm.symbol("Tilesets")){
        uint16_t at = table->address;
        for (const Tileset& tileset : tilesets){
            std::vector<uint8_t> entry;
            for (const char* part : {"GFX", "Meta", "Coll"}){
                const Symbol* const symbol = m_asm.symbol(tileset.name + part);
                entry.push_back((uint8_t)(symbol == nullptr ? 0 : symbol->bank));
                add_word(entry, symbol == nullptr ? 0 : symbol->address);
            }
            add_word(entry, m_asm.address(tileset.name + "Anim"));
            add_word(entry, 0);
            add_word(entry, m_asm.address(tileset.name + "PalMap"));
            put(table->bank, at, entry);
            at = (uint16_t)(at + entry.size());
            put(tileset.name + "Coll", tileset.collision);
            put(tileset.name + "Meta", tileset.tiles);
        }
    }

    //  The groups of maps, the maps in them.
    std::map<int, std::string> groups;
    std::vector<uint8_t> pointers;
    int count = 0;
    for (int c = m_asm.find("MapGroupPointers"); m_asm.line(c).word == "table_width" || m_asm.line(c).word == "dw"; c++){
        if (m_asm.line(c).word == "dw"){
            groups[++count] = m_asm.arguments(c)[0];
            add_word(pointers, m_asm.address(groups[count]));
        }
    }
    put("MapGroupPointers", pointers);
    for (const Map& map : maps){
        const Symbol* const group = m_asm.symbol(groups[map.group]);
        const Symbol* const attributes = m_asm.symbol(map.name + "_MapAttributes");
        if (group == nullptr || attributes == nullptr){
            continue;
        }
        std::vector<uint8_t> entry = {(uint8_t)attributes->bank, (uint8_t)map.tileset, (uint8_t)map.environment};
        add_word(entry, attributes->address);
        entry.push_back((uint8_t)map.landmark);
        entry.push_back((uint8_t)map.music);
        entry.push_back((uint8_t)(map.no_phone << 4 | map.palette));
        entry.push_back((uint8_t)map.fish);
        put(group->bank, (uint16_t)(group->address + 9 * (map.number - 1)), entry);
        put_map(map);
    }

    std::vector<uint8_t> places;
    for (const SpawnPoint& spawn : spawns){
        places.insert(places.end(), {(uint8_t)spawn.group, (uint8_t)spawn.number, (uint8_t)spawn.x, (uint8_t)spawn.y});
    }
    put("SpawnPoints", places);
    places.clear();
    for (const std::pair<int, int>& one : flypoints){
        places.insert(places.end(), {(uint8_t)one.first, (uint8_t)one.second});
    }
    places.push_back(0xff);
    put("Flypoints", places);
}

void Data::put_map(const Map& map){
    const Symbol* const blocks = m_asm.symbol(map.name + "_Blocks");
    const Symbol* const scripts = m_asm.symbol(map.name + "_MapScripts");
    const Symbol* const events = m_asm.symbol(map.name + "_MapEvents");
    if (blocks == nullptr || scripts == nullptr || events == nullptr){
        return;
    }
    const uint16_t loaded = m_asm.address("wOverworldMapBlocks");
    std::vector<uint8_t> header = {(uint8_t)map.border, (uint8_t)map.height, (uint8_t)map.width, (uint8_t)blocks->bank};
    add_word(header, blocks->address);
    header.push_back((uint8_t)scripts->bank);
    add_word(header, scripts->address);
    add_word(header, events->address);
    header.push_back((uint8_t)(
        (map.connections[0].there ? 8 : 0) | (map.connections[1].there ? 4 : 0) |
        (map.connections[2].there ? 2 : 0) | (map.connections[3].there ? 1 : 0)
    ));
    for (int side = 0; side < 4; side++){
        const Connection& connection = map.connections[side];
        if (!connection.there || connection.map < 0){
            continue;
        }
        const Map& other = maps[(size_t)connection.map];
        const bool upright = side < 2;
        int source = 0;
        int target = connection.offset + 3;
        if (target < 0){
            source = -target;
            target = 0;
        }
        const int own = upright ? map.width : map.height;
        const int others = upright ? other.width : other.height;
        const int length = std::min(own + 3 - connection.offset, others);
        const int stride = map.width + 6;
        const int other_stride = other.width + 6;
        const int from =
            side == 0 ? other.width * (other.height - 3) + source :
            side == 1 ? source :
            side == 2 ? other.width * source + other.width - 3 :
            other.width * source;
        const int to =
            side == 0 ? target :
            side == 1 ? stride * (map.height + 3) + target :
            side == 2 ? stride * target :
            stride * target + map.width + 3;
        const int window =
            side == 0 ? other_stride * other.height + 1 :
            side == 2 ? other_stride * 2 - 6 :
            other_stride + 1;
        const int y = side == 0 ? other.height * 2 - 1 : side == 1 ? 0 : connection.offset * -2;
        const int x = side < 2 ? connection.offset * -2 : side == 2 ? other.width * 2 - 1 : 0;
        header.push_back((uint8_t)connection.group);
        header.push_back((uint8_t)connection.number);
        add_word(header, m_asm.address(other.name + "_Blocks") + from);
        add_word(header, loaded + to);
        header.push_back((uint8_t)(length - source));
        header.push_back((uint8_t)other.width);
        header.push_back((uint8_t)(y & 0xff));
        header.push_back((uint8_t)(x & 0xff));
        add_word(header, loaded + window);
    }
    put(map.name + "_MapAttributes", header);
    put(map.name + "_Blocks", map.blocks);

    //  The scripts of its scenes are not there: nobody reads them in the
    //  cartridge. The ones that change its blocks are, as far as they are made of
    //  the commands below; at another one stands a 0.
    std::vector<uint8_t> starts(1 + 4 * map.scenes.size(), 0);
    starts[0] = (uint8_t)map.scenes.size();
    starts.push_back((uint8_t)map.callbacks.size());
    for (const Callback& callback : map.callbacks){
        starts.push_back((uint8_t)callback.type);
        add_word(starts, m_asm.address(callback.script));
        const int begin = m_asm.find(callback.script);
        const Symbol* const first = m_asm.symbol(callback.script);
        if (callback.type != value("MAPCALLBACK_TILES") || begin < 0 || first == nullptr){
            continue;
        }
        const int bank = first->bank;
        uint16_t at = first->address;
        for (int c = begin; c < m_asm.size() && m_asm.line(c).scope == m_asm.line(begin).scope; c++){
            const Symbol* const here = m_asm.symbol(m_asm.place(c));
            if (here != nullptr && m_asm.find(m_asm.place(c)) == c){
                at = here->address;
            }
            const std::string word(m_asm.line(c).word);
            const std::vector<std::string> words = m_asm.arguments(c);
            std::vector<uint8_t> code;
            if (word == "checkevent"){
                code.push_back(0x31);
                add_word(code, value(words[0]));
            }else if (word == "sjump" || word == "iffalse" || word == "iftrue"){
                code.push_back(word == "sjump" ? 0x03 : word == "iffalse" ? 0x08 : 0x09);
                add_word(code, m_asm.address(m_asm.whole_label(c, words[0])));
            }else if (word == "changeblock"){
                code = {(uint8_t)(m_asm.crystal() ? 0x7a : 0x79), (uint8_t)value(words[0]), (uint8_t)value(words[1]), (uint8_t)value(words[2])};
            }else if (word == "endcallback"){
                code.push_back(m_asm.crystal() ? 0x90 : 0x8f);
            }else if (!word.empty()){
                code.push_back(0);
            }
            put(bank, at, code);
            at = (uint16_t)(at + code.size());
        }
    }
    put(map.name + "_MapScripts", starts);

    std::vector<uint8_t> table = {0, 0, (uint8_t)map.warps.size()};
    for (const Warp& warp : map.warps){
        table.insert(table.end(), {(uint8_t)warp.y, (uint8_t)warp.x, (uint8_t)warp.warp, (uint8_t)warp.group, (uint8_t)warp.number});
    }
    table.push_back((uint8_t)map.coords.size());
    for (const CoordEvent& event : map.coords){
        table.insert(table.end(), {(uint8_t)event.scene, (uint8_t)event.y, (uint8_t)event.x, 0});
        add_word(table, m_asm.address(event.script));
        add_word(table, 0);
    }
    table.push_back((uint8_t)map.signs.size());
    for (const BgEvent& sign : map.signs){
        table.insert(table.end(), {(uint8_t)sign.y, (uint8_t)sign.x, (uint8_t)sign.type});
        add_word(table, m_asm.address(sign.script));
    }
    table.push_back((uint8_t)map.objects.size());
    for (const ObjectEvent& object : map.objects){
        table.insert(table.end(), {
            (uint8_t)object.sprite, (uint8_t)(object.y + 4), (uint8_t)(object.x + 4), (uint8_t)object.movement,
            (uint8_t)(object.radius_y << 4 | object.radius_x), (uint8_t)object.hour_from, (uint8_t)object.hour_to,
            (uint8_t)(object.palette << 4 | object.type), (uint8_t)object.range,
        });
        add_word(table, m_asm.address(object.script));
        add_word(table, object.flag);

        //  What stands at the script of a ball or of a trainer.
        const int line = m_asm.find(object.script);
        const Symbol* const script = m_asm.symbol(object.script);
        if (line < 0 || script == nullptr){
            continue;
        }
        const std::vector<std::string> words = m_asm.arguments(line);
        if (m_asm.line(line).word == "itemball"){
            put(script->bank, script->address, {(uint8_t)value(words[0]), (uint8_t)(words.size() > 1 ? value(words[1]) : 1)});
        }else if (m_asm.line(line).word == "trainer"){
            std::vector<uint8_t> trainer;
            add_word(trainer, value(words[2]));
            trainer.push_back((uint8_t)value(words[0]));
            trainer.push_back((uint8_t)value(words[1]));
            put(script->bank, script->address, trainer);
        }
    }
    put(map.name + "_MapEvents", table);
}


}
}
