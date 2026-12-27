/*  Pokemon FRLG AI Plays: challenge rules (Nuzlocke, a solo run and more)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll's own file (experimental).
 *
 */

#include <stdint.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <iterator>
#include <utility>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_BattleBrain.h"
#include "PokemonFRLG_ClaudeChallenge.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace Challenge = AIPlaysAll::ClaudePlays::Challenge;
namespace FrlgMemory = AIPlaysAll::FrlgMemory;

using Challenge::Item;
using Challenge::Monster;
using Challenge::Rule;

namespace{


//  From the player's party (gPlayerParty) to what else is read.
constexpr uint32_t FLAGS_BEFORE_PARTY = 0x1738;         //  what battle it is
constexpr uint32_t BLOCK_BEFORE_PARTY = 0x06B8;         //  the battle, as in PokemonFRLG_ClaudeBattle.cpp
constexpr size_t BLOCK_BYTES = 0x02BF;
constexpr uint32_t CURSOR_BEFORE_PARTY = 0x028C;        //  the battle's menu
constexpr uint32_t MAP_AFTER_PARTY = 0x12B78;           //  the map's header
constexpr uint32_t ITEM_AFTER_PARTY = 0x16AAC;          //  the item that is used
constexpr uint32_t PARTY_MENU_AFTER_PARTY = 0x16E1C;

//  Inside the battle's block.
constexpr size_t BATTLERS = 0x000;
constexpr size_t PARTY_SLOTS = 0x002;
constexpr size_t BATTLE_MONS = 0x018;
constexpr size_t BATTLE_MON_BYTES = 0x58;
constexpr size_t OUTCOME = 0x2BE;

//  Inside the save blocks.
constexpr uint32_t SB1_BALLS = 0x430;
constexpr size_t BALL_SLOTS = 13;
constexpr uint32_t FLAG_CHAMPION = 0x82C;

enum BattleFlag : uint32_t{
    LINK_BATTLE = 1u << 1,
    TRAINER_BATTLE = 1u << 3,
    SAFARI_ZONE = 1u << 7,
    CATCHING_LESSON = 1u << 9,
    GHOST_UNVEILED = 1u << 13,
    GHOST_BATTLE = 1u << 15,
    TEACHY_TV = 1u << 16,
};
enum Outcome{
    LOST = 2,
    CAUGHT = 7,
    WON = 1,
};

const int RARE_CANDY = 68;

uint16_t u16_at(const uint8_t* data){
    return (uint16_t)(data[0] | (data[1] << 8));
}
uint32_t u32_at(const uint8_t* data){
    return (uint32_t)u16_at(data) | ((uint32_t)u16_at(data + 2) << 16);
}
bool in_ewram(uint32_t address, uint32_t bytes){
    return address >= 0x02000000 && address <= 0x02040000 - bytes;
}
bool in_rom(uint32_t address){
    return address >= 0x08000000 && address < 0x0A000000;
}

//  The parts of the region map, from 0x58 on. Floors, gates and houses have the
//  number of what they belong to.
constexpr int FIRST_AREA = 0x58;
const char* const AREAS[] = {
    "Pallet Town", "Viridian City", "Pewter City", "Cerulean City", "Lavender Town", "Vermilion City",
    "Celadon City", "Fuchsia City", "Cinnabar Island", "Indigo Plateau", "Saffron City",
    "Route 4", "Route 10",
    "Route 1", "Route 2", "Route 3", "Route 4", "Route 5", "Route 6", "Route 7", "Route 8", "Route 9",
    "Route 10", "Route 11", "Route 12", "Route 13", "Route 14", "Route 15", "Route 16", "Route 17",
    "Route 18", "Route 19", "Route 20", "Route 21", "Route 22", "Route 23", "Route 24", "Route 25",
    "Viridian Forest", "Mt. Moon", "S.S. Anne", "Underground Path", "Underground Path", "Diglett's Cave",
    "Victory Road", "Rocket Hideout", "Silph Co.", "Pokemon Mansion", "Safari Zone", "Pokemon League",
    "Rock Tunnel", "Seafoam Islands", "Pokemon Tower", "Cerulean Cave", "Power Plant",
    "One Island", "Two Island", "Three Island", "Four Island", "Five Island", "Seven Island", "Six Island",
    "Kindle Road", "Treasure Beach", "Cape Brink", "Bond Bridge", "Three Isle Port",
    "Sevii Isle 6", "Sevii Isle 7", "Sevii Isle 8", "Sevii Isle 9",
    "Resort Gorgeous", "Water Labyrinth", "Five Isle Meadow", "Memorial Pillar", "Outcast Island",
    "Green Path", "Water Path", "Ruin Valley", "Trainer Tower", "Canyon Entrance", "Sevault Canyon", "Tanoby Ruins",
    "Sevii Isle 22", "Sevii Isle 23", "Sevii Isle 24",
    "Navel Rock", "Mt. Ember", "Berry Forest", "Icefall Cave", "Rocket Warehouse", "Trainer Tower", "Dotted Hole",
    "Lost Cave", "Pattern Bush", "Altering Cave", "Tanoby Chambers", "Three Isle Path", "Tanoby Key", "Birth Island",
    "Monean Chamber", "Liptoo Chamber", "Weepth Chamber", "Dilford Chamber", "Scufib Chamber", "Rixy Chamber",
    "Viapois Chamber", "Ember Spa", "Celadon Dept. Store",
};

struct ItemName{
    int number;
    //  As rule_words() makes it.
    const char* name;
};
const ItemName ITEM_NAMES[] = {
    {1, "master ball"}, {2, "ultra ball"}, {3, "great ball"}, {4, "poke ball"}, {5, "safari ball"},
    {6, "net ball"}, {7, "dive ball"}, {8, "nest ball"}, {9, "repeat ball"}, {10, "timer ball"},
    {11, "luxury ball"}, {12, "premier ball"},
    {13, "potion"}, {14, "antidote"}, {15, "burn heal"}, {16, "ice heal"}, {17, "awakening"},
    {18, "parlyz heal"}, {19, "full restore"}, {20, "max potion"}, {21, "hyper potion"}, {22, "super potion"},
    {23, "full heal"}, {24, "revive"}, {25, "max revive"}, {26, "fresh water"}, {27, "soda pop"},
    {28, "lemonade"}, {29, "moomoo milk"}, {30, "energypowder"}, {31, "energy root"}, {32, "heal powder"},
    {33, "revival herb"}, {34, "ether"}, {35, "max ether"}, {36, "elixir"}, {37, "max elixir"},
    {38, "lava cookie"}, {44, "berry juice"}, {45, "sacred ash"}, {68, "rare candy"},
    {73, "guard spec"}, {74, "dire hit"}, {75, "x attack"}, {76, "x defend"}, {77, "x speed"},
    {78, "x accuracy"}, {79, "x special"}, {80, "poke doll"}, {81, "fluffy tail"},
    {83, "super repel"}, {84, "max repel"}, {85, "escape rope"}, {86, "repel"},
};

std::string id_of(uint32_t pid, uint32_t ot_id){
    char text[24];
    snprintf(text, sizeof(text), "%08X-%08X", (unsigned int)pid, (unsigned int)ot_id);
    return text;
}

std::string letters_of(const std::string& text){
    std::string letters;
    for (const char ch : text){
        const unsigned char c = (unsigned char)ch;
        if (c < 0x80 && std::isalpha(c)){
            letters += (char)std::toupper(c);
        }
    }
    return letters;
}
//  The game writes the name of the species where there is no nickname.
bool is_nickname(const std::string& nickname, const std::string& species_name, int national){
    if (nickname.empty()){
        return false;
    }
    //  (The NIDORANs have a sign behind it.)
    const std::string species = national == 29 || national == 32 ? "NIDORAN" : letters_of(species_name);
    return letters_of(nickname) != species;
}

Monster monster_of(const FrlgMemory::PartyMon& mon){
    Monster monster;
    monster.id = id_of(mon.pid, mon.ot_id);
    monster.species = mon.national;
    monster.species_name = AIPlaysAll::ClaudePlays::BattleBrain::species_by_number(
        AIPlaysAll::ClaudePlays::BattleBrain::Generation::RUBY_TO_EMERALD, mon.national
    ).name;
    if (is_nickname(mon.nickname, monster.species_name, mon.national)){
        monster.nickname = mon.nickname;
    }
    monster.level = mon.level;
    monster.hp = mon.hp;
    monster.max_hp = mon.max_hp;
    monster.egg = mon.is_egg();
    monster.shiny = mon.is_shiny();
    return monster;
}

bool has(const std::string& words, const char* piece){
    return words.find(piece) != std::string::npos;
}

bool is_english(Language language){
    return language == Language::English || language == Language::None;
}


//  What the save blocks say.
void read_save_blocks(const FrlgMemory::ReadMemory& read, ChallengeSight& sight){
    for (const uint32_t pointer : {
        FrlgMemory::SAVE_BLOCK_POINTERS_ENGLISH, FrlgMemory::SAVE_BLOCK_POINTERS_EUROPEAN,
        FrlgMemory::SAVE_BLOCK_POINTERS_JAPANESE
    }){
        const std::vector<uint8_t> pointers = read(pointer, 8);
        if (pointers.size() != 8){
            continue;
        }
        const uint32_t first = u32_at(pointers.data());
        const uint32_t second = u32_at(pointers.data() + 4);
        if (!in_ewram(first, 0x2000) || !in_ewram(second, FrlgMemory::SB2_ENCRYPTION_KEY + 4)){
            continue;
        }
        const std::vector<uint8_t> head = read(second, FrlgMemory::SB2_GAME_FLAG + 2);
        if (head.size() != FrlgMemory::SB2_GAME_FLAG + 2 || head[FrlgMemory::SB2_GAME_FLAG] != 1 ||
            head[FrlgMemory::SB2_GAME_FLAG + 1] != 0 || head[0x08] > 1
        ){
            continue;
        }
        const std::vector<uint8_t> key = read(second + FrlgMemory::SB2_ENCRYPTION_KEY, 4);
        const std::vector<uint8_t> place = read(first, 6);
        const std::vector<uint8_t> balls = read(first + SB1_BALLS, BALL_SLOTS * 4);
        const std::vector<uint8_t> flags = read(first + FrlgMemory::SB1_FLAGS + FrlgMemory::BADGE_FLAG_BYTE, 2);
        if (key.size() != 4 || place.size() != 6 || balls.size() != BALL_SLOTS * 4 || flags.size() != 2){
            continue;
        }
        char numbers[24];
        snprintf(numbers, sizeof(numbers), "-%05u-%05u", (unsigned int)u16_at(head.data() + 0x0A), (unsigned int)u16_at(head.data() + 0x0C));
        sight.trainer = FrlgMemory::decode_text(head.data(), 8) + numbers;
        sight.map = std::to_string((int)place[4]) + "." + std::to_string((int)place[5]);
        sight.x = (int16_t)u16_at(place.data());
        sight.y = (int16_t)u16_at(place.data() + 2);
        for (size_t slot = 0; slot < BALL_SLOTS; slot++){
            const uint16_t item = u16_at(balls.data() + 4 * slot);
            const uint16_t count = (uint16_t)(u16_at(balls.data() + 4 * slot + 2) ^ u16_at(key.data()));
            sight.balls |= item >= 1 && item <= 12 && count > 0;
        }
        for (int number = 1; number <= 386; number++){
            const size_t bit = (size_t)number - 1;
            if ((head[FrlgMemory::SB2_POKEDEX_OWNED + bit / 8] >> (bit % 8)) & 1){
                sight.owned.push_back(number);
            }
        }
        const bool champion = (flags[1] >> (FLAG_CHAMPION % 8)) & 1;
        sight.limit = challenge_level_limit(flags[0], champion);
        return;
    }
}

void read_battle_facts(
    const FrlgMemory::ReadMemory& read, uint32_t party,
    const FrlgMemory::Snapshot& snapshot, ChallengeSight& sight
){
    const std::vector<uint8_t> flag_bytes = read(party - FLAGS_BEFORE_PARTY, 4);
    const std::vector<uint8_t> block = read(party - BLOCK_BEFORE_PARTY, BLOCK_BYTES);
    if (flag_bytes.size() != 4 || block.size() != BLOCK_BYTES || snapshot.opponents.empty()){
        return;
    }
    const uint32_t flags = u32_at(flag_bytes.data());
    if (flags & (LINK_BATTLE | CATCHING_LESSON | TEACHY_TV)){
        return;
    }
    const FrlgMemory::PartyMon& leader = snapshot.opponents[0];
    sight.battle = id_of(leader.pid, leader.ot_id);
    sight.safari = (flags & SAFARI_ZONE) != 0;
    sight.wild = flags != 0 && (flags & TRAINER_BATTLE) == 0 && ((flags & GHOST_BATTLE) == 0 || (flags & GHOST_UNVEILED) != 0);

    const int battlers = block[BATTLERS];
    const size_t foe_slot = u16_at(block.data() + PARTY_SLOTS + 2);
    if ((battlers != 2 && battlers != 4) || foe_slot >= snapshot.opponents.size()){
        return;
    }
    const auto mon = [&](int battler){
        return block.data() + BATTLE_MONS + BATTLE_MON_BYTES * (size_t)battler;
    };
    const FrlgMemory::PartyMon& foe = snapshot.opponents[foe_slot];
    if (u32_at(mon(1) + 0x48) != foe.pid || u32_at(mon(1) + 0x54) != foe.ot_id){
        //  The battle before this one, still: this one only begins.
        return;
    }
    sight.foe = monster_of(foe);
    sight.outcome = block[OUTCOME];
    sight.in_battle = flags != 0 && sight.outcome == 0;
    if (!sight.in_battle){
        return;
    }
    for (int battler = 0; battler < battlers && !sight.safari; battler += 2){
        sight.fighters.push_back(id_of(u32_at(mon(battler) + 0x48), u32_at(mon(battler) + 0x54)));
        sight.forced |= u16_at(mon(battler) + 0x28) == 0;
    }
    const std::vector<uint8_t> cursor = read(party - CURSOR_BEFORE_PARTY, 1);
    sight.battle_cursor = cursor.size() == 1 ? cursor[0] : 0;
}


}


