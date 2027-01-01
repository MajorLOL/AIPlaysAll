/*  AIPlaysAll AI Plays: facts of Pokemon Gold, Silver and Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Where the English editions keep what in the memory, the names of their
 *  maps, items and people, what the ground of a map is, and the steps of the
 *  story: what ClaudePlays_GoldSilverCrystal.h works with. Facts from the
 *  public disassemblies in tables of our own.
 *
 *  No Qt.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_GoldSilverCrystalData_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_GoldSilverCrystalData_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <string>
#include <vector>
#include "../ClaudePlays_TilePath.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace GoldSilverCrystal{


enum class Edition{
    GOLD,
    SILVER,
    CRYSTAL,        //  1.0 and 1.1: the same places
};

//  The addresses in the memory, by the names the disassemblies give them. Gold
//  and Silver have the same.
struct Addresses{
    uint16_t wTilemap = 0;
    uint16_t wOverworldMapBlocks = 0;
    uint16_t wMapGroup = 0;
    uint16_t wMapNumber = 0;
    uint16_t wYCoord = 0;
    uint16_t wXCoord = 0;
    uint16_t wMapStatus = 0;
    uint16_t wMapEventStatus = 0;
    uint16_t wScriptRunning = 0;
    uint16_t wPlayerStepFlags = 0;
    uint16_t wPlayerState = 0;
    uint16_t wPlayerDirection = 0;
    uint16_t wObjectStructs = 0;
    uint16_t wMapObjects = 0;
    uint16_t wObjectMasks = 0;
    uint16_t wMapHeight = 0;
    uint16_t wMapWidth = 0;
    uint16_t wMapTileset = 0;
    uint16_t wEnvironment = 0;
    uint16_t wTilesetCollisionBank = 0;
    uint16_t wTilesetCollisionAddress = 0;
    uint16_t wBackupMapGroup = 0;
    uint16_t wBackupMapNumber = 0;
    uint16_t wPartyCount = 0;
    uint16_t wPartySpecies = 0;
    uint16_t wPartyMons = 0;
    uint16_t wPartyMonNicknames = 0;
    uint16_t wCurBattleMon = 0;
    uint16_t wNumItems = 0;
    uint16_t wNumKeyItems = 0;
    uint16_t wNumBalls = 0;
    uint16_t wTMsHMs = 0;
    uint16_t wCurPocket = 0;
    uint16_t wMoney = 0;
    uint16_t wCoins = 0;
    uint16_t wPlayerName = 0;
    uint16_t wJohtoBadges = 0;
    uint16_t wKantoBadges = 0;
    uint16_t wPokedexCaught = 0;
    uint16_t wEventFlags = 0;
    uint16_t wPokegearFlags = 0;
    uint16_t wStatusFlags = 0;
    uint16_t wStatusFlags2 = 0;
    uint16_t wBikeFlags = 0;
    uint16_t wCurBox = 0;
    uint16_t sBoxCount = 0;
    uint16_t wVisitedSpawns = 0;
    uint16_t wOptions = 0;
    uint16_t wTimeOfDay = 0;
    uint16_t wCurDay = 0;
    uint16_t hHours = 0;
    uint16_t hMinutes = 0;
    uint16_t wRepelEffect = 0;
    uint16_t wHallOfFameCount = 0;
    uint16_t wSpecialPhoneCallID = 0;
    uint16_t wBattleMode = 0;
    uint16_t wBattleType = 0;
    uint16_t wBattleMon = 0;
    uint16_t wBattleMonNickname = 0;
    uint16_t wEnemyMon = 0;
    uint16_t wOtherTrainerClass = 0;
    uint16_t wOTPartyCount = 0;
    uint16_t wPlayerStatLevels = 0;
    uint16_t wEnemyStatLevels = 0;
    uint16_t wPlayerSubStatus1 = 0;
    uint16_t wPlayerRolloutCount = 0;
    uint16_t wPlayerFuryCutterCount = 0;
    uint16_t wEnemySubStatus1 = 0;
    uint16_t wEnemyRolloutCount = 0;
    uint16_t wEnemyFuryCutterCount = 0;
    uint16_t wPlayerSubStatus3 = 0;
    uint16_t wPlayerSubStatus4 = 0;
    uint16_t wEnemySubStatus3 = 0;
    uint16_t wEnemySubStatus4 = 0;
    uint16_t wPlayerScreens = 0;
    uint16_t wEnemyScreens = 0;
    uint16_t wPlayerDisableCount = 0;
    uint16_t wParkBallsRemaining = 0;
    uint16_t w2DMenuCursorInitY = 0;
    uint16_t w2DMenuCursorInitX = 0;
    uint16_t w2DMenuNumRows = 0;
    uint16_t w2DMenuNumCols = 0;
    uint16_t w2DMenuFlags1 = 0;
    uint16_t w2DMenuCursorOffsets = 0;
    uint16_t wMenuCursorY = 0;
    uint16_t wMenuCursorX = 0;
    uint16_t wMenuScrollPosition = 0;
    uint16_t wScrollingMenuListSize = 0;
    uint16_t wMenuData_ScrollingMenuItemFormat = 0;
    uint16_t wMenuData_ItemsPointerAddr = 0;
    uint16_t wMenuBorderTopCoord = 0;
    uint16_t wTMHMPocketCursor = 0;
    uint16_t wTMHMPocketScrollPosition = 0;
    uint16_t wItemQuantity = 0;
    uint16_t wItemQuantityChange = 0;
    uint16_t wCurMartCount = 0;
    uint16_t wNamingScreenMaxNameLength = 0;
    uint16_t wNamingScreenCurNameLength = 0;
    uint16_t wNamingScreenCursorObjectPointer = 0;
    uint16_t wNamingScreenLetterCase = 0;
    uint16_t wTownMapPlayerIconLandmark = 0;
    uint16_t wJumptableIndex = 0;
    uint16_t wPokegearCard = 0;
    uint16_t wRadioTuningKnob = 0;
    uint16_t wCurElevatorCount = 0;
    uint16_t wPhoneList = 0;
    uint16_t hInMenu = 0;
    uint16_t hWY = 0;
};
const Addresses& addresses(Edition edition);
struct AddressName{
    const char* name;
    uint16_t address;
};
//  All of them, for the tests.
std::vector<AddressName> address_names(Edition edition);

//  Where the maps are in the cartridge, and two pieces of its program that tell
//  an English edition from another one.
struct CartridgePlaces{
    uint16_t groups_bank;
    uint16_t groups;
    uint16_t tilesets_bank;
    uint16_t tilesets;
    uint16_t spawns_bank;
    uint16_t spawns;
    uint16_t flypoints_bank;
    uint16_t flypoints;
    uint16_t loop_bank;         //  The program that runs the maps: it begins
    uint16_t loop;              //  by clearing "status" and reading it back.
    uint16_t status;
    uint16_t delay;             //  In the part that is always in: sets
    uint16_t waits;             //  "waits" to 1.
};
const CartridgePlaces& cartridge_places(Edition edition);


//  A map is a group and a number in it: 0x1801 is number 1 of group 24.
inline uint16_t map_id(int group, int number){ return (uint16_t)(group << 8 | number); }
//  How many maps the group has; 0: no such group.
int maps_in_group(Edition edition, int group);
bool is_map(Edition edition, uint16_t map);
//  "Violet City"; empty: no such map.
std::string map_name(Edition edition, uint16_t map);
//  By its name as it is above; 0: this edition has none.
uint16_t map_by_name(Edition edition, const std::string& name);

//  Maps that the program goes by. (They have the same numbers in all three.)
namespace Maps{
    const uint16_t NEW_BARK_TOWN = 0x1804;
    const uint16_t POKECENTER_2F = 0x1401;
    const uint16_t OLIVINE_PORT = 0x0f01;
    const uint16_t VERMILION_PORT = 0x0f02;
    const uint16_t INDIGO_PLATEAU = 0x1002;
}
//  What a map is.
namespace Environments{
    const uint8_t TOWN = 1;
    const uint8_t ROUTE = 2;
    const uint8_t INDOOR = 3;
    const uint8_t CAVE = 4;
    const uint8_t GATE = 6;
    const uint8_t DUNGEON = 7;
}


namespace Items{
    const uint8_t MASTER_BALL = 0x01;
    const uint8_t ULTRA_BALL = 0x02;
    const uint8_t GREAT_BALL = 0x04;
    const uint8_t POKE_BALL = 0x05;
    const uint8_t BICYCLE = 0x07;
    const uint8_t ANTIDOTE = 0x09;
    const uint8_t FULL_RESTORE = 0x0e;
    const uint8_t MAX_POTION = 0x0f;
    const uint8_t HYPER_POTION = 0x10;
    const uint8_t SUPER_POTION = 0x11;
    const uint8_t POTION = 0x12;
    const uint8_t REVIVE = 0x27;
    const uint8_t MAX_REVIVE = 0x28;
    const uint8_t RED_SCALE = 0x42;
    const uint8_t SECRETPOTION = 0x43;
    const uint8_t SS_TICKET = 0x44;
    const uint8_t MYSTERY_EGG = 0x45;
    const uint8_t CARD_KEY = 0x7f;
    const uint8_t MACHINE_PART = 0x80;
    const uint8_t BASEMENT_KEY = 0x85;
    const uint8_t PASS = 0x86;
    const uint8_t HEAVY_BALL = 0x9d;
    const uint8_t LEVEL_BALL = 0x9f;
    const uint8_t LURE_BALL = 0xa0;
    const uint8_t FAST_BALL = 0xa1;
    const uint8_t FRIEND_BALL = 0xa4;
    const uint8_t MOON_BALL = 0xa5;
    const uint8_t LOVE_BALL = 0xa6;
    const uint8_t SQUIRTBOTTLE = 0xaf;
    const uint8_t PARK_BALL = 0xb1;
    const uint8_t TM01 = 0xbf;
    const uint8_t HM01 = 0xf3;
    const uint8_t HM07 = 0xf9;
}
//  The four pockets of the bag, in the order the RIGHT button goes through
//  them.
enum class Pocket{ ITEMS, BALLS, KEY_ITEMS, MACHINES };
const char* pocket_name(Pocket pocket);         //  "items", "TMs and HMs"
Pocket pocket_of(uint8_t item);
//  "SUPER POTION", "TM28 (Dig)", "HM01 (Cut)"; empty: no such item.
std::string item_name(uint8_t item);
//  As the game writes it in its lists: "TM28".
std::string item_name_in_game(uint8_t item);
bool is_ball(uint8_t item);
//  A machine by its place among the 57 (TM01 is 0, HM01 is 50), and back.
const int MACHINES = 57;
int machine_place(uint8_t item);                //  -1: it is none
uint8_t machine_item(int place);
//  The number of the move of a TM or an HM; 0: it is none.
int machine_move(uint8_t item);

//  "the nurse", "an item ball"
std::string person_name(uint8_t picture);
namespace Pictures{
    const uint8_t BIG_SNORLAX = 0x33;
    const uint8_t NURSE = 0x37;
    const uint8_t CLERK = 0x39;
    const uint8_t SUDOWOODO = 0x52;
    const uint8_t ITEM_BALL = 0x54;
    const uint8_t ROCK = 0x59;
    const uint8_t BOULDER = 0x5a;
    const uint8_t FRUIT_TREE = 0x5d;
    const uint8_t WEIRD_TREE = 0xf4;
}
//  "Bug Catcher", "Gym Leader Falkner"
std::string trainer_name(uint8_t trainer_class);
//  0 to 7: Zephyr to Rising, 8 to 15: Boulder to Earth.
const int BADGES = 16;
std::string badge_name(int badge);
namespace Badges{
    const int ZEPHYR = 0;       //  FLASH
    const int HIVE = 1;         //  CUT
    const int PLAIN = 2;        //  STRENGTH
    const int FOG = 3;          //  SURF
    const int MINERAL = 4;
    const int STORM = 5;        //  FLY
    const int GLACIER = 6;      //  WHIRLPOOL
    const int RISING = 7;       //  WATERFALL
}

//  Two texts are the same but for capitals, spaces and signs ("POKe BALL" and
//  "Poke Ball"). "short_form()": only small letters and digits.
std::string short_form(const std::string& text);


//  The collision byte of a place says what it is.
namespace Collision{
    const uint8_t WALL = 0x07;
    const uint8_t UNKNOWN = 0xff;
}
enum class Permission{ LAND, WATER, WALL };
Permission permission(uint8_t collision);
bool is_ice(uint8_t collision);
bool is_grass(uint8_t collision);           //  Tall or long: wild Pokemon
bool is_cut_tree(uint8_t collision);
bool is_headbutt_tree(uint8_t collision);
bool is_whirlpool(uint8_t collision);
bool is_waterfall(uint8_t collision);
bool is_counter(uint8_t collision);
bool is_pit(uint8_t collision);
//  An exit that takes whoever steps on it along at once (a door, stairs, a
//  ladder, a hole); the others (carpets) need the direction pressed on them.
bool is_exit_by_itself(uint8_t collision);
bool is_carpet(uint8_t collision, Step& step);
//  Standing on it, a step that way is a jump over the next place.
bool is_ledge(uint8_t collision, Step step);
//  A wall along that side of the place: nobody leaves it or comes onto it
//  there.
bool has_side_wall(uint8_t collision, Step side);
//  Water (a current, a waterfall) or ground that carries whoever comes onto it
//  one place on. False: it does not.
bool carries(uint8_t collision, Step& step);


//  What a place is that is no floor: "a PC", "a bookshelf"; empty: nothing
//  special.
std::string thing_name(uint8_t collision);

//  0: always male, 0xfe: always female, 0xff: it has no gender; else female when
//  its attack and speed genes together (four bits each) are not above it.
uint8_t gender_ratio(int national_dex);


//  What happened in the story, by the number of its bit (the same in all
//  three).
enum class Event : uint16_t{
    GOT_A_POKEMON_FROM_ELM = 26,
    GOT_MYSTERY_EGG_FROM_MR_POKEMON = 30,
    GAVE_MYSTERY_EGG_TO_ELM = 31,
    GOT_TOGEPI_EGG_FROM_ELMS_AIDE = 45,
    GOT_HM05_FLASH = 20,
    CLEARED_SLOWPOKE_WELL = 43,
    HERDED_FARFETCHD = 41,
    GOT_HM01_CUT = 16,
    GOT_BICYCLE = 91,
    BEAT_WHITNEY = 1215,
    GOT_SQUIRTBOTTLE = 92,
    FOUGHT_SUDOWOODO = 42,
    RELEASED_THE_BEASTS = 123,
    GOT_HM03_SURF = 18,
    JASMINE_EXPLAINED_AMPHYS_SICKNESS = 55,
    GOT_HM04_STRENGTH = 19,
    GOT_SECRETPOTION_FROM_PHARMACY = 35,
    GOT_HM02_FLY = 17,
    JASMINE_RETURNED_TO_GYM = 32,
    DECIDED_TO_HELP_LANCE = 96,
    GOT_HM06_WHIRLPOOL = 21,
    CLEARED_ROCKET_HIDEOUT = 34,
    BEAT_ROCKET_EXECUTIVEM_3 = 1395,
    USED_BASEMENT_KEY = 73,
    RECEIVED_CARD_KEY = 74,
    USED_THE_CARD_KEY_IN_THE_RADIO_TOWER = 37,
    CLEARED_RADIO_TOWER = 33,
    GOT_HM07_WATERFALL = 1672,
    BEAT_CLAIR = 1220,
    GOT_MASTER_BALL_FROM_ELM = 124,
    RIVAL_VICTORY_ROAD = 1730,
    GOT_SS_TICKET_FROM_ELM = 36,
    FAST_SHIP_FIRST_TIME = 48,
    MET_MANAGER_AT_POWER_PLANT = 202,
    MET_ROCKET_GRUNT_AT_CERULEAN_GYM = 203,
    FOUND_MACHINE_PART_IN_CERULEAN_GYM = 251,
    RETURNED_MACHINE_PART = 201,
    FOUGHT_SNORLAX = 1872,
    BLUE_IN_CINNABAR = 1909,
    OPENED_MT_SILVER = 1871,
    RED_IN_MT_SILVER = 1890,
};
struct EventName{
    const char* name;
    uint16_t number;
};
//  All of them, for the tests.
std::vector<EventName> event_names();


//  How far the story is.
struct StoryState{
    Edition edition = Edition::GOLD;
    uint16_t badges = 0;            //  Kanto's in the high byte
    uint8_t pokegear = 0;           //  Its cards; 3: the EXPN CARD
    int halls_of_fame = 0;
    std::function<bool(Event)> happened;
    //  In the bag.
    std::function<bool(uint8_t)> has_item;

    bool badge(int number) const{ return (badges >> number & 1) != 0; }
    bool kanto() const{ return halls_of_fame > 0; }
};
struct StoryStep{
    const char* title;
    //  Where to go and what to do.
    const char* hint;
    //  In Crystal, where it is another one. Null: the same.
    const char* hint_crystal;
    bool (*done)(const StoryState& state);
};
const std::vector<StoryStep>& story();
//  The first step that is not done; the size of story(): all of them are.
size_t story_step(const StoryState& state);


}
}
}
}
#endif
