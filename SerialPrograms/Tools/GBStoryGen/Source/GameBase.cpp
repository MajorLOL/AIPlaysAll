/*  Game Boy Story Generator: what the two families of games have in common
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <functional>
#include <stdexcept>
#include "GameBase.h"

namespace GBStoryGen{


std::string plain_name(const std::string& name){
    std::string ret;
    for (const char c : name){
        if (c >= 'a' && c <= 'z'){
            ret += (char)(c - 'a' + 'A');
        }else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')){
            ret += c;
        }
    }
    return ret;
}


std::string GameBase::source() const{
    //  "pret/pokered fb444ff", from what git keeps in the folder.
    std::string name = m_root;
    while (!name.empty() && (name.back() == '/' || name.back() == '\\')){
        name.pop_back();
    }
    name = name.substr(name.find_last_of("/\\") + 1);
    std::string revision;
    try{
        const std::string head = strip(read_file(m_root + "/.git/HEAD"));
        if (begins_with(head, "ref: ")){
            const std::string ref = head.substr(5);
            if (file_exists(m_root + "/.git/" + ref)){
                revision = strip(read_file(m_root + "/.git/" + ref));
            }else{
                for (const std::string& line : split(read_file(m_root + "/.git/packed-refs"), '\n')){
                    if (ends_with(strip(line), ref)){
                        revision = strip(line);
                    }
                }
            }
        }else{
            revision = head;
        }
    }catch (const std::runtime_error&){}
    return "pret/" + name + (revision.size() < 7 ? "" : " " + revision.substr(0, 7));
}

const Map& GameBase::map(const std::string& name) const{
    const std::map<std::string, Map>::const_iterator found = m_maps.find(name);
    if (found == m_maps.end()){
        throw std::runtime_error("no such map: " + name);
    }
    return found->second;
}

const Object& GameBase::object(const std::string& map_name, const std::string& name) const{
    const Map& one = map(map_name);
    const std::function<bool(const Object&)> ways[] = {
        [&](const Object& object){ return object.name == name || object.script == name; },
        [&](const Object& object){ return ends_with(object.name, "_" + name); },
    };
    for (const std::function<bool(const Object&)>& fits : ways){
        const Object* found = nullptr;
        for (const Object& object : one.objects){
            if (!fits(object)){
                continue;
            }
            if (found != nullptr){
                throw std::runtime_error("more than one " + name + " in " + map_name);
            }
            found = &object;
        }
        if (found != nullptr){
            return *found;
        }
    }
    std::string there;
    for (const Object& object : one.objects){
        there += (there.empty() ? "" : ", ") + object.name;
    }
    throw std::runtime_error("no " + name + " in " + map_name + " (there: " + there + ")");
}

int GameBase::badge(const std::string& name) const{
    const std::vector<std::string>::const_iterator found = std::find(m_badges.begin(), m_badges.end(), name);
    if (found == m_badges.end()){
        throw std::runtime_error("no such badge: " + name);
    }
    return (int)(found - m_badges.begin());
}

std::vector<std::string> GameBase::who_sets(const Cond& condition) const{
    std::vector<std::string> ret;
    for (const std::string& name : m_names){
        if (can_set(name, condition)){
            ret.push_back(name);
        }
    }
    return ret;
}
bool GameBase::can_set(const std::string& map_name, const Cond& condition) const{
    switch (condition.what){
    case What::MAP:{
        const std::vector<std::string> ways = ways_out(map_name);
        return map_name == condition.name || std::find(ways.begin(), ways.end(), condition.name) != ways.end();
    }
    case What::SPECIES:
        for (const std::string& edition : m_editions){
            for (const Wild& one : wild(map_name, edition)){
                if (same_family(one.species, condition.name)){
                    return true;
                }
            }
        }
        return gives_pokemon(map_name, condition.name);
    case What::MOVE:
    case What::LEVEL:
    case What::MONEY:
    case What::TEAM:
        //  They come of what is done with the team, anywhere.
        return true;
    default:
        return !where_set(map_name, condition).empty();
    }
}

bool GameBase::learns(const std::string& species, const std::string& machine) const{
    const std::map<std::string, std::set<std::string>>::const_iterator found = m_learnsets.find(species);
    if (found == m_learnsets.end()){
        throw std::runtime_error("no such species: " + species);
    }
    const std::string move = begins_with(machine, "TM_") || begins_with(machine, "HM_") ? machine.substr(3) : machine;
    return found->second.find(move) != found->second.end();
}
bool GameBase::same_family(const std::string& species, const std::string& other) const{
    const std::map<std::string, std::string>::const_iterator one = m_family.find(species);
    const std::map<std::string, std::string>::const_iterator two = m_family.find(other);
    return one != m_family.end() && two != m_family.end() && one->second == two->second;
}
std::vector<Game::Wild> GameBase::wild(const std::string& map_name, const std::string& edition) const{
    const auto found = m_wild.find({map_name, edition});
    return found == m_wild.end() ? std::vector<Wild>() : found->second;
}
void GameBase::add_wild(
    const std::string& map_name, const std::string& edition, const std::string& species, int level, int percent
){
    std::vector<Wild>& all = m_wild[{map_name, edition}];
    for (Wild& one : all){
        if (one.species == species){
            one.lowest = std::min(one.lowest, level);
            one.highest = std::max(one.highest, level);
            one.percent += percent;
            return;
        }
    }
    Wild one;
    one.species = species;
    one.lowest = level;
    one.highest = level;
    one.percent = percent;
    all.push_back(one);
}

std::vector<std::string> GameBase::ways_out(const std::string& map_name) const{
    std::set<std::string> ret;
    const Map& one = map(map_name);
    ret.insert(one.neighbours.begin(), one.neighbours.end());
    for (const Warp& warp : one.warps){
        //  (An elevator's doors lead to a map that is not there until a floor is chosen.)
        if (!warp.to.empty() && m_maps.find(warp.to) != m_maps.end()){
            ret.insert(warp.to);
        }
    }
    const auto more = m_more_ways.find(map_name);
    if (more != m_more_ways.end()){
        ret.insert(more->second.begin(), more->second.end());
    }
    const auto back = m_doors_back.find(map_name);
    if (back != m_doors_back.end()){
        ret.insert(back->second.begin(), back->second.end());
    }
    ret.erase(map_name);
    return std::vector<std::string>(ret.begin(), ret.end());
}
std::vector<std::string> GameBase::leads_to(const std::string& map_name) const{
    const auto more = m_more_ways.find(map_name);
    return more == m_more_ways.end() ? std::vector<std::string>() : std::vector<std::string>(more->second.begin(), more->second.end());
}
std::vector<std::string> GameBase::family(const std::string& species) const{
    std::vector<std::string> ret;
    for (const std::pair<const std::string, std::string>& one : m_family){
        if (same_family(one.first, species)){
            ret.push_back(one.first);
        }
    }
    return ret;
}
std::vector<std::string> GameBase::hidden(const std::string& map_name) const{
    const auto found = m_hidden.find(map_name);
    return found == m_hidden.end() ? std::vector<std::string>() : found->second;
}


void GameBase::read_evolutions(const std::string& file, const std::vector<std::pair<std::string, int>>& names){
    std::map<std::string, std::string> by_label;
    for (const std::pair<std::string, int>& one : names){
        by_label[plain_name(one.first)] = one.first;
        m_family.emplace(one.first, one.first);
    }
    std::string now;
    std::vector<std::pair<std::string, std::string>> pairs;
    for (const Line& line : read_asm(m_root + "/" + file, {})){
        if (!line.label.empty()){
            const size_t end = line.label.find("Evos");
            const auto found = by_label.find(plain_name(line.label.substr(0, end)));
            now = end == std::string::npos || found == by_label.end() ? "" : found->second;
        }
        if (!now.empty() && line.op == "db" && line.args.size() >= 3 && begins_with(line.args[0], "EVOLVE_")){
            pairs.emplace_back(now, line.args.back());
        }
    }
    //  Everybody gets the first one's name, until nothing changes any more.
    for (bool changed = true; changed;){
        changed = false;
        for (const std::pair<std::string, std::string>& pair : pairs){
            if (m_family[pair.second] != m_family[pair.first]){
                m_family[pair.second] = m_family[pair.first];
                changed = true;
            }
        }
    }
}
void GameBase::read_learnsets(const std::string& folder){
    for (const std::string& file : asm_files(m_root + "/" + folder)){
        std::string name;
        for (const Line& line : read_asm(file, {})){
            if (name.empty() && line.op == "db" && !line.args.empty()){
                name = begins_with(line.args[0], "DEX_") ? line.args[0].substr(4) : line.args[0];
                m_learnsets[name];
            }else if (line.op == "tmhm" && !name.empty()){
                m_learnsets[name].insert(line.args.begin(), line.args.end());
            }
        }
    }
}
void GameBase::finish_warps(const std::map<std::string, std::vector<int>>& numbers){
    for (std::pair<const std::string, Map>& one : m_maps){
        const auto found = numbers.find(one.first);
        for (size_t c = 0; c < one.second.warps.size(); c++){
            Warp& warp = one.second.warps[c];
            const auto other = m_maps.find(warp.to);
            if (other == m_maps.end() || found == numbers.end() || c >= found->second.size()){
                continue;
            }
            const int number = found->second[c];
            if (number >= 0 && (size_t)number < other->second.warps.size()){
                warp.to_x = other->second.warps[(size_t)number].x;
                warp.to_y = other->second.warps[(size_t)number].y;
            }
        }
    }
}


}