const Monster* ChallengeSight::first() const{
    if (in_battle){
        for (const Monster& monster : party){
            if (std::find(fighters.begin(), fighters.end(), monster.id) != fighters.end()){
                return &monster;
            }
        }
        return nullptr;
    }
    for (const Monster& monster : party){
        if (!monster.egg && monster.hp > 0){
            return &monster;
        }
    }
    return nullptr;
}

ChallengeSight read_challenge(const FrlgMemory::ReadMemory& read, const FrlgMemory::Snapshot& snapshot){
    ChallengeSight sight;
    if (!snapshot.party_address || snapshot.team.empty()){
        return sight;
    }
    sight.memory = true;
    for (const FrlgMemory::PartyMon& mon : snapshot.team){
        sight.party.push_back(monster_of(mon));
    }
    const uint32_t party = *snapshot.party_address;
    read_save_blocks(read, sight);
    read_battle_facts(read, party, snapshot, sight);

    //  Three of the header's parts are in the cartridge.
    const std::vector<uint8_t> map = read(party + MAP_AFTER_PARTY, 0x15);
    if (map.size() == 0x15 && in_rom(u32_at(map.data())) && in_rom(u32_at(map.data() + 4)) && in_rom(u32_at(map.data() + 8))){
        const int area = map[0x14] - FIRST_AREA;
        if (area >= 0 && area < (int)std::size(AREAS)){
            sight.area = AREAS[area];
        }
    }
    const std::vector<uint8_t> item = read(party + ITEM_AFTER_PARTY, 2);
    if (item.size() == 2 && u16_at(item.data()) < 375){
        sight.item = u16_at(item.data());
    }
    const std::vector<uint8_t> menu = read(party + PARTY_MENU_AFTER_PARTY, 0x0C);
    if (menu.size() == 0x0C && in_rom(u32_at(menu.data())) && menu[9] < sight.party.size()){
        sight.party_cursor = menu[9];
    }
    return sight;
}

