/*  FRLG Story Generator: how bright the maps are
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  For AutoStoryPlace: the program compares the screen with the map to see
 *  on which tile the player stands. It needs no picture of the map for that,
 *  only how bright each quarter (8 x 8 pixels) of each tile is.
 *
 */

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include "Decomp.h"
#include "Generate.h"
#include "Json.h"
#include "Image.h"
#include "Render.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{

namespace{

using Shades = std::array<int, 4>;

//  The brightness of a pixel as AutoStoryScroll::sample_screen() has it.
int brightness(const Color& c){
    return (c.r * 77 + c.g * 150 + c.b * 29) >> 8;
}

Shades shades_of(const Image& tile){
    Shades out{};
    for (int q = 0; q < 4; q++){
        int sum = 0;
        for (int y = 0; y < 8; y++){
            for (int x = 0; x < 8; x++){
                sum += brightness(tile.get((q % 2) * 8 + x, (q / 2) * 8 + y));
            }
        }
        out[(size_t)q] = (sum + 32) / 64;
    }
    return out;
}

//  "text" and the lines of numbers of an array, "per_line" on each.
void add_items(std::string& out, const std::vector<std::string>& items, size_t per_line){
    for (size_t i = 0; i < items.size(); i += per_line){
        out += "    ";
        for (size_t k = i; k < items.size() && k < i + per_line; k++){
            out += items[k] + ",";
        }
        out += "\r\n";
    }
}

}

namespace{

//  The maps with a leg of the story (story.json) and the ones that join on
//  to them: what the screen can show on the way.
std::set<std::string> maps_of_story(const Decomp& d, const std::string& story_json){
    std::set<std::string> walked;
    const Json story = Json::parse(read_file(story_json));
    for (const auto& variant : story.members()){
        const Json* legs = variant.second.get("legs");
        if (legs == nullptr){
            throw std::runtime_error("No legs of " + variant.first + " in " + story_json);
        }
        for (const Json& leg : legs->items()){
            walked.insert(leg.get("start")->items().at(0).as_string());
            const Json* to = leg.get("warp_to");
            if (to != nullptr && to->is_string()){
                walked.insert(to->as_string());
            }
        }
    }
    std::set<std::string> out = walked;
    for (const std::string& id : walked){
        for (const Connection& c : d.map(id).connections){
            out.insert(c.map);
        }
    }
    return out;
}

}

