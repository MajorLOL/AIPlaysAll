/*  Sinnoh Story Generator: what the cartridges of Diamond and Pearl hold
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Decomp_Diamond.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <sstream>

namespace PokemonAutomation{
namespace SinnohStoryGen{

using FRLGStoryGen::Json;


enum : int{
    FIRST_MACHINE = 328,        //  TM01; the HMs follow after TM92
    LAST_MACHINE = 427,
    TMS = 92,
};

static const Json& member(const Json& of, const char* key){
    const Json* ret = of.get(key);
    if (ret == nullptr){
        throw DecompError(std::string("no \"") + key + "\" in a table of pokediamond");
    }
    return *ret;
}

//  The words between the braces after `start`, without the comments: "ITEM_POTION", "1".
static std::vector<std::string> words_after(const std::string& text, const std::string& start, const std::string& end){
    size_t at = text.find(start);
    if (at == std::string::npos){
        throw DecompError("no " + start);
    }
    at += start.size();
    const size_t stop = text.find(end, at);
    std::vector<std::string> ret;
    std::istringstream lines(text.substr(at, stop == std::string::npos ? stop : stop - at));
    std::string line;
    while (std::getline(lines, line)){
        line = line.substr(0, line.find("//"));
        std::replace_if(line.begin(), line.end(), [](char ch){ return ch == ',' || ch == '{' || ch == '}' || ch == '='; }, ' ');
        std::istringstream words(line);
        std::string word;
        while (words >> word){
            ret.emplace_back(word);
        }
    }
    return ret;
}

std::vector<uint8_t> assembly_bytes(const std::string& text, const std::string& label){
    const size_t start = text.find("\n" + label + ":");
    if (start == std::string::npos){
        throw DecompError("no table " + label);
    }
    std::vector<uint8_t> ret;
    std::istringstream lines(text.substr(text.find('\n', start + 1) + 1));
    std::string line;
    while (std::getline(lines, line)){
        const size_t at = line.find(".byte");
        if (at == std::string::npos){
            break;
        }
        std::istringstream words(line.substr(at + 5));
        std::string word;
        while (std::getline(words, word, ',')){
            ret.emplace_back(static_cast<uint8_t>(std::stoi(word, nullptr, 0)));
        }
    }
    return ret;
}


DiamondFiles::DiamondFiles(const Decomp& decomp, bool pearl)
    : m_decomp(&decomp)
    , m_pearl(pearl)
{
    read_constants();
    read_items();
    read_pokemon();
    read_shops();
    read_hidden_items();
    read_prizes();
}

std::string DiamondFiles::text(const std::string& path) const{
    std::ifstream file(m_decomp->diamond() + "/" + path, std::ios::binary);
    if (!file){
        throw DecompError("cannot read " + m_decomp->diamond() + "/" + path);
    }
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

void DiamondFiles::read_constants(){
    const Names& names = m_decomp->names();
    auto add = [&](const std::vector<std::string>& list, const char* prefix){
        for (size_t i = 0; i < list.size(); i++){
            m_constants.emplace(prefix + list[i], static_cast<int>(i));
        }
    };
    add(names.items, "ITEM_");
    add(names.moves, "MOVE_");
    add(names.species, "SPECIES_");
    for (const std::pair<const int, std::string>& flag : names.flags){
        m_constants.emplace(flag.second, flag.first);
    }
    for (const std::pair<const int, std::string>& var : names.vars){
        m_constants.emplace(var.second, var.first);
    }
}
int DiamondFiles::constant(const std::string& name) const{
    const auto found = m_constants.find(name);
    if (found == m_constants.end()){
        throw DecompError("there is no " + name);
    }
    return found->second;
}


void DiamondFiles::read_items(){
    const Json items = Json::parse(text("files/itemtool/itemdata/item_data.json"));
    for (const Json& item : member(items, "item_data").items()){
        const std::string& pocket = member(item, "pocket").as_string();
        const auto number = m_constants.find(member(item, "name").as_string());
        if (number != m_constants.end()){
            m_items[number->second] = {
                static_cast<int>(member(item, "price").as_int()), pocket != "POCKET_KEY_ITEMS" && pocket != "POCKET_TMHMS"
            };
        }
    }
    for (const std::string& move : words_after(text("arm9/src/itemtool.c"), "sTMHMMoves[] = {", "};")){
        m_machine_moves.emplace_back(constant(move));
    }
    if (m_machine_moves.size() != static_cast<size_t>(LAST_MACHINE - FIRST_MACHINE + 1)){
        throw DecompError("itemtool.c: " + std::to_string(m_machine_moves.size()) + " machines");
    }
}
bool DiamondFiles::is_used_up(int item) const{
    const auto found = m_items.find(item);
    if (found == m_items.end()){
        throw DecompError("no data of item " + std::to_string(item));
    }
    return found->second.second;
}
int DiamondFiles::price(int item) const{
    const auto found = m_items.find(item);
    if (found == m_items.end()){
        throw DecompError("no data of item " + std::to_string(item));
    }
    return found->second.first;
}
int DiamondFiles::move_of(int item) const{
    if (item < FIRST_MACHINE || item > LAST_MACHINE){
        throw DecompError("item " + std::to_string(item) + " teaches no move");
    }
    return m_machine_moves[static_cast<size_t>(item - FIRST_MACHINE)];
}


void DiamondFiles::read_pokemon(){
    const Json stats = Json::parse(text("files/poketool/personal/personal.json"));
    for (const Json& item : member(stats, "baseStats").items()){
        Mon& add = m_mons[member(item, "species").as_string()];
        for (const Json& tm : member(item, "tms").items()){
            add.tms.emplace_back(static_cast<int>(tm.as_int()));
        }
        for (const Json& hm : member(item, "hms").items()){
            add.hms.emplace_back(static_cast<int>(hm.as_int()));
        }
    }
    const Json ways = Json::parse(text("files/poketool/personal/evo.json"));
    for (const Json& item : member(ways, "evos").items()){
        for (const Json& way : member(item, "evos").items()){
            if (member(way, "method").as_string() == "EVO_LEVEL"){
                Mon& add = m_mons[member(item, "species").as_string()];
                add.grows_to = member(way, "target").as_string();
                add.grows_at = static_cast<int>(member(way, "param").as_int());
            }
        }
    }
}
const DiamondFiles::Mon& DiamondFiles::mon(const std::string& species) const{
    const auto found = m_mons.find(species);
    if (found == m_mons.end()){
        throw DecompError("there is no " + species);
    }
    return found->second;
}
bool DiamondFiles::can_learn(const std::string& species, const std::string& machine) const{
    const std::vector<int>& list = machine.compare(0, 2, "HM") == 0 ? mon(species).hms : mon(species).tms;
    return std::find(list.begin(), list.end(), std::stoi(machine.substr(2))) != list.end();
}
std::string DiamondFiles::grown(std::string species, int level) const{
    for (;;){
        const Mon& now = mon(species);
        if (now.grows_to.empty() || now.grows_at > level){
            return species;
        }
        species = now.grows_to;
    }
}


GameFacts::Wild DiamondFiles::wild(int map, const std::string& species) const{
    static const int CHANCES[] = {20, 20, 10, 10, 10, 10, 5, 5, 4, 4, 1, 1};
    const int id = m_decomp->map(map).encounters;
    Wild ret;
    if (id < 0){
        return ret;
    }
    const WildEncounters& wilds = m_decomp->encounters(id);
    if (wilds.land_rate == 0){
        return ret;
    }
    for (size_t i = 0; i < wilds.land.size() && i < 12; i++){
        if (wilds.land[i].species != species){
            continue;
        }
        if (i == 2 || i == 3){
            //  Others may come by day and by night.
            if (wilds.day.at(i - 2) != species || wilds.night.at(i - 2) != species){
                continue;
            }
        }
        const int level = wilds.land[i].min_level;
        ret.low = ret.chance == 0 ? level : std::min(ret.low, level);
        ret.high = std::max(ret.high, level);
        ret.chance += CHANCES[i];
    }
    return ret;
}


void DiamondFiles::read_shops(){
    const std::string source = text("arm9/src/scrcmd_mart.c");
    const std::vector<std::string> usual = words_after(source, "sNormalMartBadgeThresholds[][2] = {", "};");
    for (size_t i = 0; i + 1 < usual.size(); i += 2){
        m_shop.emplace_back(constant(usual[i]), std::stoi(usual[i + 1]));
    }
    for (const std::string& list : words_after(source, "sSpecialMartPointers[] = {", "};")){
        std::vector<int>& items = m_special_shops.emplace_back();
        for (const std::string& item : words_after(source, " " + list + "[] = {", "};")){
            if (item != "0xFFFF"){
                items.emplace_back(constant(item));
            }
        }
    }
}
//  ScrCmd_NormalMart of scrcmd_mart.c.
std::vector<int> DiamondFiles::shop(int badges) const{
    static const int STAGES[] = {1, 2, 2, 3, 3, 4, 4, 5, 6};
    std::vector<int> ret;
    for (const std::pair<int, int>& item : m_shop){
        if (item.second <= STAGES[std::clamp(badges, 0, 8)]){
            ret.emplace_back(item.first);
        }
    }
    return ret;
}
const std::vector<int>& DiamondFiles::special_shop(int number) const{
    if (number < 0 || static_cast<size_t>(number) >= m_special_shops.size()){
        throw DecompError("no shop " + std::to_string(number));
    }
    return m_special_shops[static_cast<size_t>(number)];
}


//  Eight bytes each: the item, how many, how near the Dowsing Machine has to be,
//  nothing, and the number of its script.
void DiamondFiles::read_hidden_items(){
    const std::vector<uint8_t> data = assembly_bytes(text("arm9/asm/unk_02038C78.s"), "UNK_020F2DB4");
    for (size_t i = 0; i + 8 <= data.size(); i += 8){
        HiddenItem item;
        item.item = data[i] | (data[i + 1] << 8);
        item.count = data[i + 2];
        const int script = data[i + 6] | (data[i + 7] << 8);
        if (item.item == 0 || item.count == 0 || !m_hidden_items.emplace(script, item).second){
            throw DecompError("the table of the hidden items is another one");
        }
    }
}


void DiamondFiles::read_prizes(){
    const std::vector<uint8_t> data = assembly_bytes(text("arm9/overlays/11/asm/ov11_02232264.s"), "ov11_0225FF20");
    std::istringstream lines(text("include/constants/trainer_classes.h"));
    std::string line;
    const std::string prefix = "TRAINER_CLASS_";
    while (std::getline(lines, line)){
        std::istringstream words(line);
        std::string word, name, value;
        words >> word >> name >> value;
        if (word != "#define" || name.compare(0, prefix.size(), prefix) != 0 || value.empty()){
            continue;
        }
        const size_t number = static_cast<size_t>(std::stoi(value, nullptr, 0));
        if (number >= data.size()){
            throw DecompError("no prize money for " + name);
        }
        m_prizes.emplace(name.substr(prefix.size()), data[number]);
    }
}
int DiamondFiles::prize_factor(const std::string& trainer_class) const{
    const auto found = m_prizes.find(trainer_class);
    if (found == m_prizes.end()){
        throw DecompError("no prize money for " + trainer_class);
    }
    return found->second;
}


}
}