int challenge_level_limit(uint8_t badges, bool champion){
    //  The highest level of each leader, in the order of the badges.
    static const int LEADERS[] = {14, 21, 24, 29, 43, 43, 47, 50};
    //  The rival at the end of the Pokemon League.
    static const int LAST = 63;
    if (champion){
        return 0;
    }
    int limit = 0;
    bool next_found = false;
    for (size_t badge = 0; badge < std::size(LEADERS); badge++){
        const bool won = ((badges >> badge) & 1) != 0;
        //  Beaten out of the order: not back to a lower limit.
        if (won || !next_found){
            limit = std::max(limit, LEADERS[badge]);
        }
        next_found |= !won;
    }
    return next_found ? limit : LAST;
}

Item challenge_item(int number){
    return
        number >= 1 && number <= 12 ? Item::BALL :
        number == 24 || number == 25 || number == 33 || number == 45 ? Item::REVIVING :
        (number >= 13 && number <= 32) || number == 38 || number == 44 ? Item::HEALING :
        number == 138 ? Item::OTHER :       //  LEPPA BERRY: PP
        number >= 133 && number <= 142 ? Item::HEALING :
        number == RARE_CANDY ? Item::LEVEL_UP :
        number >= 73 && number <= 81 ? Item::BATTLE_ONLY :
        Item::OTHER;
}

int challenge_item_on_screen(const std::string& words){
    int found = 0;
    size_t longest = 0;
    for (const ItemName& item : ITEM_NAMES){
        const std::string name = std::string(" ") + item.name;
        //  "POTION is in" SUPER POTION as well: the longest one it is.
        if (name.size() > longest && (
            has(words, (name + " is selected ").c_str()) ||
            has(words, (name + " certainly ").c_str()) ||
            has(words, (name + " and you want ").c_str()) ||
            has(words, (name + "s and you want ").c_str())
        )){
            found = item.number;
            longest = name.size();
        }
    }
    return found;
}

std::set<Rule> kept_rules(bool memory, Language language){
    const bool english = is_english(language);
    std::set<Rule> rules{Rule::END_OF_RUN};
    if (english){
        rules.insert({Rule::NO_BATTLE_ITEMS, Rule::NO_BOUGHT_HEALING, Rule::SET_MODE});
    }
    if (english || language == Language::Spanish || language == Language::French ||
        language == Language::German || language == Language::Italian
    ){
        rules.insert(Rule::NICKNAMES);
    }
    if (english && memory){
        rules.insert({Rule::FAINTED_IS_GONE, Rule::FIRST_OF_AREA, Rule::SOLO, Rule::LEVEL_LIMIT});
    }
    return rules;
}

bool asks_for_nickname(const std::string& screen, Language language){
    const std::string words = rule_words(screen);
    return has(words, " a nickname ") ||
        (language == Language::Spanish && has(words, " un mote ")) ||
        (language == Language::French && has(words, " un surnom ")) ||
        (language == Language::German && (has(words, " einen spitznamen ") || has(words, " einen kosenamen "))) ||
        (language == Language::Italian && has(words, " un soprannome "));
}


ClaudeChallenge::ClaudeChallenge(const Rules& rules, Language language, std::string path)
    : m_rules(rules)
    , m_language(language)
    , m_path(std::move(path))
    , m_run(rules)
{
    //  Bulbasaur, Charmander, Squirtle.
    m_run.set_starters({1, 4, 7});
}

void ClaudeChallenge::save(){
    //  (Without the memory it is not known whose run it is: nothing is kept.)
    if (m_path.empty() || m_trainer.empty() || m_run.state() == m_saved){
        return;
    }
    Challenge::save_state(m_path, m_trainer, m_run.state(), m_save_problem);
    if (m_save_problem.empty()){
        m_saved = m_run.state();
    }
}

std::vector<std::string> ClaudeChallenge::begin(const ChallengeSight& sight, bool start_over){
    std::vector<std::string> lines;
    m_memory = sight.memory;
    m_start_over = start_over;
    m_trainer = sight.trainer;
    if (!m_path.empty() && !m_trainer.empty() && !start_over){
        std::string problem;
        Challenge::State state = Challenge::load_state(m_path, m_trainer, problem);
        if (!problem.empty()){
            lines.push_back(problem);
        }
        const bool known = !(state == Challenge::State());
        if (!m_rules.end_of_run){
            //  The player turned that off to go on.
            state.over.clear();
        }
        if (known){
            lines.push_back("The challenge of " + m_trainer + " goes on (" + m_path + ").");
        }
        m_saved = state;
        m_run = Challenge::Run(m_rules, std::move(state));
        m_run.set_starters({1, 4, 7});
    }
    if (m_run.state().families.empty()){
        for (const int species : sight.owned){
            m_run.owns(species);
        }
    }
    //  The battle before the session does not count.
    m_battle = sight.in_battle ? std::string() : sight.battle;
    m_battle_over = true;

    const std::set<Rule> kept = kept_rules(m_memory, m_language);
    for (const Rule rule : Challenge::rules_that_are_on(m_rules)){
        lines.push_back(
            std::string("Challenge rule: ") + Challenge::rule_name(rule) + ". " + (kept.count(rule) != 0
                ? "Kept by the program."
                : rule == Rule::FAINTED_IS_GONE && is_english(m_language)
                    ? "Asked of the AI only, except that the program refuses to use a REVIVE."
                    : "Asked of the AI only.")
        );
    }
    if (!m_memory){
        lines.push_back(
            "The game's memory is not read (a Switch, mGBA without it, or a game without a Pokemon yet): the program does "
            "not know the area, or who fainted, and this run is not saved for the next session."
        );
    }
    return lines;
}

