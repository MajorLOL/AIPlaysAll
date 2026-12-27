/*  AIPlaysAll Legends: Arceus: the coming spawns of a spot
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Written new from the facts in AIPlaysAll_LASpawns.h.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include "Pokemon/Pokemon_Xoroshiro128Plus.h"
#include "AIPlaysAll_LASeedFinder.h"
#include "AIPlaysAll_LASpawns.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace LegendsArceus{



//  ---------------------------------------------------------------------
//  One Pokemon
//  ---------------------------------------------------------------------

SpawnedPokemon make_spawned(uint64_t seed, uint8_t max_rolls, int guaranteed_ivs, bool gender_roll, bool alpha){
    Pokemon::Xoroshiro128Plus rng(seed, XOROSHIRO_S1);
    SpawnedPokemon ret;
    ret.seed = seed;
    ret.alpha = alpha;
    ret.ec = (uint32_t)rng.next();
    const uint32_t made_up_id = (uint32_t)rng.next();
    //  A species that can't be shiny still has one PID.
    do{
        ret.rolls++;
        ret.pid = (uint32_t)rng.next();
        ret.shiny = max_rolls > 0 && is_shiny(ret.pid, made_up_id);
    }while (ret.rolls < max_rolls && !ret.shiny);

    for (int& iv : ret.ivs){
        iv = -1;
    }
    for (int count = 0; count < std::min(guaranteed_ivs, 6);){
        const size_t index = (size_t)rng.nextInt(6);
        if (ret.ivs[index] == -1){
            ret.ivs[index] = 31;
            count++;
        }
    }
    for (int& iv : ret.ivs){
        if (iv == -1){
            iv = (int)rng.nextInt(32);
        }
    }

    (void)rng.nextInt(2);                   //  the ability
    if (gender_roll){
        (void)rng.nextInt(253);
    }
    ret.nature = (int)rng.nextInt(25);
    if (alpha){
        ret.height = 255;
        ret.weight = 255;
    }else{
        ret.height = (uint8_t)rng.nextInt(0x81);
        ret.height = (uint8_t)(ret.height + rng.nextInt(0x80));
        ret.weight = (uint8_t)rng.nextInt(0x81);
        ret.weight = (uint8_t)(ret.weight + rng.nextInt(0x80));
    }
    return ret;
}

const char* size_class(uint8_t height){
    if (height == 0)    return "XXXS";
    if (height < 25)    return "XXS";
    if (height < 60)    return "XS";
    if (height < 100)   return "S";
    if (height < 156)   return "M";
    if (height < 196)   return "L";
    if (height < 231)   return "XL";
    if (height < 255)   return "XXL";
    return "XXXL";
}

const char* nature_name(int nature){
    static const char* const NAMES[25] = {
        "Hardy", "Lonely", "Brave", "Adamant", "Naughty",
        "Bold", "Docile", "Relaxed", "Impish", "Lax",
        "Timid", "Hasty", "Serious", "Jolly", "Naive",
        "Modest", "Mild", "Quiet", "Bashful", "Rash",
        "Calm", "Gentle", "Sassy", "Careful", "Quirky",
    };
    return 0 <= nature && nature < 25 ? NAMES[nature] : "?";
}



//  ---------------------------------------------------------------------
//  What appears in a spot
//  ---------------------------------------------------------------------

namespace{

QStringList split_words(const std::string& text){
    static const QRegularExpression GAPS("[\\s,/|]+");
    return QString::fromStdString(text).split(GAPS, Qt::SkipEmptyParts);
}

}

bool parse_slots(const std::string& text, std::vector<SpawnSlot>& table){
    table.clear();
    for (QString word : split_words(text)){
        SpawnSlot slot;
        if (word.endsWith('a', Qt::CaseInsensitive)){
            slot.alpha = true;
            word.chop(1);
        }
        bool ok = false;
        slot.weight = word.toFloat(&ok);
        if (!ok || !std::isfinite(slot.weight) || slot.weight <= 0){
            table.clear();
            return false;
        }
        table.emplace_back(slot);
    }
    return !table.empty();
}

int guaranteed_ivs_of(const SpawnRules& rules, bool alpha){
    if (!alpha){
        return rules.guaranteed_ivs;
    }
    return rules.guaranteed_ivs == 0 ? 3 : std::max(4, rules.guaranteed_ivs);
}

SpawnBatch spawn_batch(uint64_t group_seed, size_t count, const SpawnRules& rules){
    float sum = 0;
    for (const SpawnSlot& slot : rules.table){
        sum += slot.weight;
    }

    SpawnBatch batch;
    Pokemon::Xoroshiro128Plus group(group_seed, XOROSHIRO_S1);
    for (size_t c = 0; c < count; c++){
        const uint64_t slot_seed = group.next();
        (void)group.next();                 //  the move of an alpha

        Pokemon::Xoroshiro128Plus rng(slot_seed, XOROSHIRO_S1);
        //  2^-64, in single precision like the game.
        float roll = sum * ((float)rng.next() * 5.421010862427522e-20f);
        size_t index = 0;
        for (; index + 1 < rules.table.size(); index++){
            roll -= rules.table[index].weight;
            if (roll <= 0){
                break;
            }
        }
        const uint64_t seed = rng.next();
        const bool alpha = !rules.table.empty() && rules.table[index].alpha;
        SpawnedPokemon pokemon = make_spawned(
            seed, rules.max_rolls,
            guaranteed_ivs_of(rules, alpha),
            rules.gender_roll, alpha
        );
        pokemon.slot = index;
        batch.pokemon.emplace_back(pokemon);
    }
    batch.next_group_seed = group.next();
    return batch;
}



//  ---------------------------------------------------------------------
//  The search
//  ---------------------------------------------------------------------

bool parse_iv_ranges(const std::string& text, IvRange ranges[6]){
    IvRange parsed[6];
    const QStringList words = split_words(text);
    if (!words.isEmpty()){
        if (words.size() != 6){
            return false;
        }
        for (int c = 0; c < 6; c++){
            const QString& word = words[c];
            if (word.compare("x", Qt::CaseInsensitive) == 0){
                continue;
            }
            const QStringList ends = word.split('-');
            if (ends.size() > 2){
                return false;
            }
            bool ok_min = false;
            bool ok_max = false;
            parsed[c].min = ends.first().toInt(&ok_min);
            parsed[c].max = ends.last().toInt(&ok_max);
            if (!ok_min || !ok_max || parsed[c].min < 0 || parsed[c].max > 31 || parsed[c].min > parsed[c].max){
                return false;
            }
        }
    }
    std::copy(std::begin(parsed), std::end(parsed), ranges);
    return true;
}

bool SpawnFilter::matches(const SpawnedPokemon& pokemon) const{
    if ((shiny && !pokemon.shiny) || (alpha && !pokemon.alpha)){
        return false;
    }
    if (pokemon.height < min_height || pokemon.height > max_height){
        return false;
    }
    for (size_t c = 0; c < 6; c++){
        if (pokemon.ivs[c] < ivs[c].min || pokemon.ivs[c] > ivs[c].max){
            return false;
        }
    }
    return true;
}

SpawnSearchResult search_spawns(
    uint64_t group_seed, const SpawnRules& rules, const SpawnFilter& filter,
    size_t max_steps, size_t max_finds, size_t max_paths
){
    struct Node{
        std::vector<uint8_t> path;
        uint64_t group_seed;    //  before these appear
        size_t count;           //  that appear
        size_t left;            //  that come after these; not used without an end
    };

    SpawnSearchResult result;
    const bool endless = rules.total == 0;

    if (rules.at_once == 1){
        //  One path only, which can be long: count the steps.
        const size_t last = endless ? max_steps : std::min(max_steps, rules.total - 1);
        for (size_t steps = 0; steps <= last; steps++){
            if (result.paths >= max_paths){
                result.complete = false;
                break;
            }
            result.paths++;
            const SpawnBatch batch = spawn_batch(group_seed, 1, rules);
            group_seed = batch.next_group_seed;
            if (!filter.matches(batch.pokemon[0])){
                continue;
            }
            if (result.finds.size() >= max_finds){
                result.complete = false;
                break;
            }
            result.finds.push_back(SpawnFind{std::vector<uint8_t>(steps, (uint8_t)1), 1, batch.pokemon[0]});
        }
        return result;
    }

    const size_t first = endless ? rules.at_once : std::min(rules.at_once, rules.total);
    std::deque<Node> open;
    open.push_back(Node{{}, group_seed, first, endless ? 0 : rules.total - first});
    while (!open.empty()){
        if (result.paths >= max_paths){
            result.complete = false;
            break;
        }
        const Node node = std::move(open.front());
        open.pop_front();
        result.paths++;

        const SpawnBatch batch = spawn_batch(node.group_seed, node.count, rules);
        for (size_t c = 0; c < batch.pokemon.size(); c++){
            //  With one more removed the same ones come, and one after them. So
            //  each is listed once, with the fewest to remove.
            if (!node.path.empty() && c + 1 < batch.pokemon.size()){
                continue;
            }
            if (!filter.matches(batch.pokemon[c])){
                continue;
            }
            if (result.finds.size() >= max_finds){
                result.complete = false;
                return result;
            }
            result.finds.push_back(SpawnFind{node.path, c + 1, batch.pokemon[c]});
        }

        if (node.path.size() >= max_steps){
            continue;
        }
        for (size_t remove = 1; remove <= rules.at_once; remove++){
            if (!endless && remove > node.left){
                break;
            }
            Node next{node.path, batch.next_group_seed, remove, endless ? 0 : node.left - remove};
            next.path.push_back((uint8_t)remove);
            open.push_back(std::move(next));
        }
    }
    return result;
}

std::string path_text(const std::vector<uint8_t>& path){
    if (path.empty()){
        return "at the start";
    }
    //  A long row of the same number is short: "remove 1, 57 times".
    if (path.size() > 6 && std::all_of(path.begin(), path.end(), [&](uint8_t step){ return step == path[0]; })){
        return "remove " + std::to_string(path[0]) + ", " + std::to_string(path.size()) + " times";
    }
    std::string text = "remove ";
    for (size_t c = 0; c < path.size(); c++){
        text += (c == 0 ? "" : ", ") + std::to_string(path[c]);
    }
    return text;
}

bool parse_seed(const std::string& text, uint64_t& seed){
    QString word = QString::fromStdString(text).trimmed();
    int base = 10;
    if (word.startsWith("0x", Qt::CaseInsensitive)){
        word = word.mid(2);
        base = 16;
    }else{
        static const QRegularExpression LETTER("[a-fA-F]");
        if (word.contains(LETTER)){
            base = 16;
        }
    }
    bool ok = false;
    const qulonglong value = word.toULongLong(&ok, base);
    if (!ok){
        return false;
    }
    seed = (uint64_t)value;
    return true;
}



//  ---------------------------------------------------------------------
//  The files of PermuteMMO
//  ---------------------------------------------------------------------

namespace{

//  "None" of the game: the hash of an empty text.
constexpr uint64_t NO_HASH = 0xCBF29CE484222645;
bool is_none(uint64_t hash){
    return hash == 0 || hash == NO_HASH;
}

const char* area_name(uint64_t hash){
    switch (hash){
    case 0xE3BBEF047A645A1D:    return "Obsidian Fieldlands";
    case 0xE3BBEC047A645504:    return "Crimson Mirelands";
    case 0xE3BBED047A6456B7:    return "Cobalt Coastlands";
    case 0xE3BBEA047A64519E:    return "Coronet Highlands";
    case 0xE3BBEB047A645351:    return "Alabaster Icelands";
    default:                    return nullptr;
    }
}

uint64_t get_le(const std::vector<uint8_t>& data, size_t at, size_t bytes){
    uint64_t value = 0;
    for (size_t c = 0; c < bytes; c++){
        value |= (uint64_t)data[at + c] << (8 * c);
    }
    return value;
}
float get_float(const std::vector<uint8_t>& data, size_t at){
    const uint32_t bits = (uint32_t)get_le(data, at, 4);
    float value;
    static_assert(sizeof(value) == sizeof(bits));
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

bool on_map(float x, float z){
    return std::isfinite(x) && std::isfinite(z) && 0 <= x && x <= 1024 && 0 <= z && z <= 1024;
}
//  Arceus is 493; the last one that was new in this game is 905.
bool is_species(uint16_t species){
    return 0 < species && species <= 905;
}

std::string hex64(uint64_t value){
    return "0x" + QString("%1").arg((qulonglong)value, 16, 16, QChar('0')).toUpper().toStdString();
}

}

std::string spawner_json(const OutbreakSpawner& spawner){
    const bool massive = !is_none(spawner.base_table);
    const uint64_t base = massive ? spawner.base_table : 0;
    const bool bonus = massive && !is_none(spawner.bonus_table);
    std::string text = "{\n";
    text += "  \"Seed\": \"" + std::to_string(spawner.group_seed) + "\",\n";
    text += "  \"Species\": " + std::to_string(spawner.species) + ",\n";
    text += "  \"BaseCount\": " + std::to_string(spawner.base_count) + ",\n";
    text += "  \"BaseTable\": \"" + hex64(base) + "\",\n";
    text += "  \"BonusCount\": " + std::to_string(bonus ? spawner.bonus_count : 0) + ",\n";
    text += "  \"BonusTable\": \"" + hex64(bonus ? spawner.bonus_table : 0) + "\"\n";
    text += "}\n";
    return text;
}

bool read_outbreaks(const std::vector<uint8_t>& block, std::vector<OutbreakSpawner>& spawners, std::string& error){
    constexpr size_t AREAS = 5;
    constexpr size_t SIZE = 0x50;
    if (block.size() < OUTBREAK_BLOCK_SIZE){
        error = "the block is " + std::to_string(block.size()) + " bytes";
        return false;
    }
    std::vector<OutbreakSpawner> found;
    for (size_t area = 0; area < AREAS; area++){
        const size_t at = area * SIZE;
        const uint64_t hash = get_le(block, at + 0x18, 8);
        if (is_none(hash)){
            continue;
        }
        OutbreakSpawner spawner;
        const char* name = area_name(hash);
        spawner.area = name == nullptr ? "Area " + hex64(hash) : name;
        spawner.species = (uint16_t)get_le(block, at + 0x00, 2);
        spawner.form = (uint16_t)get_le(block, at + 0x04, 2);
        spawner.x = get_float(block, at + 0x20);
        spawner.z = get_float(block, at + 0x28);
        spawner.group_seed = get_le(block, at + 0x38, 8);
        spawner.base_count = block[at + 0x40];
        if (!is_species(spawner.species) || !on_map(spawner.x, spawner.z) || spawner.base_count < 1 || spawner.base_count > 20){
            error = "outbreak " + std::to_string(area + 1) + " makes no sense (species " + std::to_string(spawner.species) +
                ", " + std::to_string(spawner.base_count) + " Pokemon)";
            return false;
        }
        found.emplace_back(std::move(spawner));
    }
    spawners.insert(spawners.end(), found.begin(), found.end());
    return true;
}

bool read_massive_outbreaks(const std::vector<uint8_t>& block, std::vector<OutbreakSpawner>& spawners, std::string& error){
    constexpr size_t AREAS = 5;
    constexpr size_t AREA_SIZE = 0xB80;
    constexpr size_t PER_AREA = 20;
    constexpr size_t SIZE = 0x90;
    if (block.size() < MASSIVE_OUTBREAK_BLOCK_SIZE){
        error = "the block is " + std::to_string(block.size()) + " bytes";
        return false;
    }
    std::vector<OutbreakSpawner> found;
    for (size_t area = 0; area < AREAS; area++){
        const size_t start = area * AREA_SIZE;
        const uint64_t hash = get_le(block, start, 8);
        const uint8_t active = block[start + 8];
        const char* name = area_name(hash);
        if ((!is_none(hash) && name == nullptr) || active > 1){
            error = "area " + std::to_string(area + 1) + " is no area of the game";
            return false;
        }
        if (is_none(hash) || active != 1){
            continue;
        }
        for (size_t c = 0; c < PER_AREA; c++){
            const size_t at = start + 0x10 + c * SIZE;
            const uint8_t status = block[at + 0x10];
            const uint64_t table = get_le(block, at + 0x38, 8);
            if (is_none(table) || status == 0){
                continue;
            }
            OutbreakSpawner spawner;
            spawner.massive = true;
            spawner.area = name;
            spawner.x = get_float(block, at + 0x00);
            spawner.z = get_float(block, at + 0x08);
            spawner.species = (uint16_t)get_le(block, at + 0x14, 2);
            spawner.form = (uint16_t)get_le(block, at + 0x18, 2);
            spawner.base_table = table;
            spawner.bonus_table = get_le(block, at + 0x40, 8);
            spawner.group_seed = get_le(block, at + 0x58, 8);
            spawner.base_count = block[at + 0x60];
            spawner.bonus_count = block[at + 0x74];
            if (
                status > 4 || !is_species(spawner.species) || !on_map(spawner.x, spawner.z) ||
                spawner.base_count < 1 || spawner.base_count > 20 || spawner.bonus_count > 20
            ){
                error = spawner.area + ", outbreak " + std::to_string(c + 1) + " makes no sense (species " +
                    std::to_string(spawner.species) + ", " + std::to_string(spawner.base_count) + " Pokemon)";
                return false;
            }
            found.emplace_back(std::move(spawner));
        }
    }
    spawners.insert(spawners.end(), found.begin(), found.end());
    return true;
}



}
}
}