std::string maps_header(
    const std::string& decomp_root, std::string& summary, Game game, const std::string& story_json, bool places,
    const std::set<std::string>& only, const std::string& program
){
    const Decomp d(decomp_root, game);
    if (!only.empty() && (program.empty() || game == Game::FRLG)){
        throw std::runtime_error("Maps of a program: with its name, and of Emerald or Ruby.");
    }
    for (const std::string& id : only){
        d.map(id);
    }
    Renderer renderer(d);

    std::vector<const MapData*> all;
    {
        const bool all_maps = only.empty() && story_json.empty();
        const std::set<std::string> wanted = all_maps || !only.empty() ? only : maps_of_story(d, story_json);
        for (const auto& m : d.maps()){
            if (all_maps || wanted.count(m->id)){
                all.push_back(m.get());
            }
        }
    }

    std::map<std::string, size_t> index;
    std::set<std::string> names;
    for (const MapData* m : all){
        const size_t next = index.size();
        index[m->id] = next;
        if (!names.insert(readable_map_name(m->name)).second){
            throw std::runtime_error("Two maps with the name " + readable_map_name(m->name));
        }
    }

    std::map<Shades, size_t> known;
    std::vector<std::string> shades;
    std::vector<std::string> tiles;
    std::vector<std::string> neighbors;
    std::vector<std::string> maps;
    //  (The program looks through the fog only in the games of Hoenn.)
    const bool hoenn = d.emerald() || d.ruby();
    for (const MapData* m : all){
        const size_t first_tile = tiles.size();
        const size_t first_neighbor = neighbors.size();
        for (size_t i = 0; i < (size_t)m->width * (size_t)m->height; i++){
            const Shades s = shades_of(renderer.metatile_image(*m->layout, m->layout->blocks[i] & 0x3FF));
            const auto it = known.emplace(s, known.size());
            if (it.second){
                shades.push_back(
                    "{" + std::to_string(s[0]) + "," + std::to_string(s[1]) + "," +
                    std::to_string(s[2]) + "," + std::to_string(s[3]) + "}"
                );
            }
            tiles.push_back(std::to_string(it.first->second));
        }
        for (const Connection& c : m->connections){
            if (index.count(c.map) == 0){
                continue;
            }
            const MapData& to = d.map(c.map);
            int x = c.offset;
            int y = c.offset;
            switch (c.direction){
            case UP:    y = -to.height; break;
            case DOWN:  y = m->height;  break;
            case LEFT:  x = -to.width;  break;
            case RIGHT: x = m->width;   break;
            default:    continue;
            }
            neighbors.push_back(
                "    {" + std::to_string(index.at(to.id)) + ", " + std::to_string(x) + ", " + std::to_string(y) + "},\r\n"
            );
        }
        maps.push_back(
            "    {\"" + readable_map_name(m->name) + "\", " +
            std::to_string(m->width) + ", " + std::to_string(m->height) + ", " + std::to_string(first_tile) + ", " +
            std::to_string(first_neighbor) + ", " + std::to_string(neighbors.size() - first_neighbor) +
            (hoenn && (m->weather == "WEATHER_FOG_1" || m->weather == "WEATHER_FOG_HORIZONTAL") ? ", true" : "") + "},\r\n"
        );
    }
    if (known.size() > 65535){
        throw std::runtime_error("Too many different tiles for 16 bits");
    }

    std::string out;
    for (const char* line : {
        "/*  Pokemon FRLG Autostory Maps",
        " *",
        " *  From: https://github.com/PokemonAutomation/",
        " *",
        " *  GENERATED by frlg_storygen gen-maps (SerialPrograms/Tools/FRLGStoryGen)",
        " *  from the pret/pokefirered map data. Do not edit by hand.",
        " *",
        " *  How bright each quarter of each tile of the maps is (no graphics), for",
        " *  AutoStoryPlace.",
        " *",
        " */",
        "",
        "#ifndef PokemonAutomation_PokemonFRLG_AutoStoryMapsData_H",
        "#define PokemonAutomation_PokemonFRLG_AutoStoryMapsData_H",
        "",
        "#include <stdint.h>",
        "#include \"PokemonFRLG_AutoStoryMaps.h\"",
        "",
        "namespace PokemonAutomation{",
        "namespace NintendoSwitch{",
        "namespace PokemonFRLG{",
        "namespace AutoStoryMapsData{",
        "",
        "using AutoStoryMaps::Map;",
        "using AutoStoryMaps::Neighbor;",
        "using AutoStoryMaps::MapSet;",
        "",
        "//  The brightness (0 - 255) of a tile's quarters: top left, top right,",
        "//  bottom left, bottom right.",
        "inline constexpr uint8_t SHADES[][4] = {",
    }){
        out += line;
        out += "\r\n";
    }
    add_items(out, shades, 8);
    out += "};\r\n\r\n//  Each tile of each map: which of SHADES.\r\ninline constexpr uint16_t TILES[] = {\r\n";
    add_items(out, tiles, 32);
    out += "};\r\n\r\ninline constexpr Neighbor NEIGHBORS[] = {\r\n";
    for (const std::string& line : neighbors){
        out += line;
    }
    out += "};\r\n\r\ninline constexpr Map MAPS[] = {\r\n";
    for (const std::string& line : maps){
        out += line;
    }
    out += "};\r\n\r\n"
        "inline constexpr MapSet MAP_SET{MAPS, " + std::to_string(maps.size()) + ", NEIGHBORS, TILES, SHADES};\r\n"
        "\r\n}\r\n}\r\n}\r\n}\r\n#endif\r\n";
    if (d.emerald()){
        for (const auto& change : {
            std::pair<const char*, const char*>("Pokemon FRLG Autostory Maps", "Pokemon RSE Autostory Maps (Emerald)"),
            {"frlg_storygen gen-maps (SerialPrograms", "frlg_storygen gen-maps --game emerald (SerialPrograms"},
            {"from the pret/pokefirered map data.", "from the pret/pokeemerald map data (the story's maps)."},
            {"PokemonAutomation_PokemonFRLG_AutoStoryMapsData_H", "PokemonAutomation_PokemonRSE_AutoStoryMapsData_H"},
            {"\"PokemonFRLG_AutoStoryMaps.h\"", "\"VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMaps.h\""},
            {"namespace PokemonFRLG{", "namespace PokemonRSE{"},
            {"using AutoStoryMaps::", "using PokemonFRLG::AutoStoryMaps::"},
        }){
            const std::string from = change.first;
            const std::string to = change.second;
            for (size_t p = out.find(from); p != std::string::npos; p = out.find(from, p + to.size())){
                out.replace(p, from.size(), to);
            }
        }
    }
    if (d.ruby()){
        using Changes = std::vector<std::pair<const char*, const char*>>;
        const bool walks = places || !only.empty();
        for (const auto& change : walks ? Changes{
            {"Pokemon RSE Autostory Maps (Emerald)", "Pokemon RSE Level Trainer Maps (Ruby and Sapphire)"},
            {"gen-maps --game emerald (", places ? "gen-maps --game ruby --places (" : "gen-maps --game ruby ("},
            {"from the pret/pokeemerald map data (the story's maps).", "from the pret/pokeruby map data (the maps of the walks)."},
            {"PokemonRSE_AutoStoryMapsData_H", "PokemonRSE_LevelTrainerMapsDataRS_H"},
            {"namespace AutoStoryMapsData{", "namespace LevelTrainerMapsDataRS{"},
        } : Changes{
            {"Pokemon RSE Autostory Maps (Emerald)", "Pokemon RSE Autostory Maps (Ruby and Sapphire)"},
            {"gen-maps --game emerald (", "gen-maps --game ruby ("},
            {"pret/pokeemerald", "pret/pokeruby"},
            {"PokemonRSE_AutoStoryMapsData_H", "PokemonRSE_AutoStoryMapsDataRS_H"},
            {"namespace AutoStoryMapsData{", "namespace AutoStoryMapsDataRS{"},
        }){
            const std::string from = change.first;
            const std::string to = change.second;
            for (size_t p = out.find(from); p != std::string::npos; p = out.find(from, p + to.size())){
                out.replace(p, from.size(), to);
            }
        }
    }
    if (!only.empty()){
        const std::string rs = d.ruby() ? "RS" : "";
        const std::string old = d.ruby() ? "LevelTrainerMapsDataRS" : "AutoStoryMapsData";
        for (const auto& change : {
            std::pair<std::string, std::string>(d.ruby() ? "Level Trainer Maps" : "Autostory Maps", program + " Maps"),
            {d.ruby() ? "(the maps of the walks)" : "(the story's maps)", "(the maps of the walks)"},
            {"PokemonRSE_" + old + "_H", "PokemonRSE_" + program + "MapsData" + rs + "_H"},
            {"namespace " + old + "{", "namespace " + program + "MapsData" + rs + "{"},
        }){
            const size_t p = out.find(change.first);
            if (p == std::string::npos){
                throw std::runtime_error("Not in the header: " + change.first);
            }
            for (size_t c = p; c != std::string::npos; c = out.find(change.first, c + change.second.size())){
                out.replace(c, change.first.size(), change.second);
            }
        }
    }
    summary = std::to_string(maps.size()) + " maps, " + std::to_string(tiles.size()) + " tiles, " +
        std::to_string(shades.size()) + " different ones, " + std::to_string(neighbors.size()) + " joins";
    return out;
}

}
}