std::string ClaudeChallenge::update(const ChallengeSight& sight){
    if (!sight.memory){
        return std::string();
    }
    std::string news;
    const auto add = [&](const std::string& sentence){
        if (!sentence.empty()){
            news += (news.empty() ? "" : " ") + sentence;
        }
    };
    if (!m_memory){
        //  The first Pokemon is there: its memory was found.
        begin(sight, m_start_over);
        std::string names;
        const std::set<Rule> kept = kept_rules(true, m_language);
        for (const Rule rule : Challenge::rules_that_are_on(m_rules)){
            if (kept.count(rule) != 0){
                names += (names.empty() ? "" : "; ") + std::string(Challenge::rule_name(rule));
            }
        }
        add("The program can read the party now, and keeps these rules itself from here on: " + names + ".");
    }
    if (sight.balls){
        m_run.saw_balls();
    }
    if (!sight.battle.empty() && sight.foe && sight.battle != m_battle){
        m_battle = sight.battle;
        m_battle_over = false;
        if (sight.wild){
            add(m_run.wild_battle(sight.area, *sight.foe));
        }
    }
    const bool ends = !m_battle_over && sight.battle == m_battle && !sight.in_battle && sight.outcome != 0;
    if (ends){
        m_battle_over = true;
        if (sight.wild && sight.foe){
            add(m_run.wild_battle_over(
                sight.area, *sight.foe,
                sight.outcome == CAUGHT ? "caught" : sight.outcome == WON ? "fainted" : "got away"
            ));
        }
    }
    if (ends && sight.outcome == LOST){
        //  (The game heals the party on the way to the Pokemon Center.)
        add(m_run.all_fainted(sight.party, sight.area));
    }else{
        add(m_run.saw_party(sight.party, sight.area));
    }
    const std::string problem = m_save_problem;
    save();
    if (!m_save_problem.empty() && m_save_problem != problem){
        add(m_save_problem);
    }
    return news;
}

std::string ClaudeChallenge::whited_out(){
    if (m_memory){
        //  update() sees it, and who it was.
        return std::string();
    }
    return m_run.all_fainted({}, std::string());
}


std::string ClaudeChallenge::refusal(const std::string& screen, Press press, const ChallengeSight& sight) const{
    if (asks_for_nickname(screen, m_language) && press != Press::A){
        return m_run.why_no_nameless();
    }
    if (press != Press::A || !is_english(m_language)){
        return std::string();
    }
    const std::string words = rule_words(screen);

    //  "Will RED change POKeMON?"
    const size_t will = words.find(" will ");
    if (will != std::string::npos && words.find(" change pokemon ", will) != std::string::npos){
        return m_run.why_no_free_switch();
    }

    //  The bag, with the small menu of an item: "POTION is selected." and USE. Only
    //  in a battle there is no GIVE, TOSS or REGISTER.
    if (has(words, " is selected ")){
        const int item = sight.memory && sight.item != 0 ? sight.item : challenge_item_on_screen(words);
        const bool uses = has(words, " use ");
        const bool in_battle = sight.memory
            ? sight.in_battle
            : uses && !has(words, " give ") && !has(words, " toss ") && !has(words, " register ") && !has(words, " deselect ");
        //  A name that was not read right: a ball all the same.
        const Item kind = item != 0 ? challenge_item(item) : has(words, " ball is selected ") ? Item::BALL : Item::OTHER;
        if (uses){
            const std::string why = m_run.why_not_use(kind, in_battle);
            if (!why.empty()){
                return why;
            }
            if (kind == Item::BALL && sight.memory && sight.in_battle && sight.wild && sight.foe){
                return m_run.why_not_catch(sight.area, *sight.foe);
            }
        }
        return std::string();
    }
    //  The Safari Zone's own menu.
    if (sight.memory && sight.in_battle && sight.safari && sight.foe && sight.battle_cursor == 0 && has(words, " bait ")){
        return m_run.why_not_catch(sight.area, *sight.foe);
    }

    //  The counter of a shop, and the machines on the roof in Celadon City, which sell
    //  nothing but drinks.
    if (has(words, " certainly ") || has(words, " and you want ")){
        return m_run.why_not_buy(challenge_item(challenge_item_on_screen(words)));
    }
    if (has(words, " fresh water ") && has(words, " soda pop ") && has(words, " lemonade ") && !has(words, " give ")){
        return m_run.why_not_buy(Item::HEALING);
    }

    if (!sight.memory){
        return std::string();
    }
    const Monster* const chosen = sight.party_cursor >= 0 && sight.party_cursor < (int)sight.party.size()
        ? &sight.party[(size_t)sight.party_cursor]
        : nullptr;
    //  The party's menu in a battle, with the small menu of one.
    if (sight.in_battle && chosen != nullptr && (has(words, " shift ") || has(words, " send out "))){
        return m_run.why_not_send(*chosen, sight.party, sight.forced, sight.limit);
    }
    if (chosen != nullptr && has(words, " use on which ")){
        return m_run.why_not_use_on(challenge_item(sight.item), *chosen, sight.limit);
    }
    //  The nurse: "... heal your POKeMON back to perfect health?"
    if (has(words, " perfect health ")){
        return m_run.why_not_heal(sight.party);
    }
    return std::string();
}

std::string ClaudeChallenge::heal_refusal(const ChallengeSight& sight) const{
    return sight.memory ? m_run.why_not_heal(sight.party) : std::string();
}

std::string ClaudeChallenge::battle_refusal(const ChallengeSight& sight, bool runs) const{
    return !sight.memory || !sight.in_battle || runs ? std::string() : routine_refusal(sight);
}
std::string ClaudeChallenge::routine_refusal(const ChallengeSight& sight) const{
    if (!m_run.somebody_may_fight(sight.party, sight.limit)){
        //  The game goes on no other way.
        return std::string();
    }
    if (const Monster* const fighter = sight.first()){
        const std::string why = m_run.why_not_fight(*fighter, sight.limit);
        if (!why.empty()){
            return why + ". Switch with the buttons" + (sight.wild ? ", or run" : "");
        }
    }
    if (m_rules.solo){
        //  (The others only come in when the starter has fainted.)
        return std::string();
    }
    for (const Monster& monster : sight.party){
        if (monster.egg || monster.hp == 0){
            continue;
        }
        const std::string why = m_run.why_not_fight(monster, sight.limit);
        if (!why.empty()){
            return "the program's own routine could send in one that may not fight: " + why +
                ". Fight this battle with the buttons, and put that one in the PC later";
        }
    }
    return std::string();
}

bool ClaudeChallenge::stops_for_wild(const ChallengeSight& sight) const{
    if (!sight.memory || sight.in_battle || sight.map.empty() || !is_english(m_language)){
        return false;
    }
    return m_run.area_is_free(sight.area) || !routine_refusal(sight).empty();
}

bool ClaudeChallenge::runs_from_wild(const ChallengeSight& sight) const{
    const Monster* const first = sight.memory ? sight.first() : nullptr;
    return m_rules.level_limit && first != nullptr && sight.limit > 0 && first->level >= sight.limit;
}

BattleLimits ClaudeChallenge::battle_limits(const ChallengeSight& sight) const{
    BattleLimits limits;
    limits.may_not_fight = [this, limit = sight.limit, party = sight.party, forced = sight.forced](const FrlgMemory::PartyMon& mon){
        return m_run.why_not_send(monster_of(mon), party, forced, limit);
    };
    if (sight.memory && sight.wild && sight.foe){
        limits.may_not_catch = m_run.why_not_catch(sight.area, *sight.foe);
    }
    return limits;
}

void ClaudeChallenge::give_way(ClaudeRules& rules) const{
    if (m_rules.nicknames){
        rules.no_nickname = false;
    }
    if (m_rules.fainted_is_gone || m_rules.solo || m_rules.level_limit){
        rules.no_team_order = false;
    }
}

