/*  AIPlaysAll Auto Story of the DS games: what the game is doing
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <utility>
#include "DsStory_Memory.h"
#include "DsStory_Memory_Layout.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


//
//  Pokemon Platinum (US)
//

namespace{

constexpr uint32_t ANY = ApplicationEntry::ANY_OVERLAY;

constexpr ApplicationEntry PLATINUM_APPLICATIONS[] = {
    //  From the main program, whatever overlay it takes along.
    {0x0203D1B8, ANY, Scene::BATTLE},
    {0x0207E0B8, ANY, Scene::PARTY_MENU},
    {0x0208C330, ANY, Scene::SUMMARY},
    {0x0208694C, ANY, Scene::NAMING},
    {0x02097944, ANY, Scene::MAIL},
    {0x02098218, ANY, Scene::EGG_HATCH},

    {0x021D0D80, 57, Scene::LOADING},
    {0x021D0DC8, 57, Scene::LOADING},
    {0x021D0E1C, 57, Scene::LOADING},
    {0x021D2D08, 77, Scene::OPENING},
    {0x021D0D80, 77, Scene::TITLE},
    {0x0222BD70, 97, Scene::MAIN_MENU},
    {0x021D0D80, 73, Scene::ROWAN_INTRO},
    {0x021D3250, 73, Scene::ROWAN_INTRO_TV},

    {0x0223B5A0, 84, Scene::BAG},
    {0x021D0D80, 74, Scene::OPTIONS},
    {0x0223B140, 71, Scene::TRAINER_CARD},
    {0x021D0D80, 21, Scene::POKEDEX},
    {0x021D0D80, 81, Scene::JOURNAL},
    {0x021D0D80, 80, Scene::TOWN_MAP},
    {0x021D0D80, 19, Scene::PC_BOXES},
    {0x021D0D80, 78, Scene::CHOOSE_STARTER},
    {0x021D0D80, 91, Scene::MOVE_TUTOR},
    {0x0223B140, 86, Scene::HALL_OF_FAME},
    {0x021D0D80, 99, Scene::CREDITS},
    {0x021D0D80, 93, Scene::CUTSCENE},      //  boats
    {0x021D111C, 93, Scene::CUTSCENE},
    {0x02246C20, 95, Scene::CUTSCENE},      //  a trade
    {0x021D0D80, 100, Scene::CUTSCENE},     //  Spear Pillar
    {0x021D0D80, 120, Scene::CUTSCENE},     //  television in the library
    {0x021D0D80, 121, Scene::CUTSCENE},     //  into the Distortion World
};

constexpr FieldTaskEntry PLATINUM_FIELD_TASKS[] = {
    {0x0203E950, FieldTask::SCRIPT},
    {0x0203AC44, FieldTask::START_MENU},
    {0x020509F0, FieldTask::APPLICATION},
    {0x0224CEAC, FieldTask::SHOP},
    {0x0209AC14, FieldTask::SHOP},          //  selling: the bag on top of the shop
    {0x0203E4F8, FieldTask::SHOP},

    {0x02053570, FieldTask::MAP_CHANGE},
    {0x020535E8, FieldTask::MAP_CHANGE},
    {0x02053718, FieldTask::MAP_CHANGE},
    {0x02053878, FieldTask::MAP_CHANGE},
    {0x02053930, FieldTask::MAP_CHANGE},
    {0x02053A04, FieldTask::MAP_CHANGE},
    {0x02053B44, FieldTask::MAP_CHANGE},
    {0x02053BD4, FieldTask::MAP_CHANGE},
    {0x02053BE4, FieldTask::MAP_CHANGE},
    {0x02053C28, FieldTask::MAP_CHANGE},
    {0x02053C70, FieldTask::MAP_CHANGE},
    {0x02053CB4, FieldTask::MAP_CHANGE},
    {0x02053D0C, FieldTask::MAP_CHANGE},
    {0x02053DC4, FieldTask::MAP_CHANGE},
    {0x02053E08, FieldTask::MAP_CHANGE},
    {0x02053E5C, FieldTask::MAP_CHANGE},
    {0x02053E98, FieldTask::MAP_CHANGE},
    {0x02054084, FieldTask::MAP_CHANGE},
    {0x0205430C, FieldTask::MAP_CHANGE},
    {0x02054778, FieldTask::MAP_CHANGE},
    {0x02055808, FieldTask::MAP_CHANGE},    //  the fades and waits in between
    {0x02055850, FieldTask::MAP_CHANGE},
    {0x02055898, FieldTask::MAP_CHANGE},
    {0x02055934, FieldTask::MAP_CHANGE},
    {0x02055984, FieldTask::MAP_CHANGE},

    {0x0205578C, FieldTask::ENCOUNTER},
    {0x02050A74, FieldTask::ENCOUNTER},
    {0x02050B30, FieldTask::ENCOUNTER},
    {0x02050EE0, FieldTask::ENCOUNTER},
    {0x02051074, FieldTask::ENCOUNTER},
    {0x0205136C, FieldTask::ENCOUNTER},
    {0x020514E8, FieldTask::ENCOUNTER},

    {0x02052B2C, FieldTask::BLACK_OUT},
    {0x02052C5C, FieldTask::BLACK_OUT},
    {0x020529C4, FieldTask::BLACK_OUT},     //  its text on the black screen
    {0x02052CBC, FieldTask::GAME_COMPLETE},

    {0x021E0160, FieldTask::FIELD_MOVE},    //  Surf
    {0x021E0560, FieldTask::FIELD_MOVE},    //  stuck in deep mud
    {0x021E07A0, FieldTask::FIELD_MOVE},    //  Rock Climb
    {0x021E09D4, FieldTask::FIELD_MOVE},    //  Waterfall
    {0x021F08F8, FieldTask::FIELD_MOVE},    //  fishing
    {0x02068884, FieldTask::BICYCLE},
    {0x02247120, FieldTask::ESCAPE},
    {0x022474AC, FieldTask::ESCAPE},
    {0x02247554, FieldTask::ESCAPE},
    {0x02246C9C, FieldTask::HEALING},
    {0x0206932C, FieldTask::APPLICATION},   //  the registered item
    {0x02068F48, FieldTask::ITEM_MESSAGE},
};

constexpr ScriptWaitEntry PLATINUM_SCRIPT_WAITS[] = {
    {0x02040014, ScriptWait::PRINTING},
    {0x02044240, ScriptWait::PRINTING},
    {0x02040190, ScriptWait::BUTTON},
    {0x02040204, ScriptWait::BUTTON_OR_PAD},
    {0x02040294, ScriptWait::BUTTON_OR_PAD},
    {0x020401D0, ScriptWait::TIMER_OR_BUTTON},
    {0x02040824, ScriptWait::YES_NO},
    {0x02040A50, ScriptWait::MENU},
    {0x021F7DE8, ScriptWait::MENU},         //  the moves of a tutor
    {0x020405C4, ScriptWait::SIGNPOST},
    {0x02040670, ScriptWait::SIGNPOST},
    {0x02040730, ScriptWait::SIGNPOST},
    {0x02040F0C, ScriptWait::MOVEMENT},
    {0x02041004, ScriptWait::MOVEMENT},
    {0x020410CC, ScriptWait::MOVEMENT},
    {0x02042C80, ScriptWait::MOVEMENT},     //  a Pokemon uses its move in the field
    {0x02041FF8, ScriptWait::MOVEMENT},     //  a picture of a Pokemon
    {0x0203F70C, ScriptWait::TIMER},
    {0x02048378, ScriptWait::SOUND},
    {0x020484E4, ScriptWait::SOUND},
    {0x02048454, ScriptWait::SOUND},
    {0x020484B0, ScriptWait::SOUND},
    {0x02042970, ScriptWait::FADE},
    {0x02041D60, ScriptWait::APPLICATION_EXIT},
    {0x02041CC8, ScriptWait::APPLICATION_EXIT},
    {0x02041D3C, ScriptWait::APPLICATION_EXIT},
    {0x02041CF4, ScriptWait::APPLICATION_EXIT},
    {0x0203F9EC, ScriptWait::SUB_CONTEXT},
};

constexpr BagActionEntry PLATINUM_BAG_ACTIONS[] = {
    {0x0223D858, BagAction::USE},
    {0x0223DE78, BagAction::CHECK_TAG},
    {0x0223DE98, BagAction::CONFIRM},
    {0x0223DEB8, BagAction::THROW_AWAY},
    {0x0223E1E4, BagAction::REGISTER},
    {0x0223E220, BagAction::DESELECT},
    {0x0223E254, BagAction::GIVE},
};

constexpr PartyActionEntry PLATINUM_PARTY_ACTIONS[] = {
    {0x0208472C, PartyAction::SUMMARY},
    {0x02083AD0, PartyAction::SWITCH},
    {0x020833BC, PartyAction::ITEM},
    {0x0208347C, PartyAction::GIVE},
    {0x020834B0, PartyAction::TAKE},
    {0x02083700, PartyAction::MAIL},
    {0x020837C0, PartyAction::READ_MAIL},
    {0x020837F4, PartyAction::TAKE_MAIL},
    {0x020844B0, PartyAction::CHOOSE},
    {0x020839FC, PartyAction::BALL_SEAL},
    {0x020848A8, PartyAction::CUT},
    {0x020848C0, PartyAction::ROCK_SMASH},
    {0x020848D8, PartyAction::STRENGTH},
    {0x020848F0, PartyAction::SURF},
    {0x02084908, PartyAction::DEFOG},
    {0x02084920, PartyAction::ROCK_CLIMB},
    {0x02084938, PartyAction::FLY},
    {0x02084950, PartyAction::WATERFALL},
    {0x02084968, PartyAction::FLASH},
    {0x02084980, PartyAction::TELEPORT},
    {0x02084998, PartyAction::DIG},
    {0x020849B0, PartyAction::SWEET_SCENT},
    {0x020849C8, PartyAction::CHATTER},
    {0x020849E0, PartyAction::MILK_DRINK},
    {0x020849FC, PartyAction::SOFTBOILED},
};

constexpr PartyStepEntry PLATINUM_PARTY_STEPS[] = {
    {1, PartyPhase::CHOOSE_POKEMON},
    {4, PartyPhase::CHOOSE_POKEMON},
    {8, PartyPhase::CHOOSE_POKEMON},
    {21, PartyPhase::CHOOSE_POKEMON},
    {2, PartyPhase::CONTEXT_MENU},
    {15, PartyPhase::CONTEXT_MENU},
    {6, PartyPhase::MOVE_LIST},
    {3, PartyPhase::MESSAGE},
    {7, PartyPhase::MESSAGE},
    {11, PartyPhase::MESSAGE},
    {12, PartyPhase::MESSAGE},
    {17, PartyPhase::MESSAGE},
    {18, PartyPhase::MESSAGE},
    {20, PartyPhase::MESSAGE},
    {22, PartyPhase::MESSAGE},
    {23, PartyPhase::MESSAGE},
    {25, PartyPhase::MESSAGE},
    {10, PartyPhase::YES_NO},
    {27, PartyPhase::YES_NO},
    {28, PartyPhase::SWITCH_TARGET},
    {30, PartyPhase::HP_TRANSFER},
};

constexpr HealSpot PLATINUM_HEAL_SPOTS[] = {
    {414, 8, 8},    //  the player's house
    {420, 8, 6},    //  Sandgem
    {428, 8, 6},    //  Floaroma
    {435, 8, 6},    //  Solaceon
    {443, 8, 6},    //  Celestic
    {6, 8, 6},      //  Jubilife
    {36, 8, 6},     //  Canalave
    {48, 8, 6},     //  Oreburgh
    {69, 8, 6},     //  Eterna
    {101, 8, 6},    //  Hearthome
    {123, 8, 6},    //  Pastoria
    {134, 8, 6},    //  Veilstone
    {151, 8, 6},    //  Sunyshore
    {168, 8, 6},    //  Snowpoint
    {173, 8, 6},    //  the League, south
    {189, 8, 6},    //  Fight Area
    {452, 8, 6},    //  Survival Area
    {459, 8, 6},    //  Resort Area
    {393, 8, 6},    //  Pal Park
    {175, 4, 3},    //  the League, north
};

//  Revision 0 and 1 differ in the search of the GTS only: in the whole main
//  program and in all the overlays that count here every address is the same.
Gen4Layout platinum_us(){
    Gen4Layout at;
    at.name = "Pokemon Platinum (US)";
    at.game_code = "CPUE";
    at.last_revision = 1;
    at.applications = PLATINUM_APPLICATIONS;
    at.field_tasks = PLATINUM_FIELD_TASKS;
    at.script_waits = PLATINUM_SCRIPT_WAITS;
    at.bag_actions = PLATINUM_BAG_ACTIONS;
    at.party_actions = PLATINUM_PARTY_ACTIONS;
    at.party_steps = PLATINUM_PARTY_STEPS;
    at.heal_spots = PLATINUM_HEAL_SPOTS;
    return at;
}

}

std::span<const Gen4Layout> gen4_layouts(){
    static const Gen4Layout LAYOUTS[] = {
        platinum_us(),
        diamond_us(),
        pearl_us(),
    };
    return LAYOUTS;
}
const Gen4Layout* find_layout(const char* game_code, uint8_t revision){
    const std::string code(game_code);
    for (const Gen4Layout& layout : gen4_layouts()){
        if (code == layout.game_code && revision >= layout.first_revision && revision <= layout.last_revision){
            return &layout;
        }
    }
    return nullptr;
}



//
//  Names
//

const char* to_string(Scene scene){
    switch (scene){
    case Scene::UNKNOWN:            return "unknown";
    case Scene::LOADING:            return "loading";
    case Scene::OPENING:            return "opening film";
    case Scene::TITLE:              return "title screen";
    case Scene::MAIN_MENU:          return "main menu";
    case Scene::ROWAN_INTRO:        return "introduction";
    case Scene::ROWAN_INTRO_TV:     return "introduction, television";
    case Scene::FIELD:              return "field";
    case Scene::BATTLE:             return "battle";
    case Scene::EVOLUTION:          return "evolution";
    case Scene::BAG:                return "bag";
    case Scene::PARTY_MENU:         return "party menu";
    case Scene::SUMMARY:            return "summary";
    case Scene::OPTIONS:            return "options";
    case Scene::NAMING:             return "naming screen";
    case Scene::TRAINER_CARD:       return "trainer card";
    case Scene::POKEDEX:            return "Pokedex";
    case Scene::JOURNAL:            return "journal";
    case Scene::TOWN_MAP:           return "town map";
    case Scene::PC_BOXES:           return "PC boxes";
    case Scene::CHOOSE_STARTER:     return "choice of the first Pokemon";
    case Scene::MOVE_TUTOR:         return "move tutor";
    case Scene::HALL_OF_FAME:       return "Hall of Fame";
    case Scene::CREDITS:            return "credits";
    case Scene::CUTSCENE:           return "film";
    case Scene::EGG_HATCH:          return "an egg hatches";
    case Scene::MAIL:               return "mail";
    case Scene::OTHER_SCREEN:       return "another screen";
    }
    return "?";
}
const char* to_string(FieldTask task){
    switch (task){
    case FieldTask::NONE:           return "none";
    case FieldTask::SCRIPT:         return "script";
    case FieldTask::START_MENU:     return "start menu";
    case FieldTask::SHOP:           return "shop";
    case FieldTask::MAP_CHANGE:     return "change of map";
    case FieldTask::ENCOUNTER:      return "encounter";
    case FieldTask::BLACK_OUT:      return "lost";
    case FieldTask::APPLICATION:    return "application";
    case FieldTask::FIELD_MOVE:     return "field move";
    case FieldTask::BICYCLE:        return "bicycle";
    case FieldTask::ESCAPE:         return "escape";
    case FieldTask::HEALING:        return "healing";
    case FieldTask::GAME_COMPLETE:  return "game completed";
    case FieldTask::ITEM_MESSAGE:   return "text of an item";
    case FieldTask::OTHER:          return "other";
    }
    return "?";
}
const char* to_string(ScriptWait wait){
    switch (wait){
    case ScriptWait::NONE:              return "nothing";
    case ScriptWait::PRINTING:          return "text";
    case ScriptWait::BUTTON:            return "button";
    case ScriptWait::BUTTON_OR_PAD:     return "button or direction";
    case ScriptWait::TIMER_OR_BUTTON:   return "time or button";
    case ScriptWait::YES_NO:            return "yes or no";
    case ScriptWait::MENU:              return "menu";
    case ScriptWait::SIGNPOST:          return "signpost";
    case ScriptWait::MOVEMENT:          return "movement";
    case ScriptWait::TIMER:             return "time";
    case ScriptWait::SOUND:             return "sound";
    case ScriptWait::FADE:              return "fade";
    case ScriptWait::APPLICATION_EXIT:  return "another screen";
    case ScriptWait::SUB_CONTEXT:       return "second script";
    case ScriptWait::OTHER:             return "something else";
    }
    return "?";
}
const char* to_string(BattleAsk ask){
    switch (ask){
    case BattleAsk::BUSY:               return "nothing";
    case BattleAsk::COMMAND:            return "command";
    case BattleAsk::MOVE:               return "move";
    case BattleAsk::TARGET:             return "target";
    case BattleAsk::YES_NO:             return "yes or no";
    case BattleAsk::BAG_POCKET:         return "bag: pocket";
    case BattleAsk::BAG_ITEM:           return "bag: item";
    case BattleAsk::BAG_USE:            return "bag: use";
    case BattleAsk::PARTY_LIST:         return "party: Pokemon";
    case BattleAsk::PARTY_POKEMON:      return "party: shift";
    case BattleAsk::PARTY_SUMMARY:      return "party: summary";
    case BattleAsk::PARTY_MOVES:        return "party: moves";
    case BattleAsk::PARTY_MOVE_SUMMARY: return "party: one move";
    case BattleAsk::PARTY_LEARN_MOVE:   return "party: move to forget";
    case BattleAsk::PARTY_CONFIRM_MOVE: return "party: forget this move";
    case BattleAsk::PARTY_RESTORE_PP:   return "party: move for the PP";
    case BattleAsk::SUB_MENU_MESSAGE:   return "text in a menu";
    case BattleAsk::LEVEL_UP_BOX:       return "level up";
    case BattleAsk::DEX_PAGE:           return "Pokedex page";
    case BattleAsk::NAMING:             return "naming screen";
    }
    return "?";
}



//
//  Small things
//

namespace{

//  Bits "first" to "first + count - 1".
constexpr uint32_t bits(uint32_t value, uint32_t first, uint32_t count){
    return (value >> first) & ((1u << count) - 1);
}
constexpr int32_t as_signed(uint32_t value){
    return (int32_t)value;
}
//  The game counts lengths and heights in 4096ths.
constexpr double fixed_point(uint32_t value){
    return (double)as_signed(value) / 4096.;
}
constexpr uint32_t function_of(uint32_t pointer){
    return pointer & ~(uint32_t)1;
}
//  A position that makes sense: the largest maps have 30 x 30 blocks.
constexpr bool on_a_map(int32_t coordinate){
    return coordinate >= -64 && coordinate < 2048;
}

//  The scripts of trainers go by the number of the trainer: 3000 and up, and
//  5000 and up for the second one of a pair.
uint16_t trainer_of_script(uint32_t script){
    if (script >= 3000 && script < 5000){
        return (uint16_t)(script - 3000 + 1);
    }
    if (script >= 5000 && script < 7000){
        return (uint16_t)(script - 5000 + 1);
    }
    return 0;
}

void append_utf8(std::string& text, char32_t letter){
    if (letter < 0x80){
        text += (char)letter;
    }else if (letter < 0x800){
        text += (char)(0xC0 | (letter >> 6));
        text += (char)(0x80 | (letter & 0x3F));
    }else{
        text += (char)(0xE0 | (letter >> 12));
        text += (char)(0x80 | ((letter >> 6) & 0x3F));
        text += (char)(0x80 | (letter & 0x3F));
    }
}

struct Letters{
    uint16_t code;
    char32_t first;
    uint16_t count;
};
constexpr Letters LETTERS[] = {
    {0x121, U'0', 10},
    {0x12B, U'A', 26},
    {0x145, U'a', 26},
    {0x15F, U'\u00C0', 64},
    {0x1AB, U'!', 1},
    {0x1AC, U'?', 1},
    {0x1AD, U',', 1},
    {0x1AE, U'.', 1},
    {0x1AF, U'\u2026', 1},
    {0x1B1, U'/', 1},
    {0x1B2, U'\u2018', 1},
    {0x1B3, U'\'', 1},
    {0x1B4, U'\u201C', 1},
    {0x1B5, U'\u201D', 1},
    {0x1B9, U'(', 1},
    {0x1BA, U')', 1},
    {0x1BB, U'\u2642', 1},
    {0x1BC, U'\u2640', 1},
    {0x1BD, U'+', 1},
    {0x1BE, U'-', 1},
    {0x1BF, U'*', 1},
    {0x1C0, U'#', 1},
    {0x1C1, U'=', 1},
    {0x1C2, U'&', 1},
    {0x1C3, U'~', 1},
    {0x1C4, U':', 1},
    {0x1C5, U';', 1},
    {0x1DE, U' ', 1},
    {0x001, U' ', 1},
};

//  The items that hold a Pokemon to one move, and the ability that ignores items.
constexpr uint16_t ITEM_CHOICE_BAND = 220;
constexpr uint16_t ITEM_CHOICE_SCARF = 287;
constexpr uint16_t ITEM_CHOICE_SPECS = 297;
constexpr uint8_t ABILITY_KLUTZ = 103;

}

char32_t gen4_letter(uint16_t code){
    for (const Letters& row : LETTERS){
        if (code >= row.code && code - row.code < row.count){
            return row.first + (char32_t)(code - row.code);
        }
    }
    return 0;
}
uint16_t gen4_code(char32_t letter){
    for (const Letters& row : LETTERS){
        if (letter >= row.first && letter - row.first < row.count){
            return (uint16_t)(row.code + (letter - row.first));
        }
    }
    return 0;
}

std::array<uint8_t, 4> gen4_block_places(uint32_t personality){
    //  The parts stand in one of the 24 orders, in the order of a dictionary.
    uint32_t order = bits(personality, 13, 5) % 24;
    std::array<uint8_t, 4> left{0, 1, 2, 3};
    std::array<uint8_t, 4> places{};
    uint32_t size = 6;
    for (uint8_t place = 0; place < 4; place++){
        size_t which = order / size;
        order %= size;
        places[left[which]] = place;
        std::copy(left.begin() + (ptrdiff_t)which + 1, left.end(), left.begin() + (ptrdiff_t)which);
        size /= place < 2 ? 3u - place : 1u;
    }
    return places;
}
void gen4_crypt(uint8_t* data, size_t bytes, uint32_t seed){
    for (size_t c = 0; c + 1 < bytes; c += 2){
        seed = seed * 0x41C64E6D + 0x6073;
        data[c] = (uint8_t)(data[c] ^ (seed >> 16));
        data[c + 1] = (uint8_t)(data[c + 1] ^ (seed >> 24));
    }
}

Ailment ailment_of(uint32_t status){
    if (bits(status, 0, 3) != 0){
        return Ailment::SLEEP;
    }
    if (bits(status, 7, 1) != 0){
        return Ailment::BAD_POISON;
    }
    if (bits(status, 3, 1) != 0){
        return Ailment::POISON;
    }
    if (bits(status, 4, 1) != 0){
        return Ailment::BURN;
    }
    if (bits(status, 5, 1) != 0){
        return Ailment::FREEZE;
    }
    if (bits(status, 6, 1) != 0){
        return Ailment::PARALYSIS;
    }
    return Ailment::NONE;
}

std::optional<int32_t> MenuState::value() const{
    const int row = selected();
    if (row < 0 || (size_t)row >= values.size()){
        return std::nullopt;
    }
    return values[(size_t)row];
}
int MenuState::row_of(int32_t wanted) const{
    for (size_t c = 0; c < values.size(); c++){
        if (values[c] == wanted){
            return (int)c;
        }
    }
    return -1;
}
bool FieldState::has_task(FieldTask task) const{
    return std::find(tasks.begin(), tasks.end(), task) != tasks.end();
}
int PlayerState::badge_count() const{
    int count = 0;
    for (uint32_t c = 0; c < 8; c++){
        count += (int)bits(badges, c, 1);
    }
    return count;
}
uint16_t MapGrid::map_at(int x, int z) const{
    if (x < 0 || z < 0 || x / 32 >= width || z / 32 >= height){
        return 0xffff;
    }
    const size_t index = (size_t)(z / 32) * (size_t)width + (size_t)(x / 32);
    return index < maps.size() ? maps[index] : (uint16_t)0xffff;
}
ScriptWait ScriptState::asks() const{
    return wait == ScriptWait::NONE || wait == ScriptWait::SUB_CONTEXT ? sub_wait : wait;
}
bool Pokemon::shiny() const{
    const uint32_t mixed = (personality >> 16) ^ (personality & 0xffff) ^ (trainer_id >> 16) ^ (trainer_id & 0xffff);
    return mixed < 8;
}
uint16_t Bag::count(uint16_t item) const{
    for (const std::vector<ItemStack>& pocket : pockets){
        for (const ItemStack& stack : pocket){
            if (stack.item == item){
                return stack.count;
            }
        }
    }
    return 0;
}
const Battler* BattleState::battler(uint8_t id) const{
    return id < battlers.size() ? &battlers[id] : nullptr;
}
int BattleState::able_pokemon(uint8_t battler) const{
    if (battler >= parties.size()){
        return 0;
    }
    int count = 0;
    const std::vector<Pokemon>& party = parties[battler];
    for (size_t slot = 0; slot < party.size(); slot++){
        if (party[slot].egg || party[slot].species == 0){
            continue;
        }
        int hp = party[slot].hp;
        //  The ones in front are counted by the battle itself.
        for (const Battler& other : battlers){
            const bool same_party = other.id == battler || (
                (other.id & 1) == (battler & 1) &&
                parties[other.id].size() == party.size() &&
                !has_partner && parties[other.id] == party
            );
            if (same_party && other.party_slot == slot && other.species != 0){
                hp = other.hp;
            }
        }
        if (hp > 0){
            count++;
        }
    }
    return count;
}



//
//  Reading
//

bool GameMemory::has(uint32_t address, uint32_t bytes) const{
    if (address < DsConsole::RAM_ADDRESS){
        return false;
    }
    const uint32_t offset = address - DsConsole::RAM_ADDRESS;
    return m_ram != nullptr && offset <= m_bytes && bytes <= m_bytes - offset;
}
uint8_t GameMemory::read_u8(uint32_t address) const{
    return has(address, 1) ? m_ram[address - DsConsole::RAM_ADDRESS] : (uint8_t)0;
}
uint16_t GameMemory::read_u16(uint32_t address) const{
    if (!has(address, 2)){
        return 0;
    }
    const uint8_t* at = m_ram + (address - DsConsole::RAM_ADDRESS);
    return (uint16_t)(at[0] | (at[1] << 8));
}
uint32_t GameMemory::read_u32(uint32_t address) const{
    if (!has(address, 4)){
        return 0;
    }
    const uint8_t* at = m_ram + (address - DsConsole::RAM_ADDRESS);
    return (uint32_t)at[0] | ((uint32_t)at[1] << 8) | ((uint32_t)at[2] << 16) | ((uint32_t)at[3] << 24);
}
uint32_t GameMemory::read_pointer(uint32_t address, uint32_t bytes) const{
    const uint32_t pointer = read_u32(address);
    //  All that the game points to here comes from its heap, on whole words.
    return (pointer & 3) == 0 && has(pointer, bytes) ? pointer : 0;
}
std::string GameMemory::read_text(uint32_t address, uint32_t max_letters) const{
    std::string text;
    for (uint32_t c = 0; c < max_letters && has(address + c * 2, 2); c++){
        const uint16_t code = read_u16(address + c * 2);
        if (code == 0xffff){
            break;
        }
        const char32_t letter = gen4_letter(code);
        append_utf8(text, letter == 0 ? U'?' : letter);
    }
    return text;
}



//
//  Which game
//

const Gen4Layout* GameMemory::layout() const{
    if (m_ram == nullptr || m_bytes < DsConsole::RAM_BYTES){
        return nullptr;
    }
    std::string code;
    for (uint32_t c = 0; c < 4; c++){
        code += (char)read_u8(HeaderAt::ADDRESS + HeaderAt::GAME_CODE + c);
    }
    return find_layout(code.c_str(), read_u8(HeaderAt::ADDRESS + HeaderAt::REVISION));
}

uint32_t GameMemory::save_block(const Gen4Layout& at, uint32_t id, uint32_t bytes) const{
    const uint32_t save = read_pointer(at.statics.save, at.save.bytes);
    if (save == 0){
        return 0;
    }
    //  The game's own list of the blocks says where each one is and how long.
    const uint32_t page = save + at.save.pages + id * 16;
    const uint32_t place = read_u32(page + 8);
    if (id >= at.save.page_count || read_u32(page) != id || read_u32(page + 4) < bytes || read_u32(page + 4) > bytes + 4){
        return 0;
    }
    const uint32_t room = at.save.pages - at.save.body;
    if ((place & 3) != 0 || place >= room || bytes > room - place){
        return 0;
    }
    return save + at.save.body + place;
}

bool GameMemory::ready() const{
    const Gen4Layout* at = layout();
    return at != nullptr && save_block(*at, at->save.player.id, at->save.player.bytes) != 0 && problem().empty();
}

std::optional<SaveInfo> GameMemory::save_info() const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return std::nullopt;
    }
    const uint32_t save = read_u32(at->statics.save);
    SaveInfo info;
    info.exists = read_u32(save + at->save.exists) != 0;
    info.new_game = read_u32(save + at->save.new_game) != 0;
    info.count = read_u32(save + at->save.count);
    return info;
}

std::string GameMemory::problem() const{
    if (m_ram == nullptr || m_bytes < DsConsole::RAM_BYTES){
        return "The memory of the DS can't be read.";
    }

    const Gen4Layout* found = layout();
    if (found == nullptr){
        std::string code;
        bool empty = true;
        for (uint32_t c = 0; c < 4; c++){
            const uint8_t letter = read_u8(HeaderAt::ADDRESS + HeaderAt::GAME_CODE + c);
            empty = empty && letter == 0;
            code += letter > ' ' && letter < 0x7f ? (char)letter : '?';
        }
        if (empty){
            return "";  //  the DS has only just been turned on
        }
        const int revision = read_u8(HeaderAt::ADDRESS + HeaderAt::REVISION);
        for (const Gen4Layout& layout : gen4_layouts()){
            const std::string known(layout.game_code);
            if (code == known){
                std::string revisions = std::to_string((int)layout.first_revision);
                if (layout.last_revision != layout.first_revision){
                    revisions += " to " + std::to_string((int)layout.last_revision);
                }
                return "This is revision " + std::to_string(revision) + " of " + layout.name +
                    ". Auto Story only knows revision " + revisions + " of it.";
            }
            //  The last letter is the language.
            if (code.substr(0, 3) == known.substr(0, 3)){
                return "This is a version of the game in another language (its code is " + code +
                    "). Auto Story only knows " + layout.name + ", whose code is " + known + ".";
            }
        }
        return "Auto Story does not know this game (its code is " + code + ").";
    }
    const Gen4Layout& at = *found;

    auto changed = [&at](const char* what){
        return std::string(what) + " This does not look like " + at.name +
            " as Auto Story knows it. Is the game file changed (a hack, a translation, cheat codes)?";
    };

    //  The list of what runs is a ring, so its first entry knows the list.
    const uint32_t tasks = read_u32(at.statics.system + at.system.tasks);
    if (tasks == 0){
        return "";      //  still starting
    }
    if ((tasks & 3) != 0 || !has(tasks, at.task_list.bytes) || read_u32(tasks + at.task_list.first + at.system_task.list) != tasks){
        return changed("The game's list of running tasks is not where it should be.");
    }

    const uint32_t save = read_u32(at.statics.save);
    if (save == 0){
        return "";
    }
    if ((save & 3) != 0 || !has(save, at.save.bytes)){
        return changed("The game's save data is not where it should be.");
    }
    const SaveBlock blocks[] = {at.save.player, at.save.party, at.save.bag, at.save.flags, at.save.poketch, at.save.field, at.save.boxes};
    bool starting = true;
    bool good = true;
    for (const SaveBlock& block : blocks){
        starting = starting && read_u32(save + at.save.pages + block.id * 16 + 4) == 0;
        good = good && save_block(at, block.id, block.bytes) != 0;
    }
    if (starting){
        return "";
    }
    if (!good){
        return changed("The game's save data is built in another way.");
    }

    //  The field and the application both keep where the save is.
    if (read_u32(at.statics.application + at.application.current) != 0 && read_u32(at.statics.application + at.application.save) != save){
        return changed("The game's running application is not where it should be.");
    }
    return "";
}



//
//  Which screen
//

GameMemory::App GameMemory::application(const Gen4Layout& at, uint32_t manager, uint32_t overlay) const{
    App app{Scene::OTHER_SCREEN, manager, function_of(read_u32(manager + at.manager.init)), overlay};
    const uint32_t own = read_u32(manager + at.manager.overlay);
    if (own != ApplicationEntry::NO_OVERLAY){
        app.overlay = own;
    }
    for (const ApplicationEntry& entry : at.applications){
        if (entry.function == app.function && (entry.overlay == ANY || entry.overlay == app.overlay)){
            app.scene = entry.scene;
            break;
        }
    }
    if (app.function == 0){
        app.scene = Scene::LOADING;
    }
    return app;
}

std::vector<GameMemory::App> GameMemory::applications(const Gen4Layout& at) const{
    std::vector<App> apps;
    const uint32_t first = read_pointer(at.statics.application + at.application.current, at.manager.bytes);
    if (first == 0){
        return apps;
    }

    const uint32_t field = field_system(at);
    if (field == 0){
        apps.emplace_back(application(at, first, read_u32(at.statics.application + at.application.overlay)));
    }else{
        //  The field and the screens on top of it are applications of the field.
        const uint32_t processes = read_pointer(field + at.field.processes, at.processes.bytes);
        const uint32_t map = processes == 0 ? 0 : read_pointer(processes + at.processes.map, at.manager.bytes);
        const uint32_t child = processes == 0 ? 0 : read_pointer(processes + at.processes.child, at.manager.bytes);
        if (map != 0 || child != 0){
            apps.emplace_back(App{Scene::FIELD, map, at.functions.field_map, ApplicationEntry::NO_OVERLAY});
        }
        if (map == 0 && child != 0){
            apps.emplace_back(application(at, child, ApplicationEntry::NO_OVERLAY));
        }
    }

    //  An evolution is no application: a task of the battle or of the start menu.
    if (field != 0 && (apps.empty() || apps.back().scene == Scene::BATTLE)){
        const uint32_t evolution = find_task(at, at.functions.evolution, at.evolution.bytes);
        if (evolution != 0){
            apps.emplace_back(App{Scene::EVOLUTION, 0, at.functions.evolution, ApplicationEntry::NO_OVERLAY});
        }
    }

    //  Screens that open the keyboard or the summary by themselves.
    uint32_t inner = 0;
    uint32_t wanted = 0;
    switch (apps.empty() ? Scene::LOADING : apps.back().scene){
    case Scene::EVOLUTION:{
        const uint32_t data = find_task(at, at.functions.evolution, at.evolution.bytes);
        inner = read_pointer(data + at.evolution.summary, at.manager.bytes);
        wanted = at.functions.summary_screen;
        break;
    }
    case Scene::BATTLE:{
        const uint32_t data = find_task(at, at.functions.battle_catch, at.ask.script_bytes);
        if (data != 0 && read_u32(data + at.ask.script_state) == at.ask.naming){
            inner = read_pointer(data + at.ask.script_pointer, at.manager.bytes);
            wanted = at.functions.naming_screen;
        }
        break;
    }
    case Scene::ROWAN_INTRO:{
        const uint32_t data = read_pointer(apps.back().manager + at.manager.data, at.rowan.bytes);
        if (data != 0){
            inner = read_pointer(data + at.rowan.naming, at.manager.bytes);
            wanted = at.functions.naming_screen;
        }
        break;
    }
    case Scene::MOVE_TUTOR:{
        const uint32_t state = read_u32(apps.back().manager + at.manager.state);
        const uint32_t data = read_pointer(apps.back().manager + at.manager.data, at.move_tutor.bytes);
        if (data != 0 && (state == 11 || state == 12)){
            inner = read_pointer(data + at.move_tutor.summary, at.manager.bytes);
            wanted = at.functions.summary_screen;
        }
        break;
    }
    default:
        break;
    }
    if (inner != 0 && function_of(read_u32(inner + at.manager.init)) == wanted){
        apps.emplace_back(application(at, inner, ApplicationEntry::NO_OVERLAY));
    }
    return apps;
}

SceneInfo GameMemory::scene() const{
    SceneInfo info;
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return info;
    }
    const std::vector<App> apps = applications(*at);
    if (apps.empty()){
        info.scene = Scene::LOADING;
        info.below = Scene::LOADING;
        return info;
    }
    const App& app = apps.back();
    info.scene = app.scene;
    info.below = apps.size() > 1 ? apps[apps.size() - 2].scene : app.scene;
    info.overlay = app.overlay;
    info.function = app.function;
    if (app.manager != 0){
        info.running = read_u32(app.manager + at->manager.phase) == 2;
        info.state = read_u32(app.manager + at->manager.state);
    }else{
        info.running = true;
        info.state = read_u8(find_task(*at, app.function, at->evolution.bytes) + at->evolution.state);
    }
    return info;
}

uint32_t GameMemory::screen_data(const Gen4Layout& at, Scene scene, uint32_t bytes, uint32_t* state, uint32_t* arguments) const{
    if (!ready()){
        return 0;
    }
    const std::vector<App> apps = applications(at);
    for (auto app = apps.rbegin(); app != apps.rend(); ++app){
        if (app->scene != scene || app->manager == 0 || read_u32(app->manager + at.manager.phase) != 2){
            continue;
        }
        if (state != nullptr){
            *state = read_u32(app->manager + at.manager.state);
        }
        if (arguments != nullptr){
            *arguments = read_pointer(app->manager + at.manager.arguments, 4);
        }
        return read_pointer(app->manager + at.manager.data, bytes);
    }
    return 0;
}

uint32_t GameMemory::find_task(const Gen4Layout& at, uint32_t function, uint32_t bytes) const{
    const uint32_t list = read_pointer(at.statics.system + at.system.tasks, at.task_list.bytes);
    if (list == 0){
        return 0;
    }
    //  A ring that begins and ends at an entry inside the list itself. The
    //  game has room for 160 tasks; a broken ring must end too.
    const uint32_t first = list + at.task_list.first;
    uint32_t task = read_pointer(first + at.system_task.next, at.system_task.bytes);
    for (int c = 0; c < 512 && task != 0 && task != first; c++){
        if (read_u32(task + at.system_task.list) != list){
            return 0;
        }
        if (function_of(read_u32(task + at.system_task.function)) == function){
            return read_pointer(task + at.system_task.data, bytes);
        }
        task = read_pointer(task + at.system_task.next, at.system_task.bytes);
    }
    return 0;
}

bool GameMemory::fade_running(const Gen4Layout& at) const{
    return read_u16(at.statics.fade + at.fade.active) != 0;
}

UiFrame GameMemory::frame() const{
    UiFrame frame;
    const Gen4Layout* at = layout();
    if (at == nullptr){
        return frame;
    }
    const uint32_t sys = at->statics.system;
    frame.loops = read_u32(sys + at->system.loops);
    frame.held = read_u16(sys + at->system.held);
    frame.pressed = read_u16(sys + at->system.pressed);
    frame.touching = read_u16(sys + at->system.touch_held) != 0;
    if (frame.touching){
        frame.touch_x = (uint8_t)read_u16(sys + at->system.touch_x);
        frame.touch_y = (uint8_t)read_u16(sys + at->system.touch_y);
    }
    frame.fade_running = fade_running(*at);
    frame.text_goes_on_by_itself = bits(read_u8(at->statics.text_flags), 2, 1) != 0;

    for (uint32_t c = 0; c < 8; c++){
        const uint32_t task = read_pointer(at->statics.text_printers + c * 4, at->system_task.bytes);
        const uint32_t printer = task == 0 ? 0 : read_pointer(task + at->system_task.data, at->text_printer.bytes);
        if (printer == 0 || read_u8(printer + at->text_printer.active) == 0){
            continue;
        }
        const uint8_t state = read_u8(printer + at->text_printer.state);
        const bool waits = state >= 1 && state <= 3;
        if (waits && !frame.text_goes_on_by_itself && read_u8(at->statics.text_paused) == 0){
            frame.text_waits_for_button = true;
        }else{
            frame.text_printing = true;
        }
    }
    return frame;
}



//
//  Menus
//

std::optional<MenuState> GameMemory::read_menu(const Gen4Layout& at, uint32_t menu) const{
    if ((menu & 3) != 0 || !has(menu, at.menu.bytes)){
        return std::nullopt;
    }
    MenuState state;
    const uint32_t rows = read_u8(menu + at.menu.rows);
    const uint32_t count = rows * read_u8(menu + at.menu.columns);
    if (count == 0 || count > 64){
        return std::nullopt;
    }
    const uint32_t choices = read_pointer(menu + at.menu.choices, count * 8);
    const uint32_t cursor = read_u8(menu + at.menu.cursor);
    if (choices == 0 || cursor >= count){
        return std::nullopt;
    }
    for (uint32_t c = 0; c < count; c++){
        state.values.emplace_back(as_signed(read_u32(choices + c * 8 + 4)));
    }
    state.columns = (int)(count / rows);
    state.visible = (int)rows;
    state.cursor = (int)cursor;
    state.wraps = bits(read_u8(menu + at.menu.bits), 6, 2) != 0;
    state.cancel_with_b = (read_u32(menu + at.menu.cancel_keys) & BUTTON_B) != 0;
    state.accepts_input = true;
    return state;
}

std::optional<MenuState> GameMemory::read_list(const Gen4Layout& at, uint32_t list) const{
    if ((list & 3) != 0 || !has(list, at.list_menu.bytes)){
        return std::nullopt;
    }
    MenuState state;
    const uint32_t count = read_u16(list + at.list_menu.count);
    const uint32_t scroll = read_u16(list + at.list_menu.scroll);
    const uint32_t cursor = read_u16(list + at.list_menu.cursor);
    //  The longest pocket of a bag has 165 places.
    if (count == 0 || count > 1024 || scroll + cursor >= count){
        return std::nullopt;
    }
    const uint32_t choices = read_pointer(list + at.list_menu.choices, count * 8);
    if (choices == 0){
        return std::nullopt;
    }
    state.values.reserve(count);
    for (uint32_t c = 0; c < count; c++){
        state.values.emplace_back(as_signed(read_u32(choices + c * 8 + 4)));
    }
    state.list = true;
    state.visible = read_u16(list + at.list_menu.rows);
    state.scroll = (int)scroll;
    state.cursor = (int)cursor;
    state.pager = (uint8_t)bits(read_u16(list + at.list_menu.bits), 7, 2);
    state.cancel_with_b = true;
    state.accepts_input = true;
    return state;
}

std::optional<MenuState> GameMemory::read_script_menu(const Gen4Layout& at) const{
    std::optional<MenuState> state;
    uint32_t options = 0;
    uint32_t delay = 0;
    if (const uint32_t menu = find_task(at, at.functions.script_menu, at.script_menu.bytes)){
        state = read_menu(at, read_u32(menu + at.script_menu.menu));
        options = menu + at.script_menu.bits;
        delay = menu + at.script_menu.delay;
    }else if (const uint32_t list = find_task(at, at.functions.script_list, at.script_menu.bytes)){
        state = read_list(at, read_u32(list + at.script_menu.list));
        options = list + at.script_menu.bits;
        delay = list + at.script_menu.delay;
    }else if (const uint32_t tutor = find_task(at, at.functions.tutor_list, at.tutor_list.bytes)){
        state = read_list(at, read_u32(tutor + at.tutor_list.list));
        options = tutor + at.tutor_list.bits;
        delay = tutor + at.tutor_list.delay;
    }
    if (state){
        state->cancel_with_b = bits(read_u8(options), 0, 1) != 0;
        state->accepts_input = read_u8(delay) == 0 && !fade_running(at);
        //  A script keeps 16 bits: with some a row "leave" holds the short form.
        for (int32_t& value : state->values){
            if (value == 0xFFFE){
                value = MenuState::CANCEL;
            }
        }
    }
    return state;
}



//
//  The field
//

uint32_t GameMemory::field_system(const Gen4Layout& at) const{
    //  The game never clears its pointer to the field: look whether the
    //  application that runs is the field's.
    const uint32_t first = read_pointer(at.statics.application + at.application.current, at.manager.bytes);
    const uint32_t function = first == 0 ? 0 : function_of(read_u32(first + at.manager.init));
    if (function == 0 || (function != at.functions.new_game_field && function != at.functions.continue_field)){
        return 0;
    }
    const uint32_t field = read_pointer(at.statics.field_system, at.field.bytes);
    const uint32_t save = read_u32(at.statics.save);
    return field != 0 && save != 0 && read_u32(field + at.field.save) == save ? field : 0;
}

//  The field while its map is there and runs.
uint32_t GameMemory::loaded_field(const Gen4Layout& at) const{
    const uint32_t field = field_system(at);
    const uint32_t processes = field == 0 ? 0 : read_pointer(field + at.field.processes, at.processes.bytes);
    const uint32_t map = processes == 0 ? 0 : read_pointer(processes + at.processes.map, at.manager.bytes);
    if (map == 0 || read_u32(map + at.manager.phase) != 2 || read_u32(field + at.field.running) == 0){
        return 0;
    }
    return field;
}

uint32_t GameMemory::find_field_task(const Gen4Layout& at, uint32_t function, uint32_t bytes) const{
    const uint32_t field = field_system(at);
    uint32_t task = field == 0 ? 0 : read_pointer(field + at.field.task, at.field_task.bytes);
    for (int c = 0; c < 16 && task != 0; c++){
        if (function_of(read_u32(task + at.field_task.function)) == function){
            return read_pointer(task + at.field_task.data, bytes);
        }
        task = read_pointer(task + at.field_task.outer, at.field_task.bytes);
    }
    return 0;
}

//  No menu, no script, no step on the way.
bool GameMemory::field_free(const Gen4Layout& at, uint32_t field) const{
    const uint32_t processes = read_pointer(field + at.field.processes, at.processes.bytes);
    if (processes == 0 || read_u32(processes + at.processes.pause) != 0 || read_u32(processes + at.processes.child) != 0){
        return false;
    }
    if (read_u32(field + at.field.task) != 0 || fade_running(at)){
        return false;
    }
    const uint32_t avatar = read_pointer(field + at.field.avatar, at.avatar.bytes);
    const uint32_t object = avatar == 0 ? 0 : read_pointer(avatar + at.avatar.object, at.object.bytes);
    if (object == 0){
        return false;
    }
    //  0 in use, 1 on the move, 4 plays a movement, 5 that movement is done.
    const uint32_t status = read_u32(object + at.object.status);
    return bits(status, 0, 1) != 0 && bits(status, 1, 1) == 0 && (bits(status, 4, 1) == 0 || bits(status, 5, 1) != 0);
}

std::optional<FieldState> GameMemory::field() const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return std::nullopt;
    }
    const uint32_t field = field_system(*at);
    if (field == 0){
        return std::nullopt;
    }
    FieldState state;
    state.loaded = loaded_field(*at) != 0;
    state.player_free = state.loaded && field_free(*at, field);
    state.map_type = read_u8(field + at->field.map_type);
    const uint32_t processes = read_pointer(field + at->field.processes, at->processes.bytes);
    state.paused = processes != 0 && read_u32(processes + at->processes.pause) != 0;

    uint32_t task = read_pointer(field + at->field.task, at->field_task.bytes);
    for (int c = 0; c < 16 && task != 0; c++){
        const uint32_t function = function_of(read_u32(task + at->field_task.function));
        FieldTask kind = FieldTask::OTHER;
        for (const FieldTaskEntry& entry : at->field_tasks){
            if (entry.function == function){
                kind = entry.task;
                break;
            }
        }
        if (state.tasks.empty()){
            state.task_function = function;
        }
        state.tasks.emplace_back(kind);
        task = read_pointer(task + at->field_task.outer, at->field_task.bytes);
    }
    return state;
}

std::optional<PlayerState> GameMemory::player() const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return std::nullopt;
    }
    PlayerState state;

    const uint32_t profile = save_block(*at, at->save.player.id, at->save.player.bytes);
    state.name = read_text(profile + at->profile.name, 8);
    state.gender = read_u8(profile + at->profile.gender);
    state.trainer_id = read_u32(profile + at->profile.id);
    state.money = read_u32(profile + at->profile.money);
    state.coins = read_u16(profile + at->profile.coins);
    state.badges = read_u8(profile + at->profile.badges);
    state.hours = read_u16(profile + at->profile.hours);
    state.minutes = read_u8(profile + at->profile.minutes);
    state.seconds = read_u8(profile + at->profile.seconds);
    state.game_completed = bits(read_u8(profile + at->profile.bits), 0, 1) != 0;
    state.national_dex = bits(read_u8(profile + at->profile.bits), 1, 1) != 0;
    const uint16_t options = read_u16(profile + at->profile.options);
    state.options.text_speed = (uint8_t)bits(options, 0, 4);
    state.options.sound = (uint8_t)bits(options, 4, 2);
    state.options.battle_style = (uint8_t)bits(options, 6, 1);
    state.options.scene_off = (uint8_t)bits(options, 7, 1);
    state.options.buttons = (uint8_t)bits(options, 8, 2);
    state.options.frame = (uint8_t)bits(options, 10, 5);

    const uint32_t poketch = save_block(*at, at->save.poketch.id, at->save.poketch.bytes);
    state.poketch = bits(read_u8(poketch), 0, 1) != 0;
    state.has_bag = flag((uint16_t)at->flags.bag_flag).value_or(false);
    state.starter = var((uint16_t)at->flags.starter_var).value_or((uint16_t)0);

    const uint32_t saved = save_block(*at, at->save.field.id, at->save.field.bytes);
    state.fast_gear = read_u16(saved + at->field_save.cycling_gear) != 0;
    state.running_shoes = read_u16(saved + at->field_save.running_shoes) != 0;
    state.safari_steps = read_u16(saved + at->field_save.safari_steps);
    state.safari_balls = read_u16(saved + at->field_save.safari_balls);
    const uint32_t spot = read_u16(saved + at->field_save.heal_spot);
    if (spot >= 1 && spot <= at->heal_spots.size()){
        const HealSpot& heal = at->heal_spots[spot - 1];
        state.heal_spot = Place{heal.map, heal.x, heal.z};
    }

    //  Where he is: the game's own object while the map runs, else what it wrote down.
    uint32_t location = saved + at->field_save.location;
    uint32_t avatar_state = read_u32(saved + at->field_save.avatar);
    int32_t x = as_signed(read_u32(location + at->location.x));
    int32_t z = as_signed(read_u32(location + at->location.z));
    uint32_t facing = read_u32(location + at->location.facing);

    const uint32_t field = loaded_field(*at);
    const uint32_t avatar = field == 0 ? 0 : read_pointer(field + at->field.avatar, at->avatar.bytes);
    const uint32_t object = avatar == 0 ? 0 : read_pointer(avatar + at->avatar.object, at->object.bytes);
    const uint32_t now = field == 0 ? 0 : read_pointer(field + at->field.location, at->location.bytes);
    if (object != 0 && now != 0 && bits(read_u32(object + at->object.status), 0, 1) != 0){
        state.on_map = true;
        location = now;
        avatar_state = read_u32(avatar + at->avatar.avatar);
        x = as_signed(read_u32(object + at->object.x));
        z = as_signed(read_u32(object + at->object.z));
        facing = read_u32(object + at->object.facing);
        state.height = fixed_point(read_u32(object + at->object.height));
        state.tile = (uint8_t)read_u16(object + at->object.tile);
        const uint32_t motion = read_u32(avatar + at->avatar.motion);
        state.motion = motion <= 2 ? (Motion)motion : Motion::NONE;
        const uint32_t status = read_u32(object + at->object.status);
        state.moving = bits(status, 1, 1) != 0 || (bits(status, 4, 1) != 0 && bits(status, 5, 1) == 0);
    }
    if (!on_a_map(x) || !on_a_map(z)){
        return std::nullopt;
    }
    state.place.map = (uint16_t)read_u32(location + at->location.map);
    state.place.x = x;
    state.place.z = z;
    state.facing = facing < 4 ? (Facing)facing : Facing::DOWN;
    state.avatar = avatar_state < 3 ? (Avatar)avatar_state : Avatar::OTHER;
    return state;
}

std::vector<MapObject> GameMemory::objects() const{
    std::vector<MapObject> ret;
    const Gen4Layout* at = layout();
    const uint32_t field = at == nullptr || !ready() ? 0 : loaded_field(*at);
    const uint32_t manager = field == 0 ? 0 : read_pointer(field + at->field.objects, at->objects.bytes);
    if (manager == 0){
        return ret;
    }
    const uint32_t room = std::min<uint32_t>(read_u32(manager + at->objects.room), 128);
    const uint32_t list = read_pointer(manager + at->objects.list, room * at->object.bytes);
    for (uint32_t c = 0; c < room && list != 0; c++){
        const uint32_t from = list + c * at->object.bytes;
        const uint32_t status = read_u32(from + at->object.status);
        const int32_t x = as_signed(read_u32(from + at->object.x));
        const int32_t z = as_signed(read_u32(from + at->object.z));
        if (bits(status, 0, 1) == 0 || !on_a_map(x) || !on_a_map(z)){
            continue;
        }
        MapObject object;
        object.id = read_u32(from + at->object.id);
        object.map = (uint16_t)read_u32(from + at->object.map);
        object.graphics = read_u32(from + at->object.graphics);
        object.movement = read_u32(from + at->object.movement);
        object.flag = read_u32(from + at->object.flag);
        object.script = read_u32(from + at->object.script);
        object.trainer_type = read_u32(from + at->object.trainer_type);
        object.trainer = trainer_of_script(object.script);
        if (object.trainer_type != 0){
            object.sight = as_signed(read_u32(from + at->object.data));
        }
        object.x = x;
        object.z = z;
        object.height = fixed_point(read_u32(from + at->object.height));
        const uint32_t facing = read_u32(from + at->object.facing);
        object.facing = facing < 4 ? (Facing)facing : Facing::DOWN;
        object.moving = bits(status, 1, 1) != 0;
        object.hidden = bits(status, 9, 1) != 0;
        ret.emplace_back(object);
    }
    return ret;
}

std::optional<bool> GameMemory::flag(uint16_t id) const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return std::nullopt;
    }
    uint32_t place = 0;
    uint32_t index = id;
    if (id >= 0x4000 && id < 0x4000 + at->flags.temporary_flags){
        place = at->statics.temporary_flags;
        index = id - 0x4000u;
    }else if (id < at->flags.flag_count){
        place = save_block(*at, at->save.flags.id, at->save.flags.bytes) + at->flags.flags;
        if (id == 0){
            return false;       //  no flag at all
        }
    }else{
        return std::nullopt;
    }
    return bits(read_u8(place + index / 8), index % 8, 1) != 0;
}
std::optional<uint16_t> GameMemory::var(uint16_t id) const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return std::nullopt;
    }
    if (id >= 0x4000 && id < 0x4000 + at->flags.var_count){
        const uint32_t block = save_block(*at, at->save.flags.id, at->save.flags.bytes);
        return read_u16(block + at->flags.vars + (id - 0x4000u) * 2);
    }
    if (id >= 0x8000 && id < 0x8000 + at->script.var_count){
        const uint32_t script = find_field_task(*at, at->functions.run_script, at->script.bytes);
        if (script != 0 && read_u32(script + at->script.magic) == at->script.magic_number){
            return read_u16(script + at->script.vars + (id - 0x8000u) * 2);
        }
    }
    return std::nullopt;
}
std::optional<bool> GameMemory::trainer_defeated(uint16_t trainer) const{
    const Gen4Layout* at = layout();
    if (at == nullptr || trainer == 0 || trainer + at->flags.trainers >= at->flags.flag_count){
        return std::nullopt;
    }
    return flag((uint16_t)(trainer + at->flags.trainers));
}
std::optional<DrawnDoor> GameMemory::drawn_door() const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return std::nullopt;
    }
    const uint32_t block = at->map_puzzle.dark_rooms == Gen4Layout::NOT_THERE ? 0 : save_block(*at, at->save.misc.id, at->save.misc.bytes);
    if (block == 0 || read_u32(block + at->map_puzzle.id) != at->map_puzzle.dark_rooms || read_u16(block + at->map_puzzle.drawn) == 0){
        return std::nullopt;
    }
    return DrawnDoor{
        (int16_t)read_u16(block + at->map_puzzle.door),
        (int16_t)read_u16(block + at->map_puzzle.mark_x),
        (int16_t)read_u16(block + at->map_puzzle.mark_z)
    };
}
std::vector<bool> GameMemory::all_flags() const{
    std::vector<bool> ret;
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return ret;
    }
    const uint32_t block = save_block(*at, at->save.flags.id, at->save.flags.bytes);
    ret.reserve(at->flags.flag_count);
    for (uint32_t c = 0; c < at->flags.flag_count; c++){
        ret.emplace_back(bits(read_u8(block + at->flags.flags + c / 8), c % 8, 1) != 0);
    }
    return ret;
}
std::vector<uint16_t> GameMemory::all_vars() const{
    std::vector<uint16_t> ret;
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return ret;
    }
    const uint32_t block = save_block(*at, at->save.flags.id, at->save.flags.bytes);
    ret.reserve(at->flags.var_count);
    for (uint32_t c = 0; c < at->flags.var_count; c++){
        ret.emplace_back(read_u16(block + at->flags.vars + c * 2));
    }
    return ret;
}

//  Of the four pieces of the map that are loaded the one with this tile. 0: none.
uint32_t GameMemory::loaded_map(const Gen4Layout& at, uint32_t field, int x, int z, int* local_x, int* local_z) const{
    const uint32_t land = read_pointer(field + at.field.land, at.land.bytes);
    if (land == 0 || !on_a_map(x) || !on_a_map(z)){
        return 0;
    }
    if (at.land.offset_x != Gen4Layout::NOT_THERE){
        const int32_t offset_x = as_signed(read_u32(land + at.land.offset_x));
        const int32_t offset_z = as_signed(read_u32(land + at.land.offset_z));
        if (!on_a_map(offset_x) || !on_a_map(offset_z)){
            return 0;
        }
        x -= offset_x;
        z -= offset_z;
    }
    const uint32_t width = read_u32(land + at.land.width);
    const uint32_t height = read_u32(land + at.land.height);
    if (x < 0 || z < 0 || (uint32_t)(x / 32) >= width || (uint32_t)(z / 32) >= height || width > 64){
        return 0;
    }
    const uint32_t index = (uint32_t)(z / 32) * width + (uint32_t)(x / 32);
    for (uint32_t c = 0; c < 4; c++){
        const uint32_t map = read_pointer(land + at.land.maps + c * 4, at.loaded_map.bytes);
        if (map != 0 && read_u32(map + at.loaded_map.valid) != 0 && read_u32(map + at.loaded_map.index) == index){
            *local_x = x % 32;
            *local_z = z % 32;
            return map;
        }
    }
    return 0;
}

std::optional<Tile> GameMemory::tile(int x, int z) const{
    const Gen4Layout* at = layout();
    const uint32_t field = at == nullptr || !ready() ? 0 : loaded_field(*at);
    if (field == 0){
        return std::nullopt;
    }
    uint16_t bytes = 0;
    int local_x = 0;
    int local_z = 0;
    const uint32_t map = loaded_map(*at, field, x, z, &local_x, &local_z);
    if (map != 0){
        bytes = read_u16(map + at->loaded_map.tiles + (uint32_t)(local_z * 32 + local_x) * 2);
    }else{
        //  Small maps keep the ground of all their pieces apart.
        const uint32_t terrain = read_pointer(field + at->field.terrain, at->terrain.bytes);
        const uint32_t matrix = read_pointer(field + at->field.matrix, at->matrix.bytes);
        if (terrain == 0 || matrix == 0 || x < 0 || z < 0){
            return std::nullopt;
        }
        const uint32_t width = read_u8(matrix + at->matrix.width);
        const uint32_t height = read_u8(matrix + at->matrix.height);
        const uint32_t index = (uint32_t)(z / 32) * width + (uint32_t)(x / 32);
        if ((uint32_t)(x / 32) >= width || (uint32_t)(z / 32) >= height || index >= at->terrain.block_count){
            return std::nullopt;
        }
        const uint32_t block = read_u8(terrain + at->terrain.blocks + index);
        if (block >= at->terrain.tile_blocks){
            return std::nullopt;
        }
        bytes = read_u16(terrain + at->terrain.tiles + (block * 1024 + (uint32_t)((z % 32) * 32 + x % 32)) * 2);
    }
    return Tile{bits(bytes, 15, 1) != 0, (uint8_t)bytes};
}

std::optional<double> GameMemory::height(int x, int z, double beside, double off_x, double off_z) const{
    const Gen4Layout* at = layout();
    const uint32_t field = at == nullptr || !ready() ? 0 : loaded_field(*at);
    if (field == 0){
        return std::nullopt;
    }
    int local_x = 0;
    int local_z = 0;
    const uint32_t map = loaded_map(*at, field, x, z, &local_x, &local_z);
    const uint32_t land = read_pointer(field + at->field.land, at->land.bytes);
    //  All of it is measured from the middle of the piece.
    const double middle_x = local_x * 16 + 8 - 256 + off_x;
    const double middle_z = local_z * 16 + 8 - 256 + off_z;
    if (at->triangles.used){
        const uint32_t triangles = map == 0 ? 0 : read_pointer(map + at->loaded_map.heights, at->triangles.bytes);
        return triangles == 0 ? std::nullopt : height_on_triangles(*at, triangles, middle_x, middle_z, beside);
    }

    const uint32_t floor = map == 0 ? 0 : read_pointer(map + at->loaded_map.heights, at->heights.bytes);
    if (floor == 0 || land == 0 || read_u32(floor + at->heights.loaded) == 0){
        return std::nullopt;
    }

    //  A piece of the map is cut in strips from north to south, each with a list
    //  of sloping plates.
    const uint32_t strip_count = read_u32(floor + at->heights.strip_count);
    if (strip_count == 0 || strip_count > 4096){
        return std::nullopt;
    }
    const uint32_t strips = read_pointer(floor + at->heights.strips, strip_count * 8);
    if (strips == 0){
        return std::nullopt;
    }
    uint32_t strip = 0;
    while (strip + 1 < strip_count && fixed_point(read_u32(strips + strip * 8)) <= middle_z){
        strip++;
    }
    const uint32_t count = read_u16(strips + strip * 8 + 4);
    const uint32_t start = read_u16(strips + strip * 8 + 6);
    const uint32_t access = read_u32(floor + at->heights.access);
    const uint32_t plates = read_u32(floor + at->heights.plates);
    const uint32_t points = read_u32(floor + at->heights.points);
    const uint32_t normals = read_u32(floor + at->heights.normals);
    const uint32_t constants = read_u32(floor + at->heights.constants);

    std::optional<double> best;
    for (uint32_t c = 0; c < count; c++){
        const uint32_t entry = access + (start + c) * 2;
        const uint32_t plate = plates + read_u16(entry) * 8u;
        if (!has(entry, 2) || !has(plate, 8)){
            break;
        }
        const uint32_t from = points + read_u16(plate) * 8u;
        const uint32_t to = points + read_u16(plate + 2) * 8u;
        const uint32_t normal = normals + read_u16(plate + 4) * 12u;
        const uint32_t constant = constants + read_u16(plate + 6) * 4u;
        if (!has(from, 8) || !has(to, 8) || !has(normal, 12) || !has(constant, 4)){
            continue;
        }
        const double x0 = fixed_point(read_u32(from));
        const double z0 = fixed_point(read_u32(from + 4));
        const double x1 = fixed_point(read_u32(to));
        const double z1 = fixed_point(read_u32(to + 4));
        if (middle_x < std::min(x0, x1) || middle_x > std::max(x0, x1) || middle_z < std::min(z0, z1) || middle_z > std::max(z0, z1)){
            continue;
        }
        const double up = fixed_point(read_u32(normal + 4));
        if (up == 0){
            continue;
        }
        const double y = -(fixed_point(read_u32(normal)) * middle_x + fixed_point(read_u32(normal + 8)) * middle_z + fixed_point(read_u32(constant))) / up
            + (at->land.offset_height == Gen4Layout::NOT_THERE ? 0 : fixed_point(read_u32(land + at->land.offset_height)));
        const double distance = y < beside ? beside - y : y - beside;
        const double best_distance = !best ? std::numeric_limits<double>::max() : *best < beside ? beside - *best : *best - beside;
        if (distance < best_distance){
            best = y;
        }
    }
    return best;
}

//  A product of two numbers in 4096ths, rounded as the game does it.
constexpr int32_t fixed_product(int32_t a, int32_t b){
    return (int32_t)(((int64_t)a * b + 0x800) >> 12);
}

//  Diamond and Pearl: a grid of cells, in each cell strips from north to south,
//  and for each strip a list of triangles. Followed step by step, rounding too,
//  since a tile's middle often lies exactly on an edge.
std::optional<double> GameMemory::height_on_triangles(const Gen4Layout& at, uint32_t floor, double x, double z, double beside) const{
    const auto& places = at.triangles;
    const uint32_t grid = read_pointer(floor + places.grid, places.grid_bytes);
    if (grid == 0 || read_u32(floor + places.loaded) == 0){
        return std::nullopt;
    }
    //  Nothing of a piece lies further from its middle than 256.
    constexpr int64_t OUTSIDE = 1024 * 4096;
    const int32_t at_x = (int32_t)std::lround(x * 4096);
    const int32_t at_z = (int32_t)std::lround(z * 4096);
    auto cell_of = [this](int32_t place, uint32_t first, uint32_t size, uint32_t count) -> uint32_t{
        const int64_t into = std::max<int64_t>((int64_t)place - as_signed(read_u32(first)), 0);
        const int32_t width = as_signed(read_u32(size));
        const uint32_t cells = read_u16(count);
        return width <= 0 || cells == 0 ? 0 : (uint32_t)std::min<int64_t>(into / width, (int64_t)cells - 1);
    };
    const uint32_t column = cell_of(at_x, grid + places.min_x, grid + places.cell_x, grid + places.columns);
    const uint32_t row = cell_of(at_z, grid + places.min_z, grid + places.cell_z, grid + places.rows);

    //  A cell: how many strips, and the first one. A strip has 10 bytes: how many
    //  plates, where it ends in the south, where its list starts.
    const uint32_t cell = read_u32(floor + places.cells) + (row * read_u16(grid + places.columns) + column) * 4;
    const uint32_t strip_count = read_u16(cell);
    const uint32_t strips = read_u32(floor + places.strips) + read_u16(cell + 2) * 10u;
    if (strip_count == 0 || !has(cell, 4) || !has(strips, strip_count * 10)){
        return std::nullopt;
    }
    uint32_t strip = strips;
    while (strip + 10 < strips + strip_count * 10 && as_signed(read_u32(strip + 2)) <= at_z){
        strip += 10;
    }
    const uint32_t count = read_u16(strip);
    const uint32_t access = read_u32(floor + places.access) + read_u32(strip + 6) * 2;
    const uint32_t plates = read_u32(floor + places.plates);
    const uint32_t points = read_u32(floor + places.points);
    const uint32_t normals = read_u32(floor + places.normals);

    std::optional<double> best;
    for (uint32_t c = 0; c < count; c++){
        const uint32_t entry = access + c * 2;
        const uint32_t plate = plates + read_u16(entry) * 12u;
        if (!has(entry, 2) || !has(plate, 12)){
            break;
        }
        std::array<int32_t, 3> px{};
        std::array<int32_t, 3> pz{};
        bool good = true;
        for (uint32_t p = 0; p < 3; p++){
            const uint32_t point = points + read_u16(plate + p * 2) * 12u;
            px[p] = as_signed(read_u32(point));
            pz[p] = as_signed(read_u32(point + 8));
            good = good && has(point, 12) && std::max(std::abs((int64_t)px[p]), std::abs((int64_t)pz[p])) <= OUTSIDE;
        }
        const uint32_t normal = normals + read_u16(plate + 6) * 12u;
        if (!good || !has(normal, 12)){
            continue;
        }
        //  On which side of the line from one corner to the next a place lies.
        auto side = [&](size_t a, size_t b, int32_t to_x, int32_t to_z) -> int64_t{
            return (int64_t)fixed_product(pz[a], px[b] - to_x) + fixed_product(pz[b], to_x - px[a]) + fixed_product(to_z, px[a] - px[b]);
        };
        if (side(0, 1, px[2], pz[2]) < 0 || side(0, 1, at_x, at_z) < 0 || side(1, 2, at_x, at_z) < 0 || side(2, 0, at_x, at_z) < 0){
            continue;
        }
        const double up = fixed_point(read_u32(normal + 4));
        if (up == 0){
            continue;
        }
        const double y = -(fixed_point(read_u32(normal)) * x + fixed_point(read_u32(normal + 8)) * z + fixed_point(read_u32(plate + 8))) / up;
        if (!best || std::abs(y - beside) < std::abs(*best - beside)){
            best = y;
        }
    }
    return best;
}

std::optional<MapGrid> GameMemory::grid() const{
    const Gen4Layout* at = layout();
    const uint32_t field = at == nullptr || !ready() ? 0 : loaded_field(*at);
    const uint32_t matrix = field == 0 ? 0 : read_pointer(field + at->field.matrix, at->matrix.bytes);
    if (matrix == 0){
        return std::nullopt;
    }
    MapGrid grid;
    grid.id = read_u8(matrix + at->matrix.id);
    grid.width = read_u8(matrix + at->matrix.width);
    grid.height = read_u8(matrix + at->matrix.height);
    const uint32_t count = (uint32_t)(grid.width * grid.height);
    if (count == 0 || count > at->matrix.room){
        return std::nullopt;
    }
    for (uint32_t c = 0; c < count; c++){
        grid.maps.emplace_back(read_u16(matrix + at->matrix.headers + c * 2));
    }
    return grid;
}



//
//  Scripts
//

ScriptWait GameMemory::read_wait(const Gen4Layout& at, uint32_t context, uint32_t* function, uint32_t* position) const{
    if (context == 0){
        return ScriptWait::NONE;
    }
    const uint32_t scripts = read_u32(context + at.context.scripts);
    const uint32_t now = read_u32(context + at.context.position);
    *position = now >= scripts ? now - scripts : 0;
    if (read_u8(context + at.context.state) != 2){
        return ScriptWait::NONE;
    }
    const uint32_t wait = function_of(read_u32(context + at.context.wait));
    *function = wait;
    for (const ScriptWaitEntry& entry : at.script_waits){
        if (entry.function == wait){
            return entry.wait;
        }
    }
    return ScriptWait::OTHER;
}

//  Each command of a script stands right before the place where it goes on.
int GameMemory::read_message(const Gen4Layout& at, uint32_t context, ScriptWait wait) const{
    uint32_t end = read_u32(context + at.context.position);
    if (wait == ScriptWait::YES_NO){
        end -= 4;
        if (read_u8(end) + read_u8(end + 1) * 256 != at.context.ask_yes_no){
            return -1;
        }
    }else if (wait != ScriptWait::PRINTING){
        return -1;
    }
    if (read_u8(end - 3) + read_u8(end - 2) * 256 == at.context.show_text){
        return read_u8(end - 1);
    }
    const int command = read_u8(end - 4) + read_u8(end - 3) * 256;
    if (command == at.context.show_text_var || command == at.context.show_text_slow){
        const uint16_t number = (uint16_t)(read_u8(end - 2) + read_u8(end - 1) * 256);
        const std::optional<uint16_t> value = number < 0x4000 ? number : var(number);
        return value ? *value & 0xFF : -1;
    }
    return -1;
}

std::optional<ScriptState> GameMemory::script() const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return std::nullopt;
    }
    const uint32_t manager = find_field_task(*at, at->functions.run_script, at->script.bytes);
    if (manager == 0 || read_u32(manager + at->script.magic) != at->script.magic_number){
        return std::nullopt;
    }
    ScriptState state;
    state.id = read_u16(manager + at->script.script);
    state.message_open = read_u8(manager + at->script.message_open) != 0;
    state.result = read_u16(manager + at->script.vars + (at->script.result - 0x8000) * 2);
    state.last_talked = read_u16(manager + at->script.vars + (at->script.last_talked - 0x8000) * 2);
    const uint32_t target = read_pointer(manager + at->script.target, at->object.bytes);
    if (target != 0){
        state.target = read_u32(target + at->object.id);
    }
    for (uint32_t c = 0; c < 2; c++){
        state.trainers[c] = (uint16_t)read_u32(manager + at->script.trainers + c * at->script.trainer_bytes + at->script.trainer_id);
    }

    const uint32_t first = read_pointer(manager + at->script.contexts, at->context.bytes);
    const uint32_t second = read_pointer(manager + at->script.contexts + 4, at->context.bytes);
    state.wait = read_wait(*at, first, &state.wait_function, &state.position);
    state.has_sub_script = second != 0 && read_u8(manager + at->script.sub_context) != 0;
    if (state.has_sub_script){
        uint32_t function = 0;
        state.sub_wait = read_wait(*at, second, &function, &state.sub_position);
        if (state.wait == ScriptWait::NONE || state.wait == ScriptWait::SUB_CONTEXT){
            state.wait_function = function;
        }
    }
    const bool second_speaks = state.has_sub_script && (state.wait == ScriptWait::NONE || state.wait == ScriptWait::SUB_CONTEXT);
    const uint32_t speaker = second_speaks ? second : first;
    if (speaker != 0){
        const uint32_t texts = read_pointer(speaker + at->context.texts, at->context.texts_bank + 2);
        state.bank = texts == 0 ? (uint16_t)0 : read_u16(texts + at->context.texts_bank);
        state.message = read_message(*at, speaker, second_speaks ? state.sub_wait : state.wait);
    }
    if (state.asks() == ScriptWait::YES_NO){
        state.menu = read_menu(*at, read_u32(manager + at->script.yes_no));
        if (state.menu){
            state.menu->accepts_input = !fade_running(*at);
        }
    }else if (state.asks() == ScriptWait::MENU){
        state.menu = read_script_menu(*at);
    }
    return state;
}



//
//  Pokemon and things
//

std::optional<Pokemon> GameMemory::read_pokemon(const Gen4Layout& at, uint32_t address, bool in_party) const{
    const uint32_t bytes = in_party ? at.party.pokemon_bytes : at.party.boxed_bytes;
    if (!has(address, bytes)){
        return std::nullopt;
    }
    std::array<uint8_t, 0xEC> data{};
    if (bytes > data.size()){
        return std::nullopt;
    }
    std::copy_n(m_ram + (address - DsConsole::RAM_ADDRESS), bytes, data.begin());
    auto u16 = [&data](size_t place){
        return (uint16_t)(data[place] | (data[place + 1] << 8));
    };
    auto u32 = [&u16](size_t place){
        return (uint32_t)u16(place) | ((uint32_t)u16(place + 2) << 16);
    };

    //  The game opens a Pokemon to work on it, and closes it in the same loop.
    if ((data[4] & 3) != 0){
        return std::nullopt;
    }
    Pokemon pokemon;
    pokemon.personality = u32(0);
    const uint16_t checksum = u16(6);
    gen4_crypt(data.data() + 8, 0x80, checksum);
    uint32_t sum = 0;
    for (size_t c = 8; c < 0x88; c += 2){
        sum += u16(c);
    }
    if ((sum & 0xffff) != checksum){
        return std::nullopt;
    }

    const std::array<uint8_t, 4> places = gen4_block_places(pokemon.personality);
    const size_t growth = 8 + (size_t)places[0] * 0x20;
    const size_t attacks = 8 + (size_t)places[1] * 0x20;
    const size_t name = 8 + (size_t)places[2] * 0x20;
    pokemon.species = u16(growth);
    pokemon.item = u16(growth + 2);
    pokemon.trainer_id = u32(growth + 4);
    pokemon.experience = u32(growth + 8);
    pokemon.friendship = data[growth + 0x0C];
    pokemon.ability = data[growth + 0x0D];
    for (size_t c = 0; c < 4; c++){
        pokemon.moves[c] = MoveSlot{u16(attacks + c * 2), data[attacks + 8 + c], data[attacks + 0x0C + c]};
    }
    const uint32_t ivs = u32(attacks + 0x10);
    for (uint32_t c = 0; c < 6; c++){
        pokemon.ivs[c] = (uint8_t)bits(ivs, c * 5, 5);
    }
    pokemon.egg = bits(ivs, 30, 1) != 0;
    pokemon.gender = (uint8_t)bits(data[attacks + 0x18], 1, 2);
    pokemon.form = (uint8_t)bits(data[attacks + 0x18], 3, 5);
    for (size_t c = 0; c < 11; c++){
        const uint16_t code = u16(name + c * 2);
        if (code == 0xffff){
            break;
        }
        const char32_t letter = gen4_letter(code);
        append_utf8(pokemon.nickname, letter == 0 ? U'?' : letter);
    }

    if (in_party){
        gen4_crypt(data.data() + 0x88, 0x64, pokemon.personality);
        pokemon.status = u32(0x88);
        pokemon.level = data[0x8C];
        pokemon.hp = u16(0x8E);
        pokemon.max_hp = u16(0x90);
        for (size_t c = 0; c < 5; c++){
            pokemon.stats[c] = u16(0x92 + c * 2);
        }
        //  This part has no checksum of its own.
        if (pokemon.species != 0 && (pokemon.level == 0 || pokemon.level > 100 || pokemon.hp > pokemon.max_hp)){
            return std::nullopt;
        }
    }
    return pokemon;
}

std::optional<std::vector<Pokemon>> GameMemory::read_party(const Gen4Layout& at, uint32_t address) const{
    if (!has(address, at.save.party.bytes)){
        return std::nullopt;
    }
    const uint32_t count = read_u32(address + at.party.count);
    if (count > 6 || read_u32(address + at.party.capacity) > 6){
        return std::nullopt;
    }
    std::vector<Pokemon> party;
    for (uint32_t c = 0; c < count; c++){
        std::optional<Pokemon> pokemon = read_pokemon(at, address + at.party.pokemon + c * at.party.pokemon_bytes, true);
        if (!pokemon){
            return std::nullopt;
        }
        party.emplace_back(std::move(*pokemon));
    }
    return party;
}

std::optional<std::vector<Pokemon>> GameMemory::party() const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return std::nullopt;
    }
    return read_party(*at, save_block(*at, at->save.party.id, at->save.party.bytes));
}

std::optional<Bag> GameMemory::bag() const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return std::nullopt;
    }
    const uint32_t block = save_block(*at, at->save.bag.id, at->save.bag.bytes);
    Bag bag;
    for (size_t pocket = 0; pocket < bag.pockets.size(); pocket++){
        for (uint32_t c = 0; c < at->bag.room[pocket]; c++){
            const uint32_t place = block + at->bag.place[pocket] + c * 4;
            const ItemStack stack{read_u16(place), read_u16(place + 2)};
            if (stack.item != 0 && stack.count != 0){
                bag.pockets[pocket].emplace_back(stack);
            }
        }
    }
    bag.registered = (uint16_t)read_u32(block + at->bag.registered);
    return bag;
}

std::optional<int> GameMemory::boxed_pokemon() const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return std::nullopt;
    }
    const uint32_t block = save_block(*at, at->save.boxes.id, at->save.boxes.bytes);
    int count = 0;
    for (uint32_t c = 0; c < at->boxes.boxes * 30; c++){
        const std::optional<Pokemon> pokemon = read_pokemon(*at, block + at->boxes.pokemon + c * at->party.boxed_bytes, false);
        if (!pokemon){
            return std::nullopt;
        }
        count += pokemon->species != 0 ? 1 : 0;
    }
    return count;
}



//
//  Battle
//

Battler GameMemory::read_battler(const Gen4Layout& at, uint32_t context, uint8_t id) const{
    const uint32_t from = context + at.battle_context.pokemon + id * at.battle_context.pokemon_bytes;
    Battler state;
    state.id = id;
    state.party_slot = read_u8(context + at.battle_context.party_slot + id);
    state.species = read_u16(from + at.battler.species);
    state.form = (uint8_t)bits(read_u8(from + at.battler.form), 0, 5);
    state.shiny = bits(read_u8(from + at.battler.form), 5, 1) != 0;
    state.gender = (uint8_t)bits(read_u8(from + at.battler.gender), 0, 4);
    state.level = read_u8(from + at.battler.level);
    state.hp = as_signed(read_u32(from + at.battler.hp));
    state.max_hp = as_signed(read_u32(from + at.battler.max_hp));
    state.status = read_u32(from + at.battler.status);
    for (uint32_t c = 0; c < 5; c++){
        state.stats[c] = read_u16(from + at.battler.stats + c * 2);
    }
    for (uint32_t c = 0; c < 7; c++){
        //  The first one is for HP, and 6 is "as it is".
        const int stage = (int8_t)read_u8(from + at.battler.stages + 1 + c);
        state.stages[c] = (int8_t)std::clamp(stage - 6, -6, 6);
    }
    for (uint32_t c = 0; c < 2; c++){
        state.types[c] = read_u8(from + at.battler.types + c);
    }
    state.ability = read_u8(from + at.battler.ability);
    state.item = read_u16(from + at.battler.item);
    state.last_move = read_u16(context + at.battle_context.last_move + id * 2u);

    const uint32_t conditions = read_u32(from + at.battler.conditions);
    const uint32_t effects = read_u32(from + at.battler.effects);
    const uint32_t turns = read_u32(from + at.battler.turns);
    state.conditions = conditions;
    state.effects = effects;
    state.confused = (uint8_t)bits(conditions, 0, 3);
    state.infatuated = bits(conditions, 16, 4) != 0;
    state.cursed = bits(conditions, 28, 1) != 0;
    state.nightmare = bits(conditions, 27, 1) != 0;
    state.substitute = bits(conditions, 24, 1) != 0;
    state.focus_energy = bits(conditions, 20, 1) != 0;
    state.transformed = bits(conditions, 21, 1) != 0;
    state.must_recharge = bits(conditions, 22, 1) != 0;
    state.tormented = bits(conditions, 31, 1) != 0;
    //  Uproar, Bide, Thrash and the like, and moves of two turns or more.
    state.locked = bits(conditions, 4, 3) != 0 || bits(conditions, 8, 2) != 0 || bits(conditions, 10, 2) != 0 || bits(conditions, 12, 1) != 0;
    state.leech_seed = bits(effects, 2, 1) != 0;
    state.out_of_reach = bits(effects, 6, 1) != 0 || bits(effects, 7, 1) != 0 || bits(effects, 18, 1) != 0 || bits(effects, 29, 1) != 0;
    state.ingrained = bits(effects, 10, 1) != 0;
    state.drowsy = bits(effects, 11, 2) != 0;
    state.ability_suppressed = bits(effects, 21, 1) != 0;
    state.aqua_ring = bits(effects, 24, 1) != 0;
    state.heal_blocked = bits(effects, 25, 1) != 0;
    state.embargoed = bits(effects, 26, 1) != 0;
    state.magnet_rise = bits(effects, 27, 1) != 0;
    state.trapped = state.ingrained || bits(conditions, 13, 3) != 0 || bits(conditions, 26, 1) != 0;
    state.perish_count = bits(effects, 5, 1) != 0 ? (uint8_t)(bits(turns, 13, 2) + 1) : (uint8_t)0;
    state.disable_turns = (uint8_t)bits(turns, 0, 3);
    state.encore_turns = (uint8_t)bits(turns, 3, 3);
    state.taunt_turns = (uint8_t)bits(turns, 8, 3);
    if (state.disable_turns != 0){
        state.disabled_move = read_u16(from + at.battler.disabled_move);
    }
    if (state.encore_turns != 0){
        state.encored_move = read_u16(from + at.battler.encored_move);
    }
    const bool choice_item = state.item == ITEM_CHOICE_BAND || state.item == ITEM_CHOICE_SCARF || state.item == ITEM_CHOICE_SPECS;
    const bool ignores_items = state.embargoed || (state.ability == ABILITY_KLUTZ && !state.ability_suppressed);
    if (choice_item && !ignores_items){
        state.choice_move = read_u16(from + at.battler.choice_move);
    }

    for (uint32_t c = 0; c < 4; c++){
        BattleMove& move = state.moves[c];
        move.id = read_u16(from + at.battler.moves + c * 2);
        move.pp = read_u8(from + at.battler.pp + c);
        move.pp_ups = read_u8(from + at.battler.pp_ups + c);
    }
    //  After Mimic and the like the held move may be gone; then nothing is held.
    bool knows_choice = false;
    for (const BattleMove& move : state.moves){
        knows_choice = knows_choice || (move.id != 0 && move.id == state.choice_move);
    }
    if (!knows_choice){
        state.choice_move = 0;
    }
    for (BattleMove& move : state.moves){
        move.usable = move.id != 0 && move.pp != 0 &&
            move.id != state.disabled_move &&
            !(state.tormented && move.id == state.last_move) &&
            (state.encored_move == 0 || move.id == state.encored_move) &&
            (state.choice_move == 0 || move.id == state.choice_move);
    }
    return state;
}

std::optional<BattleState> GameMemory::battle() const{
    const Gen4Layout* found = layout();
    if (found == nullptr || !ready()){
        return std::nullopt;
    }
    const Gen4Layout& at = *found;
    uint32_t manager = 0;
    for (const App& app : applications(at)){
        if (app.scene == Scene::BATTLE){
            manager = app.manager;
        }
    }
    const uint32_t setup = manager == 0 ? 0 : read_pointer(manager + at.manager.arguments, at.battle_setup.bytes);
    if (setup == 0){
        return std::nullopt;
    }

    BattleState state;
    const uint32_t type = read_u32(setup + at.battle_setup.type);
    const uint32_t status = read_u32(setup + at.battle_setup.status);
    state.type_bits = type;
    state.status_bits = status;
    state.kind =
        bits(type, 10, 1) != 0 ? BattleKind::CATCH_LESSON :
        bits(type, 5, 1) != 0 ? BattleKind::SAFARI :
        bits(type, 9, 1) != 0 ? BattleKind::PAL_PARK :
        bits(type, 2, 1) != 0 ? BattleKind::LINK :
        bits(type, 7, 1) != 0 ? BattleKind::FRONTIER :
        bits(type, 0, 1) != 0 ? BattleKind::TRAINER : BattleKind::WILD;
    state.doubles = bits(type, 1, 1) != 0;
    state.has_partner = bits(type, 3, 1) != 0;
    state.first_battle = bits(status, 0, 1) != 0;
    state.cannot_run = bits(type, 0, 1) != 0 || bits(status, 2, 1) != 0;
    for (uint32_t c = 0; c < 4; c++){
        state.trainers[c] = (uint16_t)read_u32(setup + at.battle_setup.trainers + c * 4);
    }
    const uint32_t result = bits(read_u32(setup + at.battle_setup.result), 0, 6);
    state.result = result <= 6 ? (BattleResult)result : BattleResult::NONE;

    //  How far the application is: 9 is the battle itself, 10 and up what comes after it.
    const uint32_t phase = read_u32(manager + at.manager.phase);
    const uint32_t step = read_u32(manager + at.manager.state);
    if (phase == 3 || (phase == 2 && step >= 15)){
        state.phase = BattlePhase::DONE;
    }else if (phase != 2 || step < 9){
        state.phase = BattlePhase::STARTING;
    }else if (step == 9){
        state.phase = BattlePhase::RUNNING;
    }else if (step < 13){
        state.phase = BattlePhase::ENDING;
    }else{
        state.phase = BattlePhase::EVOLVING;
    }
    if (state.phase != BattlePhase::RUNNING){
        return state;
    }

    const uint32_t battle = read_pointer(manager + at.manager.data, at.battle.bytes);
    const uint32_t context = battle == 0 ? 0 : read_pointer(battle + at.battle.context, at.battle_context.bytes);
    const uint32_t battlers = battle == 0 ? 0 : read_u32(battle + at.battle.battler_count);
    if (context == 0 || (battlers != 2 && battlers != 4)){
        return state;
    }
    const uint32_t running_result = bits(read_u8(battle + at.battle.result), 0, 6);
    if (running_result != 0 && running_result <= 6){
        state.result = (BattleResult)running_result;
    }
    for (uint8_t c = 0; c < battlers; c++){
        state.battlers.emplace_back(read_battler(at, context, c));
        //  Only two trainers on one side have two parties.
        const bool own_party = !state.doubles || state.has_partner || (bits(type, 4, 1) != 0 && (c & 1) != 0);
        const uint32_t party = read_pointer(battle + at.battle.parties + (own_party ? c : c & 1) * 4u, at.save.party.bytes);
        std::optional<std::vector<Pokemon>> pokemon = party == 0 ? std::nullopt : read_party(at, party);
        if (pokemon){
            state.parties[c] = std::move(*pokemon);
        }
    }
    state.turn = read_u32(context + at.battle_context.turns);

    const uint32_t conditions = read_u32(context + at.battle_context.field_conditions);
    state.weather =
        bits(conditions, 0, 2) != 0 ? Weather::RAIN :
        bits(conditions, 2, 2) != 0 ? Weather::SANDSTORM :
        bits(conditions, 4, 2) != 0 ? Weather::SUN :
        bits(conditions, 6, 2) != 0 ? Weather::HAIL :
        bits(conditions, 15, 1) != 0 ? Weather::FOG : Weather::NONE;
    if (state.weather != Weather::NONE){
        state.weather_turns = (uint8_t)std::min<uint32_t>(read_u32(context + at.battle_context.weather_turns), 255);
    }
    state.gravity = bits(conditions, 12, 3) != 0;
    state.trick_room = bits(conditions, 16, 3) != 0;
    for (uint32_t c = 0; c < 2; c++){
        const uint32_t mask = read_u32(context + at.battle_context.side_mask + c * 4);
        const uint32_t layers = read_u32(context + at.battle_context.side + c * 8 + 4);
        BattleSide& side = state.sides[c];
        side.reflect = bits(mask, 0, 1) != 0;
        side.light_screen = bits(mask, 1, 1) != 0;
        side.safeguard = bits(mask, 3, 1) != 0;
        side.mist = bits(mask, 6, 1) != 0;
        side.stealth_rock = bits(mask, 7, 1) != 0;
        side.tailwind = bits(mask, 8, 2) != 0;
        side.lucky_chant = bits(mask, 12, 3) != 0;
        side.spikes = bits(mask, 2, 1) != 0 ? (uint8_t)bits(layers, 0, 2) : (uint8_t)0;
        side.toxic_spikes = bits(mask, 10, 1) != 0 ? (uint8_t)bits(layers, 2, 2) : (uint8_t)0;
    }

    //  The lesson plays itself: its menus are opened, but not for the player.
    if (state.kind != BattleKind::CATCH_LESSON){
        read_question(at, battle, state);
    }
    return state;
}

void GameMemory::read_question(const Gen4Layout& at, uint32_t battle, BattleState& state) const{
    const uint32_t subscreen = read_pointer(battle + at.battle.subscreen, at.subscreen.bytes);
    const bool sliding = subscreen == 0 || read_u8(subscreen + at.subscreen.sliding) != 0;
    state.cursor_visible = subscreen != 0 && read_u8(subscreen + at.subscreen.cursor_visible) != 0;

    //  The battle's own bag.
    const uint32_t bag = find_task(at, at.functions.battle_bag, at.battle_bag.bytes);
    const uint32_t bag_context = bag == 0 ? 0 : read_pointer(bag + at.battle_bag.context, at.battle_bag.context_bytes);
    if (bag_context != 0){
        const uint32_t cursor = read_pointer(bag + at.battle_bag.cursor, at.battle_cursor.bytes);
        state.cursor_visible = cursor != 0 && read_u8(cursor + at.battle_cursor.visible) != 0;
        state.asked_battler = (uint8_t)(read_u32(bag_context + at.battle_bag.battler) & 3);
        state.bag_last_used = read_u16(bag_context + at.battle_bag.last_item);
        const uint32_t pocket = read_u8(bag + at.battle_bag.pocket);
        const uint8_t step = read_u8(bag + at.battle_bag.state);
        if (step != 1 && pocket < 5){
            state.bag_pocket = (uint8_t)pocket;
            state.bag_page = read_u8(bag_context + at.battle_bag.pages + pocket);
            state.bag_pages = (uint8_t)(read_u8(bag + at.battle_bag.last_pages + pocket) + 1);
            const uint32_t count = std::min<uint32_t>(read_u8(bag + at.battle_bag.counts + pocket), 36);
            for (uint32_t c = 0; c < count; c++){
                const uint32_t item = bag + at.battle_bag.items + (pocket * 36 + c) * 4;
                state.bag_items.emplace_back(ItemStack{read_u16(item), read_u16(item + 2)});
            }
        }
        switch (step){
        case 1:
            state.ask = BattleAsk::BAG_POCKET;
            break;
        case 2:
            state.ask = BattleAsk::BAG_ITEM;
            break;
        case 3:
            state.ask = BattleAsk::BAG_USE;
            state.bag_selected = read_u16(bag_context + at.battle_bag.selected);
            break;
        case 10:
            state.ask = BattleAsk::SUB_MENU_MESSAGE;
            break;
        default:
            break;
        }
        return;
    }

    //  The battle's own party screen.
    const uint32_t party = find_task(at, at.functions.battle_party, at.battle_party.bytes);
    const uint32_t party_context = party == 0 ? 0 : read_pointer(party + at.battle_party.context, at.battle_party.context_bytes);
    if (party_context != 0){
        const uint32_t cursor = read_pointer(party + at.battle_party.cursor, at.battle_cursor.bytes);
        state.cursor_visible = cursor != 0 && read_u8(cursor + at.battle_cursor.visible) != 0;
        state.asked_battler = (uint8_t)(read_u32(party_context + at.battle_party.battler) & 3);
        const uint8_t mode = read_u8(party_context + at.battle_party.mode);
        state.party_mode = mode <= 3 ? (BattlePartyMode)mode : BattlePartyMode::SELECT;
        state.party_selected = read_u8(party_context + at.battle_party.selected);
        for (uint32_t c = 0; c < 6; c++){
            state.party_order[c] = read_u8(party_context + at.battle_party.order + c);
        }
        if (state.party_mode == BattlePartyMode::LEARN_MOVE){
            state.new_move = read_u16(party_context + at.battle_party.move);
        }else if (state.party_mode == BattlePartyMode::USE_ITEM){
            state.bag_selected = read_u16(party_context + at.battle_party.item);
        }
        switch (read_u8(party + at.battle_party.state)){
        case 1:     state.ask = BattleAsk::PARTY_LIST; break;
        case 2:     state.ask = BattleAsk::PARTY_POKEMON; break;
        case 3:     state.ask = BattleAsk::PARTY_SUMMARY; break;
        case 4:     state.ask = BattleAsk::PARTY_MOVES; break;
        case 5:     state.ask = BattleAsk::PARTY_MOVE_SUMMARY; break;
        case 18:    state.ask = BattleAsk::SUB_MENU_MESSAGE; break;
        case 19:    state.ask = BattleAsk::PARTY_LEARN_MOVE; break;
        case 20:    state.ask = BattleAsk::PARTY_CONFIRM_MOVE; break;
        case 21:    state.ask = BattleAsk::PARTY_RESTORE_PP; break;
        default:    break;
        }
        return;
    }

    //  The four questions of the touch screen.
    if (const uint32_t yes_no = find_task(at, at.functions.battle_yes_no, 0x1C); yes_no != 0){
        state.asked_battler = (uint8_t)(read_u8(yes_no + at.ask.yes_no_battler) & 3);
        const uint8_t kind = read_u8(yes_no + at.ask.yes_no_kind);
        state.yes_no = kind <= 5 ? (BattleQuestion)kind : BattleQuestion::OTHER;
        if (state.yes_no == BattleQuestion::FORGET_MOVE || state.yes_no == BattleQuestion::GIVE_UP_MOVE){
            state.new_move = read_u16(yes_no + at.ask.yes_no_move);
        }
        if (read_u8(yes_no + at.ask.yes_no_state) == at.ask.yes_no_open && !sliding){
            state.ask = BattleAsk::YES_NO;
        }
        return;
    }
    if (const uint32_t target = find_task(at, at.functions.battle_target, 0x34); target != 0){
        state.asked_battler = (uint8_t)(read_u8(target + at.ask.target_battler) & 3);
        for (uint32_t c = 0; c < 4; c++){
            state.targets[c] = bits(read_u8(target + at.ask.target_list + c * 8 + 1), 2, 1) != 0;
        }
        if (read_u8(target + at.ask.target_state) == at.ask.target_open && !sliding){
            state.ask = BattleAsk::TARGET;
        }
        return;
    }
    if (const uint32_t moves = find_task(at, at.functions.battle_moves, 0x24); moves != 0){
        state.asked_battler = (uint8_t)(read_u8(moves + at.ask.moves_battler) & 3);
        for (uint32_t c = 0; c < 4; c++){
            state.max_pp[c] = read_u8(moves + at.ask.moves_max_pp + c);
        }
        if (read_u8(moves + at.ask.moves_state) == at.ask.moves_open && !sliding){
            state.ask = BattleAsk::MOVE;
        }
        return;
    }
    if (const uint32_t command = find_task(at, at.functions.battle_command, 0x38); command != 0){
        state.asked_battler = (uint8_t)(read_u8(command + at.ask.command_battler) & 3);
        if (read_u8(command + at.ask.command_state) == at.ask.command_open && !sliding){
            state.ask = BattleAsk::COMMAND;
        }
        return;
    }

    //  What the scripts of the battle ask by themselves.
    if (const uint32_t experience = find_task(at, at.functions.battle_experience, at.ask.script_bytes); experience != 0){
        const uint32_t step = read_u32(experience + at.ask.script_state);
        if (step == at.ask.level_up_1 || step == at.ask.level_up_2){
            state.ask = BattleAsk::LEVEL_UP_BOX;
        }
    }else if (const uint32_t caught = find_task(at, at.functions.battle_catch, at.ask.script_bytes); caught != 0){
        const uint32_t step = read_u32(caught + at.ask.script_state);
        if (step == at.ask.dex_page){
            state.ask = BattleAsk::DEX_PAGE;
        }else if (step == at.ask.naming){
            state.ask = BattleAsk::NAMING;
        }
    }
}



//
//  The other screens
//

std::optional<StartMenuState> GameMemory::start_menu() const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready() || loaded_field(*at) == 0){
        return std::nullopt;
    }
    const uint32_t data = find_field_task(*at, at->functions.start_menu, at->start_menu.bytes);
    const uint32_t menu = data == 0 ? 0 : read_pointer(data + at->start_menu.menu, at->menu.bytes);
    if (menu == 0 || read_u16(data + at->start_menu.state) != 1){
        //  Being built, or something that was chosen in it goes on.
        return data == 0 ? std::nullopt : std::optional<StartMenuState>(StartMenuState());
    }
    const std::optional<MenuState> rows = read_menu(*at, menu);
    if (!rows || rows->values.size() > at->start_menu.max_entries){
        return std::nullopt;
    }
    StartMenuState state;
    for (uint32_t c = 0; c < rows->values.size(); c++){
        const uint8_t entry = read_u8(data + at->start_menu.entries + c);
        if (entry > (uint8_t)StartMenuEntry::RETIRE){
            return std::nullopt;
        }
        state.entries.emplace_back((StartMenuEntry)entry);
    }
    state.cursor = rows->cursor;
    state.accepts_input = !fade_running(*at);
    return state;
}

std::optional<BagMenuState> GameMemory::bag_menu() const{
    const Gen4Layout* at = layout();
    uint32_t step = 0;
    const uint32_t data = at == nullptr ? 0 : screen_data(*at, Scene::BAG, at->bag_menu.bytes, &step);
    const uint32_t context = data == 0 ? 0 : read_pointer(data + at->bag_menu.context, at->bag_menu.context_bytes);
    if (context == 0){
        return std::nullopt;
    }
    BagMenuState state;
    const uint8_t mode = read_u8(context + at->bag_menu.mode);
    state.mode = mode <= 3 ? (BagMode)mode : BagMode::OTHER;

    uint32_t open = 0;
    for (uint32_t c = 0; c < 8; c++){
        const uint32_t pocket = context + at->bag_menu.pockets + c * at->bag_menu.pocket_bytes;
        if (read_pointer(pocket, 4) != 0){
            state.pocket_count++;
        }
        if (c == read_u8(context + at->bag_menu.pocket)){
            open = pocket;
        }
    }
    const uint8_t type = open == 0 ? (uint8_t)0xff : read_u8(open + at->bag_menu.pocket_type);
    if (type > (uint8_t)Pocket::KEY_ITEMS){
        return std::nullopt;
    }
    state.pocket = (Pocket)type;

    const std::optional<MenuState> list = read_list(*at, read_u32(data + at->bag_menu.list));
    if (list){
        const int32_t index = list->value().value_or(MenuState::CANCEL);
        if (index >= 0 && (uint32_t)index < at->bag.room[type]){
            state.selected = index;
            //  The pocket stands in the save, on whole words like all of it.
            state.item = read_u16(read_u32(open) + (uint32_t)index * 4);
        }
    }

    switch (step){
    case 1: case 14: case 16: case 23:
        state.phase = BagPhase::CHOOSE_ITEM;
        break;
    case 3:
        state.phase = BagPhase::MOVE_ITEM;
        break;
    case 4:
        state.phase = BagPhase::CHOOSE_ACTION;
        break;
    case 7:
        state.phase = BagPhase::THROW_AWAY_COUNT;
        break;
    case 9:
        state.phase = BagPhase::CONFIRM_THROW_AWAY;
        break;
    case 11: case 12: case 15: case 22:
        state.phase = BagPhase::MESSAGE;
        break;
    case 13:
        state.phase = BagPhase::USING_ITEM;
        break;
    case 18:
        state.phase = BagPhase::SELL_COUNT;
        break;
    case 20:
        state.phase = BagPhase::CONFIRM_SALE;
        break;
    default:
        break;
    }
    if (state.phase == BagPhase::CHOOSE_ACTION || state.phase == BagPhase::CONFIRM_THROW_AWAY || state.phase == BagPhase::CONFIRM_SALE){
        state.menu = read_menu(*at, read_u32(data + at->bag_menu.menu));
    }
    if (state.phase == BagPhase::CHOOSE_ACTION && state.menu){
        for (int32_t value : state.menu->values){
            BagAction action = value == MenuState::CANCEL ? BagAction::CANCEL : BagAction::OTHER;
            for (const BagActionEntry& entry : at->bag_actions){
                if (entry.function == function_of((uint32_t)value)){
                    action = entry.action;
                }
            }
            state.actions.emplace_back(action);
        }
    }
    if (state.phase == BagPhase::THROW_AWAY_COUNT || state.phase == BagPhase::SELL_COUNT){
        state.count = (int16_t)read_u16(data + at->bag_menu.count);
        state.max_count = read_u16(data + at->bag_menu.limit);
    }
    return state;
}

std::optional<PartyMenuState> GameMemory::party_menu() const{
    const Gen4Layout* at = layout();
    uint32_t step = 0;
    const uint32_t data = at == nullptr ? 0 : screen_data(*at, Scene::PARTY_MENU, at->party_menu.bytes, &step);
    const uint32_t arguments = data == 0 ? 0 : read_pointer(data + at->party_menu.arguments, at->party_menu.arguments_bytes);
    if (arguments == 0){
        return std::nullopt;
    }
    PartyMenuState state;
    state.mode = read_u8(arguments + at->party_menu.mode);
    state.item = read_u16(arguments + at->party_menu.item);
    state.move = read_u16(arguments + at->party_menu.move);
    state.slot = read_u8(data + at->party_menu.cursor);
    state.target = (int)bits(read_u8(data + at->party_menu.target), 0, 6);
    state.cannot_cancel = bits(read_u8(data + at->party_menu.target), 7, 1) != 0;
    if (state.slot > PartyMenuState::CANCEL_SLOT){
        return std::nullopt;
    }
    for (const PartyStepEntry& entry : at->party_steps){
        if (entry.step == step){
            state.phase = entry.phase;
        }
    }
    if (step == at->party_menu.step_item){
        //  What an item does: first a bar that moves, then texts and boxes.
        const uint32_t now = function_of(read_u32(data + at->party_menu.callback));
        if (now == at->functions.party_message || now == at->functions.party_level_up){
            state.phase = PartyPhase::MESSAGE;
        }
    }
    if (state.phase == PartyPhase::CONTEXT_MENU || state.phase == PartyPhase::MOVE_LIST || state.phase == PartyPhase::YES_NO){
        state.menu = read_menu(*at, read_u32(data + at->party_menu.menu));
    }
    if (step == at->party_menu.step_swap_items){
        state.question = PartyQuestion::SWAP_ITEMS;
    }else if (step == at->party_menu.step_question){
        const uint32_t if_yes = function_of(read_u32(data + at->party_menu.if_yes));
        if (if_yes == at->functions.party_forget[0] || if_yes == at->functions.party_forget[1]){
            state.question = PartyQuestion::FORGET_MOVE;
        }else if (if_yes == at->functions.party_give_up[0] || if_yes == at->functions.party_give_up[1]){
            state.question = PartyQuestion::GIVE_UP_MOVE;
        }
    }
    if (state.phase == PartyPhase::CONTEXT_MENU && state.menu){
        for (int32_t value : state.menu->values){
            PartyAction action = value == MenuState::CANCEL ? PartyAction::CANCEL : PartyAction::OTHER;
            for (const PartyActionEntry& entry : at->party_actions){
                if (entry.function == function_of((uint32_t)value)){
                    action = entry.action;
                }
            }
            state.actions.emplace_back(action);
        }
    }
    return state;
}

std::optional<SummaryState> GameMemory::summary() const{
    const Gen4Layout* at = layout();
    uint32_t step = 0;
    const uint32_t data = at == nullptr ? 0 : screen_data(*at, Scene::SUMMARY, at->summary.bytes, &step);
    const uint32_t arguments = data == 0 ? 0 : read_pointer(data + at->summary.arguments, at->summary.arguments_bytes);
    if (arguments == 0){
        return std::nullopt;
    }
    SummaryState state;
    state.selecting_move = read_u8(arguments + at->summary.mode) == 2;
    state.new_move = read_u16(arguments + at->summary.move);
    state.pokemon = read_u8(arguments + at->summary.pokemon);
    state.page = read_u8(data + at->summary.page);
    state.cursor = (int)bits(read_u8(data + at->summary.cursor), 0, 4);
    state.message = step == 10;
    state.accepts_input = state.selecting_move ? step == 9 : step == 2 || step == 7 || step == 8;
    return state;
}

std::optional<OptionsState> GameMemory::options() const{
    const Gen4Layout* at = layout();
    const uint32_t data = at == nullptr ? 0 : screen_data(*at, Scene::OPTIONS, at->options.bytes);
    if (data == 0){
        return std::nullopt;
    }
    OptionsState state;
    const uint32_t step = read_u32(data + at->options.state);
    state.accepts_input = step == 2;
    state.asks_to_save = at->options.asks_to_save && step == 5;
    state.b_forgets = !at->options.asks_to_save;
    state.cursor = (int)bits(read_u32(data + at->options.cursor), 2, 3);
    if (state.cursor > OptionsState::CLOSE_ROW){
        return std::nullopt;
    }
    const uint16_t saved = read_u16(data + at->options.saved);
    const uint32_t old_values[6] = {
        bits(saved, 0, 4), bits(saved, 4, 2), bits(saved, 6, 1), bits(saved, 7, 1), bits(saved, 8, 2), bits(saved, 10, 5),
    };
    for (uint32_t c = 0; c < 6; c++){
        state.rows[c] = at->options.rows[c];
        state.values[c] = (uint8_t)read_u16(data + at->options.entries + state.rows[c] * at->options.entry_bytes + 2);
        state.changed = state.changed || state.values[c] != old_values[c];
    }
    return state;
}

std::optional<NamingState> GameMemory::naming() const{
    const Gen4Layout* at = layout();
    uint32_t step = 0;
    const uint32_t data = at == nullptr ? 0 : screen_data(*at, Scene::NAMING, at->naming.bytes, &step);
    if (data == 0){
        return std::nullopt;
    }
    NamingState state;
    const uint32_t kind = read_u32(data + at->naming.type);
    state.kind = kind <= 3 ? (NamingKind)kind : NamingKind::OTHER;
    state.max_length = as_signed(read_u32(data + at->naming.max_length));
    state.page = as_signed(read_u32(data + at->naming.page));
    state.cursor_x = as_signed(read_u32(data + at->naming.cursor_x));
    state.cursor_y = as_signed(read_u32(data + at->naming.cursor_y));
    if (state.cursor_x < 0 || state.cursor_x >= NamingState::COLUMNS || state.cursor_y < 0 || state.cursor_y >= NamingState::ROWS){
        return std::nullopt;
    }
    for (uint32_t y = 0; y < (uint32_t)NamingState::ROWS; y++){
        for (uint32_t x = 0; x < (uint32_t)NamingState::COLUMNS; x++){
            state.keys[y][x] = read_u16(data + at->naming.keys + (y * (uint32_t)NamingState::COLUMNS + x) * 2);
        }
    }
    state.text = read_text(data + at->naming.text, std::min<uint32_t>(read_u16(data + at->naming.length), 32));
    state.accepts_input = step == 2 && read_u32(data + at->naming.state) == 4;
    return state;
}

std::optional<StarterState> GameMemory::starter() const{
    const Gen4Layout* at = layout();
    const uint32_t data = at == nullptr ? 0 : screen_data(*at, Scene::CHOOSE_STARTER, at->starter.bytes);
    if (data == 0){
        return std::nullopt;
    }
    StarterState state;
    const uint32_t cursor = read_u32(data + at->starter.cursor);
    if (cursor > 2){
        return std::nullopt;
    }
    state.cursor = (int)cursor;
    const uint32_t phase = read_u32(data + at->starter.phase);
    const uint32_t step = read_u32(data + at->starter.step);
    if (phase == 3 && step == 8){
        state.phase = StarterPhase::CHOOSE;
    }else if (phase == 4 && step == 3){
        state.phase = StarterPhase::CONFIRM;
        state.menu = read_menu(*at, read_u32(data + at->starter.yes_no));
    }
    return state;
}

std::optional<MainMenuState> GameMemory::main_menu() const{
    const Gen4Layout* at = layout();
    uint32_t step = 0;
    const uint32_t data = at == nullptr ? 0 : screen_data(*at, Scene::MAIN_MENU, at->main_menu.bytes, &step);
    if (data == 0){
        return std::nullopt;
    }
    MainMenuState state;
    const uint32_t cursor = read_u32(data + at->main_menu.cursor);
    if (cursor >= at->main_menu.option_count){
        return std::nullopt;
    }
    state.cursor = (int)cursor;
    for (uint32_t c = 0; c < at->main_menu.option_count && c < state.present.size(); c++){
        state.present[c] = read_u32(data + at->main_menu.options + c * 4) != 0;
    }
    const uint32_t alert = read_u32(data + at->main_menu.alert);
    state.alert_open = alert == 18;
    state.accepts_input = step == 5 && alert == 15;
    state.confirms_new_game = step == 6;
    return state;
}

std::optional<RowanIntroState> GameMemory::rowan_intro() const{
    const Gen4Layout* at = layout();
    const uint32_t data = at == nullptr ? 0 : screen_data(*at, Scene::ROWAN_INTRO, at->rowan.bytes);
    if (data == 0){
        return std::nullopt;
    }
    RowanIntroState state;
    state.state = read_u32(data + at->rowan.state);
    state.gender = read_u8(data + at->rowan.gender);
    switch (state.state){
    case 2: case 5: case 17: case 20: case 27: case 30: case 42: case 46: case 49: case 58:
    case 61: case 66: case 72: case 75: case 79: case 84: case 88: case 95: case 101:
        state.need = RowanNeed::PRESS_A;
        break;
    case 12: case 14: case 16: case 18: case 33: case 34: case 35: case 36: case 37: case 38:
        state.need = RowanNeed::PRESS_A_OR_B;
        break;
    case 7:
        state.need = RowanNeed::INFO_MENU;
        break;
    case 22:
        state.need = RowanNeed::TOUCH_YES_NO;
        break;
    case 47:
        state.need = RowanNeed::TOUCH_BALL;
        break;
    case 67:
        state.need = RowanNeed::CHOOSE_GENDER;
        break;
    case 73:
        state.need = RowanNeed::GENDER_YES_NO;
        break;
    case 77: case 93:
        state.need = RowanNeed::NAMING;
        break;
    case 80:
        state.need = RowanNeed::NAME_YES_NO;
        break;
    case 90:
        state.need = RowanNeed::RIVAL_NAMES;
        break;
    case 96:
        state.need = RowanNeed::RIVAL_YES_NO;
        break;
    default:
        break;
    }
    const bool list =
        state.need == RowanNeed::INFO_MENU || state.need == RowanNeed::GENDER_YES_NO || state.need == RowanNeed::NAME_YES_NO ||
        state.need == RowanNeed::RIVAL_NAMES || state.need == RowanNeed::RIVAL_YES_NO;
    if (list && read_u32(data + at->rowan.list_state) == 1){
        state.menu = read_list(*at, read_u32(data + at->rowan.list));
        if (state.menu && (state.need == RowanNeed::INFO_MENU || state.need == RowanNeed::RIVAL_NAMES)){
            state.menu->cancel_with_b = false;
        }
    }
    return state;
}

std::optional<ShopState> GameMemory::shop() const{
    const Gen4Layout* at = layout();
    const uint32_t data = at == nullptr || !ready() ? 0 : find_field_task(*at, at->functions.shop, at->shop.bytes);
    if (data == 0){
        return std::nullopt;
    }
    ShopState state;
    state.kind = read_u8(data + at->shop.kind);
    switch (read_u8(data + at->shop.state)){
    case 1:
        state.phase = ShopPhase::CHOOSE_ACTION;
        break;
    case 4:
        state.phase = ShopPhase::CHOOSE_ITEM;
        break;
    case 6:
        state.phase = ShopPhase::COUNT;
        break;
    case 7:
        state.phase = ShopPhase::PRINTING_CONFIRM;
        break;
    case 8:
        state.phase = ShopPhase::CONFIRM;
        break;
    case 9: case 10: case 11:
        state.phase = ShopPhase::MESSAGE;
        break;
    case 14: case 15: case 16: case 17: case 18:
        state.phase = ShopPhase::SELLING;
        break;
    case 19: case 20:
        state.phase = ShopPhase::GOODBYE;
        break;
    default:
        break;
    }
    const uint32_t items = read_u32(data + at->shop.items);
    const uint32_t count = read_u8(data + at->shop.item_count);
    if ((items & 1) == 0 && has(items, count * 2)){
        for (uint32_t c = 0; c < count; c++){
            state.items.emplace_back(read_u16(items + c * 2));
        }
    }
    if (state.phase == ShopPhase::CHOOSE_ACTION || state.phase == ShopPhase::CONFIRM){
        state.menu = read_menu(*at, read_u32(data + at->shop.menu));
    }else if (state.phase == ShopPhase::CHOOSE_ITEM){
        state.menu = read_list(*at, read_u32(data + at->shop.list));
    }
    if (state.phase == ShopPhase::COUNT || state.phase == ShopPhase::PRINTING_CONFIRM || state.phase == ShopPhase::CONFIRM || state.phase == ShopPhase::MESSAGE){
        state.item = read_u16(data + at->shop.item);
        state.count = (int16_t)read_u16(data + at->shop.amount);
        state.max_count = read_u16(data + at->shop.amount_max);
        state.price = read_u32(data + at->shop.price);
    }
    return state;
}

std::optional<EvolutionState> GameMemory::evolution() const{
    const Gen4Layout* at = layout();
    if (at == nullptr || !ready()){
        return std::nullopt;
    }
    uint32_t data = 0;
    for (const App& app : applications(*at)){
        if (app.scene == Scene::EVOLUTION){
            data = find_task(*at, at->functions.evolution, at->evolution.bytes);
        }
    }
    if (data == 0){
        return std::nullopt;
    }
    EvolutionState state;
    state.from = read_u16(data + at->evolution.from);
    state.into = read_u16(data + at->evolution.into);
    state.new_move = read_u16(data + at->evolution.move);
    state.b_stops_it = bits(read_u32(data + at->evolution.bits), 0, 1) != 0;
    const uint32_t step = read_u8(data + at->evolution.state);
    if (step < 8){
        state.step = EvolutionStep::PRINTING;
    }else if (step == 8){
        state.step = EvolutionStep::ANIMATING;
    }else if (step == 21){
        state.step = EvolutionStep::LEARN_MOVE_YES_NO;
    }else if (step == 23){
        state.step = EvolutionStep::CHOOSE_MOVE;
    }else if (step == 35){
        state.step = EvolutionStep::STOP_LEARNING_YES_NO;
    }else if (step >= 37){
        state.step = EvolutionStep::ENDING;
    }
    if (state.step == EvolutionStep::LEARN_MOVE_YES_NO || state.step == EvolutionStep::STOP_LEARNING_YES_NO){
        state.menu = read_menu(*at, read_u32(data + at->evolution.menu));
    }
    return state;
}

std::optional<MoveTutorState> GameMemory::move_tutor() const{
    const Gen4Layout* at = layout();
    uint32_t step = 0;
    const uint32_t data = at == nullptr ? 0 : screen_data(*at, Scene::MOVE_TUTOR, at->move_tutor.bytes, &step);
    const uint32_t input = data == 0 ? 0 : read_pointer(data + at->move_tutor.data, at->move_tutor.data_bytes);
    if (input == 0){
        return std::nullopt;
    }
    MoveTutorState state;
    const uint32_t count = read_u8(data + at->move_tutor.move_count);
    const uint32_t moves = read_u32(input + at->move_tutor.moves);
    if ((moves & 1) == 0 && has(moves, count * 2)){
        for (uint32_t c = 0; c < count; c++){
            const uint16_t move = read_u16(moves + c * 2);
            if (move == 0 || move == 0xffff){
                break;
            }
            state.moves.emplace_back(move);
        }
    }
    if (step == 1){
        state.phase = MoveTutorPhase::CHOOSE_MOVE;
        state.menu = read_list(*at, read_u32(data + at->move_tutor.list));
    }else if (step == 4){
        state.phase = MoveTutorPhase::YES_NO;
        state.menu = read_menu(*at, read_u32(data + at->move_tutor.yes_no));
    }else if (step == 11){
        state.phase = MoveTutorPhase::SUMMARY;
    }
    return state;
}

std::optional<TownMapState> GameMemory::town_map() const{
    const Gen4Layout* at = layout();
    uint32_t step = 0;
    const uint32_t data = at == nullptr ? 0 : screen_data(*at, Scene::TOWN_MAP, at->town_map.bytes, &step);
    const uint32_t graphics = data == 0 ? 0 : read_pointer(data + at->town_map.graphics, at->town_map.graphics_bytes);
    if (graphics == 0){
        return std::nullopt;
    }
    TownMapState state;
    const uint8_t mode = read_u8(data + at->town_map.mode);
    state.mode = mode <= 2 ? (TownMapMode)mode : TownMapMode::OTHER;
    state.cursor_x = as_signed(read_u32(graphics + at->town_map.cursor_x));
    state.cursor_z = as_signed(read_u32(graphics + at->town_map.cursor_z));
    state.map = (uint16_t)read_u32(data + at->town_map.map);
    //  1 and lower: the map isn't growing or shrinking just now.
    state.accepts_input = step == 4 && read_u8(graphics + at->town_map.zoom) <= 1;
    return state;
}


}
}
}
