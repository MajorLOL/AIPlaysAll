/*  AIPlaysAll AI Plays: facts of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Where the English editions keep what in the memory, the names of their
 *  maps, items and people, which tiles can be walked on, and the steps of the
 *  story: what ClaudePlays_RedBlueYellow.h works with. Facts from the public
 *  disassemblies in tables of our own.
 *
 *  No Qt.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_RedBlueYellowData_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_RedBlueYellowData_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <string>
#include <vector>
#include "../ClaudePlays_TilePath.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace RedBlueYellow{


enum class Edition{
    RED,
    BLUE,
    YELLOW,
};

//  The addresses in the memory, by the names the disassemblies give them. Red
//  and Blue have the same. 0: this edition has no such thing.
struct Addresses{
    uint16_t wSpriteStateData1 = 0;
    uint16_t wSpriteStateData2 = 0;
    uint16_t wTileMap = 0;
    uint16_t wOverworldMap = 0;
    uint16_t wTopMenuItemY = 0;
    uint16_t wTopMenuItemX = 0;
    uint16_t wCurrentMenuItem = 0;
    uint16_t wMaxMenuItem = 0;
    uint16_t wMenuWatchedKeys = 0;
    uint16_t wListScrollOffset = 0;
    uint16_t wListMenuID = 0;
    uint16_t wListCount = 0;
    uint16_t wListPointer = 0;
    uint16_t wPlayerMonNumber = 0;
    uint16_t wMenuItemToSwap = 0;
    uint16_t wPartyMenuTypeOrMessageID = 0;
    uint16_t wItemQuantity = 0;
    uint16_t wMaxItemQuantity = 0;
    uint16_t wItemList = 0;
    uint16_t wNamingScreenType = 0;
    uint16_t wNamingScreenNameLength = 0;
    uint16_t wAlphabetCase = 0;
    uint16_t wWalkCounter = 0;
    uint16_t wJoyIgnore = 0;
    uint16_t wSimulatedJoypadStatesIndex = 0;
    uint16_t wNPCMovementScriptPointerTableNum = 0;
    uint16_t wMiscFlags = 0;
    uint16_t wCurMap = 0;
    uint16_t wYCoord = 0;
    uint16_t wXCoord = 0;
    uint16_t wLastMap = 0;
    uint16_t wCurMapTileset = 0;
    uint16_t wCurMapHeight = 0;
    uint16_t wCurMapWidth = 0;
    uint16_t wCurMapConnections = 0;
    uint16_t wNorthConnectedMap = 0;
    uint16_t wSouthConnectedMap = 0;
    uint16_t wWestConnectedMap = 0;
    uint16_t wEastConnectedMap = 0;
    uint16_t wNumberOfWarps = 0;
    uint16_t wWarpEntries = 0;
    uint16_t wNumSigns = 0;
    uint16_t wSignCoords = 0;
    uint16_t wSignTextIDs = 0;
    uint16_t wNumSprites = 0;
    uint16_t wMapSpriteData = 0;
    uint16_t wMapSpriteExtraData = 0;
    uint16_t wTilesetBank = 0;
    uint16_t wTilesetBlocksPtr = 0;
    uint16_t wGrassTile = 0;
    uint16_t wTilesetTalkingOverTiles = 0;
    uint16_t wToggleableObjectList = 0;
    uint16_t wToggleableObjectFlags = 0;
    uint16_t wPartyCount = 0;
    uint16_t wPartySpecies = 0;
    uint16_t wPartyMons = 0;
    uint16_t wPartyMonNicks = 0;
    uint16_t wNumBagItems = 0;
    uint16_t wBagItems = 0;
    uint16_t wNumBoxItems = 0;
    uint16_t wBoxItems = 0;
    uint16_t wPlayerMoney = 0;
    uint16_t wPlayerCoins = 0;
    uint16_t wPlayerName = 0;
    uint16_t wRivalName = 0;
    uint16_t wOptions = 0;
    uint16_t wObtainedBadges = 0;
    uint16_t wPokedexOwned = 0;
    uint16_t wPokedexSeen = 0;
    uint16_t wCurrentBoxNum = 0;
    uint16_t wBoxCount = 0;
    uint16_t wBoxSpecies = 0;
    uint16_t wBoxMons = 0;
    uint16_t wBoxMonNicks = 0;
    uint16_t wEventFlags = 0;
    uint16_t wPlayTimeHours = 0;
    uint16_t wNumHoFTeams = 0;
    uint16_t wStatusFlags1 = 0;
    uint16_t wStatusFlags3 = 0;
    uint16_t wStatusFlags4 = 0;
    uint16_t wStatusFlags5 = 0;
    uint16_t wStatusFlags6 = 0;
    uint16_t wMovementFlags = 0;
    uint16_t wWalkBikeSurfState = 0;
    uint16_t wTownVisitedFlag = 0;
    uint16_t wSafariSteps = 0;
    uint16_t wNumSafariBalls = 0;
    uint16_t wMapPalOffset = 0;
    uint16_t wRepelRemainingSteps = 0;
    uint16_t wIsInBattle = 0;
    uint16_t wBattleType = 0;
    uint16_t wBattleMon = 0;
    uint16_t wBattleMonNick = 0;
    uint16_t wEnemyMon = 0;
    uint16_t wEnemyMonNick = 0;
    uint16_t wTrainerClass = 0;
    uint16_t wEnemyPartyCount = 0;
    uint16_t wEnemyMonPartyPos = 0;
    uint16_t wEnemyMons = 0;
    uint16_t wPlayerMonStatMods = 0;
    uint16_t wEnemyMonStatMods = 0;
    uint16_t wPlayerBattleStatus1 = 0;
    uint16_t wEnemyBattleStatus1 = 0;
    uint16_t wPlayerDisabledMove = 0;
    uint16_t wBattleResult = 0;
    uint16_t wPikachuHappiness = 0;
    uint16_t wFirstLockTrashCanIndex = 0;
    uint16_t wSecondLockTrashCanIndex = 0;
    uint16_t hUILayoutFlags = 0;
    uint16_t hWY = 0;
};
const Addresses& addresses(Edition edition);
struct AddressName{
    const char* name;
    uint16_t address;
};
//  All of them, for the tests.
std::vector<AddressName> address_names(Edition edition);

//  Where the maps are in the cartridge, and a few bytes of its program that
//  tell an English edition from another one.
struct CartridgePlaces{
    uint16_t header_pointers_bank;
    uint16_t header_pointers;
    uint16_t header_banks_bank;
    uint16_t header_banks;
    uint16_t tilesets_bank;
    uint16_t tilesets;
    uint16_t toggles_bank;
    uint16_t toggle_pointers;
    uint16_t toggles;
    uint16_t loop;              //  "call" to "frame" is there.
    uint16_t frame;
    uint16_t menu_input;        //  Clears "shaking" first.
    uint16_t shaking;
};
const CartridgePlaces& cartridge_places(Edition edition);


//  The numbers of maps, items and tilesets that the program goes by.
namespace Maps{
    const uint8_t PALLET_TOWN = 0x00;
    const uint8_t VIRIDIAN_CITY = 0x01;
    const uint8_t LAVENDER_TOWN = 0x04;
    const uint8_t SAFFRON_CITY = 0x0a;
    const uint8_t FIRST_ROUTE = 0x0c;
    const uint8_t ROUTE_17 = 0x1c;
    const uint8_t FIRST_INDOOR = 0x25;
    const uint8_t OAKS_LAB = 0x28;
    const uint8_t ROCK_TUNNEL_1F = 0x52;
    const uint8_t SS_ANNE_3F = 0x61;
    const uint8_t SS_ANNE_BOW = 0x63;
    const uint8_t VICTORY_ROAD_1F = 0x6c;
    const uint8_t CELADON_MART_ELEVATOR = 0x7f;
    const uint8_t SAFARI_ZONE_GATE = 0x9c;
    const uint8_t VICTORY_ROAD_2F = 0xc2;
    const uint8_t VICTORY_ROAD_3F = 0xc6;
    const uint8_t ROCKET_HIDEOUT_B1F = 0xc7;
    const uint8_t ROCKET_HIDEOUT_B2F = 0xc8;
    const uint8_t ROCKET_HIDEOUT_B4F = 0xca;
    const uint8_t ROCKET_HIDEOUT_ELEVATOR = 0xcb;
    const uint8_t SAFARI_ZONE_EAST = 0xd9;
    const uint8_t SAFARI_ZONE_NORTH_REST_HOUSE = 0xe1;
    const uint8_t SILPH_CO_ELEVATOR = 0xec;
    const uint8_t ROUTE_22 = 0x21;
    const uint8_t ROUTE_23 = 0x22;
    const uint8_t ROUTE_5_GATE = 0x46;
    const uint8_t VERMILION_GYM = 0x5c;
    const uint8_t ROUTE_6_GATE = 0x49;
    const uint8_t ROUTE_7_GATE = 0x4c;
    const uint8_t ROUTE_8_GATE = 0x4f;
    const uint8_t ROUTE_16_GATE_1F = 0xba;
    const uint8_t ROUTE_18_GATE_1F = 0xbe;
    const uint8_t ROUTE_22_GATE = 0xc1;
    const uint8_t SILPH_CO_2F = 0xcf;
    const uint8_t SILPH_CO_8F = 0xd5;
    const uint8_t SILPH_CO_9F = 0xe9;
    const uint8_t SILPH_CO_11F = 0xeb;
    const uint8_t LAST_MAP = 0xff;      //  An exit to where the player came in.
    const uint8_t COUNT = 0xf9;
}
namespace Items{
    const uint8_t MASTER_BALL = 0x01;
    const uint8_t ULTRA_BALL = 0x02;
    const uint8_t GREAT_BALL = 0x03;
    const uint8_t POKE_BALL = 0x04;
    const uint8_t BICYCLE = 0x06;
    const uint8_t MOON_STONE = 0x0a;
    const uint8_t ANTIDOTE = 0x0b;
    const uint8_t FULL_RESTORE = 0x10;
    const uint8_t POTION = 0x14;
    const uint8_t SECRET_KEY = 0x2b;
    const uint8_t CARD_KEY = 0x30;
    const uint8_t NUGGET = 0x31;
    const uint8_t FRESH_WATER = 0x3c;
    const uint8_t SODA_POP = 0x3d;
    const uint8_t LEMONADE = 0x3e;
    const uint8_t SS_TICKET = 0x3f;
    const uint8_t GOLD_TEETH = 0x40;
    const uint8_t SILPH_SCOPE = 0x48;
    const uint8_t POKE_FLUTE = 0x49;
    const uint8_t LIFT_KEY = 0x4a;
    const uint8_t HM01 = 0xc4;
    const uint8_t HM05 = 0xc8;
    const uint8_t TM01 = 0xc9;
    const uint8_t TM50 = 0xfa;
}
namespace Tilesets{
    const uint8_t OVERWORLD = 0;
    const uint8_t MART = 2;
    const uint8_t POKECENTER = 6;
    const uint8_t GYM = 7;
    const uint8_t SHIP = 13;
    const uint8_t SHIP_PORT = 14;
    const uint8_t PLATEAU = 23;
    const uint8_t COUNT = 25;
}


//  "Viridian City"; empty: no such map.
std::string map_name(uint8_t map);
//  "SUPER POTION", "TM28 (Dig)", "HM01 (Cut)"; empty: no such item.
std::string item_name(uint8_t item);
//  As the game writes it in its lists: "TM28".
std::string item_name_in_game(uint8_t item);
bool is_key_item(uint8_t item);
bool is_machine(uint8_t item);
//  The number of the move of a TM or an HM; 0: it is none.
int machine_move(uint8_t item);
//  The game has an order of its own for the species: the number in the
//  Pokedex. 0: no such species.
int dex_number(uint8_t species);
//  "the nurse"
std::string person_name(Edition edition, uint8_t picture);
bool is_item_ball(Edition edition, uint8_t picture);
bool is_boulder(Edition edition, uint8_t picture);
bool is_snorlax(Edition edition, uint8_t picture);
//  "Bug Catcher"
std::string trainer_name(uint8_t trainer_class);
//  "Boulder", "Cascade", ... by the number of the bit.
std::string badge_name(int badge);

//  Two texts are the same but for capitals, spaces and signs ("POKe BALL" and
//  "Poke Ball"). "short_form()": only small letters and digits.
std::string short_form(const std::string& text);


//  Which tiles of a tileset can be walked on, lead out when they are stepped
//  on, are talked over, and are tall grass (0xff: none).
struct TilesetRow{
    std::vector<uint8_t> passable;
    std::vector<uint8_t> exits;
    std::vector<uint8_t> counters;
    uint8_t grass;
};
//  Null: no such tileset.
const TilesetRow* tileset(uint8_t number);
bool is_water(uint8_t tileset, uint8_t tile);
bool is_cut_tree(uint8_t tileset, uint8_t tile);
//  Standing on "standing" and going that way onto "ahead" is a jump.
bool is_ledge(uint8_t tileset, Step step, uint8_t standing, uint8_t ahead);
//  Nobody can step from one of these tiles to the other: they are not at the
//  same height.
bool not_level(uint8_t tileset, uint8_t standing, uint8_t ahead, bool on_water);
//  On an exit, with this tile in front that way: the way out.
bool is_way_out(Step step, uint8_t ahead);
//  Arrow tiles that carry the player off: where to. False: none is there.
bool carried_off(uint8_t map, Tile tile, Tile& end);
//  A hole in the floor: whoever steps on it, or a boulder, falls to the floor
//  below.
bool is_hole(uint8_t map, Tile tile);


//  What happened in the story, as the game remembers it.
enum class Event{
    GOT_STARTER,
    BATTLED_RIVAL_IN_OAKS_LAB,
    GOT_OAKS_PARCEL,
    OAK_GOT_PARCEL,
    GOT_POKEDEX,
    BEAT_BROCK,
    BEAT_MT_MOON_EXIT_SUPER_NERD,
    BEAT_CERULEAN_RIVAL,
    GOT_NUGGET,
    GOT_SS_TICKET,
    BEAT_MISTY,
    BEAT_CERULEAN_ROCKET_THIEF,
    GOT_HM01,
    SS_ANNE_LEFT,
    BEAT_LT_SURGE,
    GOT_BIKE_VOUCHER,
    GOT_BICYCLE,
    GOT_HM05,
    FOUND_ROCKET_HIDEOUT,
    ROCKET_DROPPED_LIFT_KEY,
    BEAT_ROCKET_HIDEOUT_GIOVANNI,
    BEAT_ERIKA,
    BEAT_POKEMON_TOWER_RIVAL,
    BEAT_GHOST_MAROWAK,
    RESCUED_MR_FUJI,
    GOT_POKE_FLUTE,
    BEAT_ROUTE12_SNORLAX,
    BEAT_ROUTE16_SNORLAX,
    GOT_HM02,
    GOT_HM03,
    GOT_HM04,
    GAVE_GOLD_TEETH,
    BEAT_KOGA,
    BEAT_SILPH_CO_RIVAL,
    BEAT_SILPH_CO_GIOVANNI,
    GOT_MASTER_BALL,
    BEAT_SABRINA,
    BEAT_BLAINE,
    BEAT_VIRIDIAN_GYM_GIOVANNI,
    BEAT_ROUTE22_RIVAL_1ST_BATTLE,
    BEAT_ROUTE22_RIVAL_2ND_BATTLE,
    PASSED_CASCADEBADGE_CHECK,
    PASSED_EARTHBADGE_CHECK,
    VICTORY_ROAD_1_BOULDER_ON_SWITCH,
    VICTORY_ROAD_2_BOULDER_ON_SWITCH1,
    VICTORY_ROAD_2_BOULDER_ON_SWITCH2,
    VICTORY_ROAD_3_BOULDER_ON_SWITCH1,
    VICTORY_ROAD_3_BOULDER_ON_SWITCH2,
    BEAT_LORELEIS_ROOM_TRAINER_0,
    BEAT_BRUNOS_ROOM_TRAINER_0,
    BEAT_AGATHAS_ROOM_TRAINER_0,
    BEAT_LANCE,
    BEAT_CHAMPION_RIVAL,
    IN_SAFARI_ZONE,
    MANSION_SWITCH_ON,
    GOT_TM06,
    VIRIDIAN_GYM_OPEN,
    FIRST_LOCK_OPENED,
    SECOND_LOCK_OPENED,
};
//  The number of its bit.
uint16_t event_number(Edition edition, Event event);


//  How far the story is.
struct StoryState{
    Edition edition = Edition::RED;
    uint8_t badges = 0;
    //  A bit for each town that was visited (Pallet Town: 0).
    uint16_t towns = 0;
    bool guards_have_their_drink = false;
    int halls_of_fame = 0;
    std::function<bool(Event)> happened;
    //  In the bag.
    std::function<bool(uint8_t)> has_item;

    bool badge(int number) const{ return (badges >> number & 1) != 0; }
    bool town(int map) const{ return (towns >> map & 1) != 0; }
};
struct StoryStep{
    const char* title;
    //  Where to go and what to do.
    const char* hint;
    //  In Yellow, where it is another one. Null: the same.
    const char* hint_yellow;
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