bool ClaudeChallenge::may_store(const std::string& screen) const{
    return (m_rules.fainted_is_gone || m_rules.level_limit) && is_english(m_language) && has(rule_words(screen), " store ");
}

std::string ClaudeChallenge::instructions() const{
    std::string text = m_run.rules_words(kept_rules(m_memory, m_language));
    if (m_rules.fainted_is_gone || m_rules.level_limit){
        text +=
            "- To put a Pokemon in the PC: in a Pokemon Center stand in front of the PC beside the counter, press A, choose "
            "the first PC in the list, then DEPOSIT POKeMON, the Pokemon, STORE and a box. The last one that can fight "
            "cannot be put away. For this you may use the PC's boxes, for nothing else.\n";
    }
    if (m_rules.first_of_area && m_memory){
        text +=
            "- In an area whose first Pokemon is still to come, walk stops when a wild battle starts, for you to catch it: "
            "make it weak with press (FIGHT), then BAG, the pocket with the balls, a ball, USE. battle would knock it out.\n";
    }
    return text;
}

std::string ClaudeChallenge::state_words(const ChallengeSight& sight) const{
    return m_run.state_words(sight.area, sight.limit);
}



ClaudeChallengeOption::ClaudeChallengeOption()
    : GroupOption(
        "Challenge rules",
        LockMode::LOCK_WHILE_RUNNING,
        GroupOption::EnableMode::ALWAYS_ENABLED,
        false,
        false
    )
    , FAINTED_IS_GONE(
        "<b>A Pok\xC3\xA9mon that fainted may not be used again</b> (Nuzlocke). Experimental, as all of these. In the emulator "
        "mGBA the program keeps this rule itself: it refuses the button press that breaks it. On a Switch it only sees the "
        "picture: there it refuses a REVIVE, and the rest is asked of the AI only. In a game that is not in English most "
        "rules are asked of the AI only: at the start the log says which.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , FIRST_OF_AREA(
        "<b>Only the first wild Pok\xC3\xA9mon of each area may be caught.</b> Counts from the first ball on. Kept by the program "
        "in mGBA. On a Switch: asked of the AI only.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , SPECIES_CLAUSE(
        "<b>With the rule above: a species you already have does not count as the first</b> (nor another one of its family).",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , SHINY_EXCEPTION(
        "<b>With the rule above: a shiny Pok\xC3\xA9mon may always be caught</b>",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , NICKNAMES(
        "<b>Every Pok\xC3\xA9mon gets a nickname.</b> The program refuses a NO to the question. The AI writes the name.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , SOLO(
        "<b>Solo run: only the starter fights.</b> Others may come along for the HM moves. Kept by the program in mGBA. On a "
        "Switch: asked of the AI only.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , NO_BATTLE_ITEMS(
        "<b>No items in battle</b>, except for a ball. Kept by the program.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , NO_BOUGHT_HEALING(
        "<b>No healing items from a shop.</b> Kept by the program. (The AI only buys anything at all when \"No buying or "
        "selling\" is off.)",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , LEVEL_LIMIT(
        "<b>Level limit: nobody above the next gym leader's highest level</b> (14, 21, 24, 29, 43, 43, 47, 50, and 63 for the "
        "Pok\xC3\xA9mon League). Kept by the program in mGBA. On a Switch: asked of the AI only.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , SET_MODE(
        "<b>No free switch between a trainer's Pok\xC3\xA9mon</b> (as with the battle style SET). Kept by the program.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , END_OF_RUN(
        "<b>End the run when all have fainted.</b> The session stops, and in mGBA the same game does not go on in the next one.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , START_OVER(
        "<b>Start the challenge over</b> at each start: forget who fainted and which areas are used. Off: it goes on where it "
        "was, for each game (trainer) by itself. Only mGBA remembers it.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
{
    PA_ADD_OPTION(FAINTED_IS_GONE);
    PA_ADD_OPTION(FIRST_OF_AREA);
    PA_ADD_OPTION(SPECIES_CLAUSE);
    PA_ADD_OPTION(SHINY_EXCEPTION);
    PA_ADD_OPTION(NICKNAMES);
    PA_ADD_OPTION(SOLO);
    PA_ADD_OPTION(NO_BATTLE_ITEMS);
    PA_ADD_OPTION(NO_BOUGHT_HEALING);
    PA_ADD_OPTION(LEVEL_LIMIT);
    PA_ADD_OPTION(SET_MODE);
    PA_ADD_OPTION(END_OF_RUN);
    PA_ADD_OPTION(START_OVER);
}

Challenge::Rules ClaudeChallengeOption::rules() const{
    Challenge::Rules rules;
    rules.fainted_is_gone = FAINTED_IS_GONE;
    rules.first_of_area = FIRST_OF_AREA;
    rules.species_clause = SPECIES_CLAUSE;
    rules.shiny_exception = SHINY_EXCEPTION;
    rules.nicknames = NICKNAMES;
    rules.solo = SOLO;
    rules.no_battle_items = NO_BATTLE_ITEMS;
    rules.no_bought_healing = NO_BOUGHT_HEALING;
    rules.level_limit = LEVEL_LIMIT;
    rules.set_mode = SET_MODE;
    rules.end_of_run = END_OF_RUN;
    return rules;
}



//  ---- Tests: a game's memory is written the way the game keeps it, then read.
namespace{


void put_u16(uint8_t* data, uint32_t value){
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
}
void put_u32(uint8_t* data, uint32_t value){
    put_u16(data, value);
    put_u16(data + 2, value >> 16);
}
//  In the game's letters. "ends": what comes after them.
void put_text(uint8_t* data, const std::string& text){
    size_t at = 0;
    for (const char ch : text){
        data[at++] = (uint8_t)(0xBB + (ch - 'A'));
    }
    data[at] = 0xFF;
}

struct TestMon{
    uint32_t pid;           //  A multiple of 24: then the parts are in their first order.
    uint16_t species;
    std::string nickname;
    uint8_t level;
    uint16_t hp;
};
constexpr uint32_t TEST_TRAINER = 0x00020001;

class TestGame{
public:
    static constexpr uint32_t EWRAM = 0x02000000;
    static constexpr uint32_t IWRAM = 0x03000000;
    static constexpr uint32_t PARTY = 0x02024284;
    static constexpr uint32_t SB1 = 0x02025000 + 0x534;
    static constexpr uint32_t SB2 = 0x02024588;
    static constexpr uint32_t BLOCK = 0x02023BCC;
    static constexpr uint32_t KEY = 0x12345678;

    std::vector<uint8_t> ewram = std::vector<uint8_t>(0x40000, 0);
    std::vector<uint8_t> iwram = std::vector<uint8_t>(0x8000, 0);

    uint8_t* at(uint32_t address){
        return address >= IWRAM ? iwram.data() + (address - IWRAM) : ewram.data() + (address - EWRAM);
    }

    TestGame(){
        put_u32(at(0x03005008), SB1);
        put_u32(at(0x0300500C), SB2);
        put_text(at(SB2), "RED");
        put_u16(at(SB2 + 0x0A), 1);
        put_u16(at(SB2 + 0x0C), 2);
        *at(SB2 + 0xAC) = 1;
        put_u32(at(SB2 + 0xF20), KEY);
        put_u16(at(SB1), 7);
        put_u16(at(SB1 + 2), 9);
        *at(SB1 + 4) = 3;
        *at(SB1 + 5) = 19;
        put_u16(at(SB1 + 0x430), 4);
        put_u16(at(SB1 + 0x432), 0 ^ (KEY & 0xFFFF));
        put_u32(at(0x02036DFC), 0x08400000);
        put_u32(at(0x02036E00), 0x08400010);
        put_u32(at(0x02036E04), 0x08400020);
        area(0x65);
        put_u32(at(0x0203B0A0), 0x08123457);
    }
    void area(int number){ *at(0x02036DFC + 0x14) = (uint8_t)number; }
    void balls(int count){ put_u16(at(SB1 + 0x432), (uint32_t)count ^ (KEY & 0xFFFF)); }
    void badges(uint8_t bits){ *at(SB1 + 0xEE0 + 0x104) = bits; }
    void item(int number){ put_u16(at(0x0203AD30), (uint32_t)number); }
    void party_cursor(int slot){ *at(0x0203B0A9) = (uint8_t)slot; }
    void battle_cursor(int place){ *at(0x02023FF8) = (uint8_t)place; }
    void mon(uint32_t address, const TestMon& mon){
        uint8_t* const data = at(address);
        std::fill(data, data + 100, (uint8_t)0);
        put_u32(data, mon.pid);
        put_u32(data + 4, TEST_TRAINER);
        put_text(data + 8, mon.nickname);
        uint8_t plain[48] = {};
        put_u16(plain, mon.species);
        put_u16(plain + 12, 33);
        uint32_t sum = 0;
        for (size_t place = 0; place < 48; place += 2){
            sum += u16_at(plain + place);
        }
        put_u16(data + 0x1C, sum);
        for (size_t place = 0; place < 48; place += 4){
            put_u32(data + 0x20 + place, u32_at(plain + place) ^ mon.pid ^ TEST_TRAINER);
        }
        data[0x54] = mon.level;
        put_u16(data + 0x56, mon.hp);
        put_u16(data + 0x58, 40);
    }
    void party(const std::vector<TestMon>& team){
        std::fill(at(PARTY), at(PARTY) + 600, (uint8_t)0);
        for (size_t slot = 0; slot < team.size(); slot++){
            mon(PARTY + (uint32_t)(100 * slot), team[slot]);
        }
    }
    //  "flags": what battle it is.
    void battle(const TestMon& mine, const TestMon& foe, uint32_t flags){
        mon(PARTY - 600, foe);
        put_u32(at(0x02022B4C), flags);
        *at(BLOCK) = 2;
        *at(BLOCK + 0x2BE) = 0;
        const TestMon* const both[] = {&mine, &foe};
        for (size_t battler = 0; battler < 2; battler++){
            uint8_t* const data = at(BLOCK + 0x18 + (uint32_t)(0x58 * battler));
            put_u16(data, both[battler]->species);
            put_u16(data + 0x28, both[battler]->hp);
            put_u32(data + 0x48, both[battler]->pid);
            put_u32(data + 0x54, TEST_TRAINER);
        }
    }
    void ends(int outcome){ *at(BLOCK + 0x2BE) = (uint8_t)outcome; }

    FrlgMemory::ReadMemory reader() const{
        return [this](uint32_t address, size_t bytes){
            std::vector<uint8_t> out(bytes, 0);
            for (size_t index = 0; index < bytes; index++){
                const uint64_t source = (uint64_t)address + index;
                if (source >= EWRAM && source < EWRAM + ewram.size()){
                    out[index] = ewram[(size_t)(source - EWRAM)];
                }else if (source >= IWRAM && source < IWRAM + iwram.size()){
                    out[index] = iwram[(size_t)(source - IWRAM)];
                }
            }
            return out;
        };
    }
    FrlgMemory::Snapshot snapshot() const{ return FrlgMemory::read_snapshot(reader()); }
    ChallengeSight sight() const{ return read_challenge(reader(), snapshot()); }
};


class Test_ClaudeChallenge : public UnitTest{
public:
    Test_ClaudeChallenge()
        : UnitTest("PokemonFRLG::ClaudeChallenge - challenge rules, from the game's memory and the words on the screen")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        using Press = ClaudeChallenge::Press;
        const uint32_t wild = 0x04;
        const uint32_t trainer = 0x0C;
        const TestMon charmander{24, 4, "EMBER", 12, 30};
        const TestMon pidgey{48, 16, "PIDGEY", 8, 20};
        const TestMon rattata{72, 19, "RATTATA", 3, 14};
        const TestMon spearow{96, 21, "SPEAROW", 4, 15};
        const TestMon pidgeotto{120, 17, "PIDGEOTTO", 16, 40};

        {
            //  What is read.
            TestGame game;
            game.party({charmander, pidgey});
            ChallengeSight sight = game.sight();
            check(sight.memory && sight.trainer == "RED-00001-00002" && sight.area == "Route 1" && sight.map == "3.19" &&
                sight.x == 7 && sight.y == 9, "who and where: " + sight.trainer + ", " + sight.area + ", " + sight.map);
            check(sight.party.size() == 2 && sight.party[0].nickname == "EMBER" && sight.party[0].name() == "EMBER (Charmander)" &&
                sight.party[1].nickname.empty() && sight.party[1].species == 16, "the party");
            check(!sight.balls && sight.limit == 14 && !sight.in_battle && sight.battle.empty() && !sight.foe, "nothing yet");
            game.balls(5);
            game.badges(0x01);
            game.area(0x7F);
            *game.at(TestGame::SB2 + 0x28) = 0x08;
            sight = game.sight();
            check(sight.balls && sight.limit == 21 && sight.area == "Mt. Moon" && sight.owned == std::vector<int>{4}, "balls, a badge, a cave");
            game.area(0xC4);
            check(game.sight().area == "Celadon Dept. Store", "the last area");
            game.area(0xC5);
            check(game.sight().area.empty(), "no such area");
            game.area(0x57);
            check(game.sight().area.empty(), "nor this one");
            game.area(0x65);
            put_u32(game.at(0x02036DFC), 0x12345678);
            check(game.sight().area.empty(), "that is not a map");
            game.battle(charmander, rattata, wild);
            sight = game.sight();
            check(sight.in_battle && sight.wild && !sight.safari && !sight.forced && sight.foe && sight.foe->species == 19 &&
                sight.fighters.size() == 1 && sight.first() != nullptr && sight.first()->species == 4, "a wild battle");
            game.ends(1);
            check(!game.sight().in_battle && game.sight().outcome == 1 && game.sight().foe, "it is over");
            game.battle(pidgey, rattata, trainer);
            check(game.sight().in_battle && !game.sight().wild && game.sight().first()->species == 16, "a trainer's");
            put_u32(game.at(TestGame::BLOCK + 0x18 + 0x58 + 0x48), 999);
            check(!game.sight().in_battle && !game.sight().foe, "another Pokemon than in the party");
            game.battle(charmander, rattata, wild | (1u << 9));
            check(game.sight().battle.empty(), "the lesson in catching");
            check(!read_challenge([](uint32_t, size_t){ return std::vector<uint8_t>(); }, game.snapshot()).in_battle, "nothing is read");
            check(!read_challenge(game.reader(), FrlgMemory::Snapshot()).memory, "no party");
        }
        {
            check(challenge_level_limit(0x00, false) == 14 && challenge_level_limit(0x01, false) == 21 &&
                challenge_level_limit(0x03, false) == 24 && challenge_level_limit(0x07, false) == 29 &&
                challenge_level_limit(0x0F, false) == 43 && challenge_level_limit(0x3F, false) == 47 &&
                challenge_level_limit(0x7F, false) == 50 && challenge_level_limit(0xFF, false) == 63 &&
                challenge_level_limit(0xFF, true) == 0, "the limits");
            check(challenge_level_limit(0x17, false) == 43, "Koga before Erika");
            check(challenge_item(4) == Item::BALL && challenge_item(13) == Item::HEALING && challenge_item(24) == Item::REVIVING &&
                challenge_item(33) == Item::REVIVING && challenge_item(34) == Item::OTHER && challenge_item(68) == Item::LEVEL_UP &&
                challenge_item(75) == Item::BATTLE_ONLY && challenge_item(86) == Item::OTHER && challenge_item(0) == Item::OTHER, "the items");
            const auto item = [](const char* screen){ return challenge_item_on_screen(rule_words(screen)); };
            check(item("SUPER POTION is selected. USE CANCEL") == 22 && item("POTION is\nselected.") == 13 &&
                item("POK\xC3\xA9 BALL is selected.") == 4 && item("ANTIDOTE? Certainly. How many would you like?") == 14 &&
                item("POTION, and you want 3. That will be 900. Okay?") == 13 && item("a POTION on the ground") == 0, "their names");
            check(asks_for_nickname("Give a nickname to the captured PIDGEY?", Language::English) &&
                !asks_for_nickname("PIDGEY's nickname?", Language::English) &&
                asks_for_nickname("\xC2\xBFQuieres ponerle un mote a PIKACHU?", Language::Spanish), "the question for a name");
            check(kept_rules(true, Language::English).size() == 9 && kept_rules(false, Language::English).size() == 5 &&
                kept_rules(true, Language::Japanese).size() == 1 && kept_rules(false, Language::French).count(Rule::NICKNAMES) == 1, "who keeps what");
        }

        const char* const BALL = "POK\xC3\xA9 BALL is selected. USE CANCEL";
        const char* const SHIFT = "Do what with this PKMN? SHIFT SUMMARY CANCEL";
        {
            //  A Nuzlocke, a battle after the other.
            Challenge::Rules rules;
            rules.fainted_is_gone = true;
            rules.first_of_area = true;
            rules.species_clause = true;
            rules.end_of_run = true;
            TestGame game;
            game.party({charmander, pidgey});
            ClaudeChallenge challenge(rules, Language::English, "");
            const std::vector<std::string> lines = challenge.begin(game.sight(), false);
            check(lines.size() == 3 && lines[0] == "Challenge rule: a Pokemon that fainted may not be used again. Kept by the program.",
                "the log at the start: " + (lines.empty() ? std::string("nothing") : lines[0]));
            check(challenge.update(game.sight()).empty() && !challenge.stops_for_wild(game.sight()), "no ball yet: Route 1 does not count");
            game.balls(5);
            check(challenge.update(game.sight()).empty() && challenge.stops_for_wild(game.sight()), "a ball: Route 1 is free");
            check(challenge.state_words(game.sight()).find("Route 1 is still free") != std::string::npos, "the state");

            game.battle(charmander, pidgeotto, wild);
            std::string news = challenge.update(game.sight());
            check(news.find("family that you have already") != std::string::npos, "a Pidgeotto: " + news);
            check(challenge.refusal(BALL, Press::A, game.sight()).find("family") != std::string::npos, "no ball at it");
            game.ends(4);
            check(challenge.update(game.sight()).empty() && challenge.stops_for_wild(game.sight()), "ran: still free");

            game.battle(charmander, rattata, wild);
            news = challenge.update(game.sight());
            check(news.find("Rattata is the first wild Pokemon of Route 1") != std::string::npos, "the first: " + news);
            check(challenge.refusal(BALL, Press::A, game.sight()).empty(), "a ball at it");
            std::string advice = battle_advice(game.reader(), game.snapshot(), challenge.battle_limits(game.sight()));
            check(advice.find("may not be caught") == std::string::npos, "the advice: " + advice);
            game.ends(1);
            news = challenge.update(game.sight());
            check(news.find("fainted: nothing more may be caught") != std::string::npos && !challenge.stops_for_wild(game.sight()), "it fainted: " + news);

            game.battle(charmander, spearow, wild);
            news = challenge.update(game.sight());
            check(news.find("Not the first wild Pokemon of Route 1") != std::string::npos, "the next one: " + news);
            const std::string why = challenge.refusal(BALL, Press::A, game.sight());
            check(why == "Spearow is not the first wild Pokemon of Route 1, that was Rattata (challenge rule: only the first wild "
                "Pokemon of each area may be caught)", "why: " + why);
            check(challenge.refusal(BALL, Press::OTHER, game.sight()).empty(), "B is fine");
            check(challenge.refusal("POTION is selected. USE CANCEL", Press::A, [&]{ game.item(13); return game.sight(); }()).empty(), "a POTION is allowed here");
            game.item(24);
            check(!challenge.refusal("REVIVE is selected. USE CANCEL", Press::A, game.sight()).empty(), "a REVIVE is not");
            game.ends(1);
            (void)challenge.update(game.sight());

            //  PIDGEY faints, and something heals it.
            TestMon down = pidgey;
            down.hp = 0;
            game.party({charmander, down});
            game.battle(charmander, spearow, trainer);
            news = challenge.update(game.sight());
            check(news.find("Pidgey fainted and is gone for good") != std::string::npos, "it fainted: " + news);
            check(!challenge.heal_refusal(game.sight()).empty() &&
                !challenge.refusal("Would you like me to heal your POKEMON back to perfect health?", Press::A, game.sight()).empty(), "the nurse");
            check(challenge.battle_refusal(game.sight(), false).empty(), "at 0 HP nobody can send it in");
            game.party({charmander, pidgey});
            game.party_cursor(1);
            check(challenge.refusal(SHIFT, Press::A, game.sight()).find("gone for good") != std::string::npos, "it may not come in");
            game.party_cursor(0);
            check(challenge.refusal(SHIFT, Press::A, game.sight()).empty(), "the other one may");
            check(challenge.battle_refusal(game.sight(), false).find("could send in") != std::string::npos &&
                challenge.battle_refusal(game.sight(), true).empty(), "the routine does not know it");
            check(!battle_limits_let_in(challenge, game, 1) && battle_limits_let_in(challenge, game, 0), "the advice does");
            game.battle(pidgey, spearow, trainer);
            check(challenge.battle_refusal(game.sight(), false).find("Switch with the buttons") != std::string::npos, "it is out");

            //  Everybody faints, and the game heals them.
            game.party({charmander});
            game.battle(charmander, rattata, wild);
            (void)challenge.update(game.sight());
            game.ends(2);
            news = challenge.update(game.sight());
            check(news.find("The run is over") != std::string::npos && challenge.over(), "whited out: " + news);
        }
        {
            //  The Safari Zone.
            Challenge::Rules rules;
            rules.first_of_area = true;
            TestGame game;
            game.party({charmander});
            game.balls(1);
            game.area(0x88);
            ClaudeChallenge challenge(rules, Language::English, "");
            (void)challenge.begin(game.sight(), false);
            game.battle(charmander, rattata, wild | (1u << 7));
            (void)challenge.update(game.sight());
            game.ends(6);
            (void)challenge.update(game.sight());
            game.battle(charmander, spearow, wild | (1u << 7));
            (void)challenge.update(game.sight());
            check(challenge.refusal("BALL BAIT ROCK RUN", Press::A, game.sight()).find("not the first wild Pokemon of Safari Zone") != std::string::npos,
                "a SAFARI BALL");
            game.battle_cursor(1);
            check(challenge.refusal("BALL BAIT ROCK RUN", Press::A, game.sight()).empty(), "bait");
        }
        {
            //  A solo run with a level limit.
            Challenge::Rules rules;
            rules.solo = true;
            rules.level_limit = true;
            rules.end_of_run = true;
            TestGame game;
            game.party({pidgey, charmander});
            ClaudeChallenge challenge(rules, Language::English, "");
            (void)challenge.begin(game.sight(), false);
            check(challenge.update(game.sight()).find("EMBER (Charmander) is taken for the starter") != std::string::npos, "the starter");
            check(challenge.stops_for_wild(game.sight()), "another one is in front");
            game.party({charmander, pidgey});
            check(!challenge.stops_for_wild(game.sight()) && !challenge.runs_from_wild(game.sight()), "the starter is");
            game.battle(charmander, spearow, trainer);
            game.party_cursor(1);
            check(challenge.refusal(SHIFT, Press::A, game.sight()).find("not the starter") != std::string::npos, "nobody else comes in");
            check(challenge.battle_refusal(game.sight(), false).empty(), "the routine may fight");
            TestMon down = charmander;
            down.hp = 0;
            game.battle(down, spearow, trainer);
            game.party({down, pidgey});
            check(challenge.refusal("Do what with this PKMN? SEND OUT SUMMARY CANCEL", Press::A, game.sight()).empty(), "the game wants another one");
            check(challenge.update(game.sight()).find("The starter fainted. The run is over.") != std::string::npos, "that is the end");

            TestMon strong = charmander;
            strong.level = 15;
            game.party({strong});
            game.ends(1);
            check(challenge.runs_from_wild(game.sight()) && !challenge.stops_for_wild(game.sight()), "above the limit, and nobody else may fight");
            game.item(68);
            game.party_cursor(0);
            check(!challenge.refusal("Use on which POKEMON?", Press::A, game.sight()).empty(), "RARE CANDY");
            game.badges(1);
            check(challenge.refusal("Use on which POKEMON?", Press::A, game.sight()).empty() && !challenge.runs_from_wild(game.sight()), "after a badge");
        }
        {
            //  One of the party is above the limit: the program's own routine could
            //  send it in.
            Challenge::Rules rules;
            rules.level_limit = true;
            TestGame game;
            game.party({charmander, pidgeotto});
            ClaudeChallenge challenge(rules, Language::English, "");
            (void)challenge.begin(game.sight(), false);
            check(challenge.stops_for_wild(game.sight()) && !challenge.runs_from_wild(game.sight()) &&
                challenge.battle_refusal(game.sight(), false).empty(), "walk stops for a battle");
            game.battle(charmander, rattata, wild);
            check(challenge.battle_refusal(game.sight(), false).find("PIDGEOTTO") == std::string::npos &&
                challenge.battle_refusal(game.sight(), false).find("Pidgeotto is level 16, above the limit of 14") != std::string::npos &&
                challenge.battle_refusal(game.sight(), true).empty(), "that battle");
        }
        {
            //  A new game: its memory is found with the first Pokemon.
            Challenge::Rules rules;
            rules.first_of_area = true;
            rules.solo = true;
            TestGame game;
            ClaudeChallenge challenge(rules, Language::English, "");
            check(challenge.begin(game.sight(), false)[0].find("Asked of the AI only.") != std::string::npos &&
                challenge.update(game.sight()).empty(), "no Pokemon yet");
            game.party({charmander});
            const std::string news = challenge.update(game.sight());
            check(news.find("keeps these rules itself from here on: only the") != std::string::npos &&
                news.find("taken for the starter") != std::string::npos, "the first one: " + news);
            check(challenge.instructions().find("The program cannot see this") == std::string::npos &&
                challenge.update(game.sight()).empty(), "from then on as always");
        }
        {
            //  The words alone, as on a Switch.
            Challenge::Rules rules;
            rules.fainted_is_gone = true;
            rules.first_of_area = true;
            rules.no_battle_items = true;
            rules.no_bought_healing = true;
            rules.set_mode = true;
            rules.nicknames = true;
            rules.end_of_run = true;
            ClaudeChallenge challenge(rules, Language::English, "");
            const ChallengeSight none;
            const std::vector<std::string> lines = challenge.begin(none, false);
            check(lines.size() == 8 && lines[0].find("Asked of the AI only, except") != std::string::npos &&
                lines[1].find("Asked of the AI only.") != std::string::npos && lines[3].find("Kept by the program.") != std::string::npos, "the log");
            const auto refused = [&](const char* screen, Press press = Press::A){
                return !challenge.refusal(screen, press, none).empty();
            };
            check(refused("POTION is selected. USE CANCEL") && !refused("POTION is selected. USE GIVE TOSS CANCEL") &&
                refused("X ATTACK is selected. USE CANCEL") && !refused(BALL) && !refused("P0KF BALL is selected. USE CANCEL") &&
                refused("P0T10N is selected. USE CANCEL"), "an item in battle");
            check(refused("REVIVE is selected. USE GIVE TOSS CANCEL") && refused("MAX REVIVE is selected. USE CANCEL"), "a REVIVE");
            check(!refused("BICYCLE is selected. USE REGISTER CANCEL"), "the BICYCLE");
            check(refused("POTION? Certainly. How many would you like?") && refused("SUPER POTION, and you want 2. That will be 1400. Okay?") &&
                !refused("POK\xC3\xA9 BALL? Certainly. How many would you like?") && !refused("REPEL, and you want 2. That will be 700. Okay?"), "the shop");
            check(refused("FRESH WATER 200 SODA POP 300 LEMONADE 350 CANCEL"), "the drinks");
            check(refused("BROCK is about to use ONIX. Will RED change POK\xC3\xA9MON? YES NO") &&
                !refused("BROCK is about to use ONIX. Will RED change POK\xC3\xA9MON? YES NO", Press::OTHER) &&
                !refused("What will CHARMANDER do? FIGHT BAG POK\xC3\xA9MON RUN"), "the free switch");
            check(!refused("Give a nickname to the captured PIDGEY?") && refused("Give a nickname to the captured PIDGEY?", Press::OTHER) &&
                !refused("PIDGEY's nickname?", Press::OTHER), "the nickname");
            check(!refused(SHIFT) && challenge.update(none).empty() && !challenge.stops_for_wild(none), "what cannot be seen is let through");
            ClaudeRules options = ClaudeRules::all();
            challenge.give_way(options);
            check(!options.no_nickname && !options.no_team_order && options.no_release && options.no_shop &&
                challenge.may_store("STORE SUMMARY MARK RELEASE CANCEL") && !challenge.may_store("Release this POKEMON?"), "the options that give way");
            check(challenge.whited_out().find("The run is over") != std::string::npos && challenge.over(), "whited out");

            ClaudeChallenge spanish(rules, Language::Spanish, "");
            (void)spanish.begin(none, false);
            check(!spanish.refusal("\xC2\xBFQuieres ponerle un mote a PIKACHU?", Press::OTHER, none).empty() &&
                spanish.refusal("POTION is selected. USE CANCEL", Press::A, none).empty(), "a game in Spanish");
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }

private:
    static bool battle_limits_let_in(const ClaudeChallenge& challenge, const TestGame& game, size_t slot){
        return challenge.battle_limits(game.sight()).may_not_fight(game.snapshot().team[slot]).empty();
    }
};


}  // namespace

void add_tests_ClaudeChallenge(UnitTestDatabase& database){
    database.add<Test_ClaudeChallenge>();
}

}
}
}
