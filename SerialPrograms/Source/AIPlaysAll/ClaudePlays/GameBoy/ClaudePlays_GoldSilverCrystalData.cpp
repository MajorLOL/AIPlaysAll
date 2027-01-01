/*  AIPlaysAll AI Plays: facts of Pokemon Gold, Silver and Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>
#include "../ClaudePlays_BattleBrain.h"
#include "ClaudePlays_GoldSilverCrystalData.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace GoldSilverCrystal{

namespace{

struct AddressRow{
    const char* name;
    uint16_t Addresses::* field;
    uint16_t gold_silver;
    uint16_t crystal;
};
struct MapRow{
    uint16_t gold_silver;
    uint16_t crystal;
    const char* name;
};
struct ItemRow{
    uint8_t pocket;
    const char* name;
};

const AddressRow ADDRESSES[] = {
    {"wTilemap", &Addresses::wTilemap, 0xc3a0, 0xc4a0},
    {"wOverworldMapBlocks", &Addresses::wOverworldMapBlocks, 0xc700, 0xc800},
    {"wMapGroup", &Addresses::wMapGroup, 0xda00, 0xdcb5},
    {"wMapNumber", &Addresses::wMapNumber, 0xda01, 0xdcb6},
    {"wYCoord", &Addresses::wYCoord, 0xda02, 0xdcb7},
    {"wXCoord", &Addresses::wXCoord, 0xda03, 0xdcb8},
    {"wMapStatus", &Addresses::wMapStatus, 0xd159, 0xd432},
    {"wMapEventStatus", &Addresses::wMapEventStatus, 0xd15a, 0xd433},
    {"wScriptRunning", &Addresses::wScriptRunning, 0xd15f, 0xd438},
    {"wPlayerStepFlags", &Addresses::wPlayerStepFlags, 0xce85, 0xd150},
    {"wPlayerState", &Addresses::wPlayerState, 0xd682, 0xd95d},
    {"wPlayerDirection", &Addresses::wPlayerDirection, 0xd205, 0xd4de},
    {"wObjectStructs", &Addresses::wObjectStructs, 0xd1fd, 0xd4d6},
    {"wMapObjects", &Addresses::wMapObjects, 0xd445, 0xd71e},
    {"wObjectMasks", &Addresses::wObjectMasks, 0xd545, 0xd81e},
    {"wMapHeight", &Addresses::wMapHeight, 0xd087, 0xd19e},
    {"wMapWidth", &Addresses::wMapWidth, 0xd088, 0xd19f},
    {"wMapTileset", &Addresses::wMapTileset, 0xd082, 0xd199},
    {"wEnvironment", &Addresses::wEnvironment, 0xd083, 0xd19a},
    {"wTilesetCollisionBank", &Addresses::wTilesetCollisionBank, 0xd0c8, 0xd1df},
    {"wTilesetCollisionAddress", &Addresses::wTilesetCollisionAddress, 0xd0c9, 0xd1e0},
    {"wBackupMapGroup", &Addresses::wBackupMapGroup, 0xd9f6, 0xdcad},
    {"wBackupMapNumber", &Addresses::wBackupMapNumber, 0xd9f7, 0xdcae},
    {"wPartyCount", &Addresses::wPartyCount, 0xda22, 0xdcd7},
    {"wPartySpecies", &Addresses::wPartySpecies, 0xda23, 0xdcd8},
    {"wPartyMons", &Addresses::wPartyMons, 0xda2a, 0xdcdf},
    {"wPartyMonNicknames", &Addresses::wPartyMonNicknames, 0xdb8c, 0xde41},
    {"wCurBattleMon", &Addresses::wCurBattleMon, 0xcfc6, 0xd0d4},
    {"wNumItems", &Addresses::wNumItems, 0xd5b7, 0xd892},
    {"wNumKeyItems", &Addresses::wNumKeyItems, 0xd5e1, 0xd8bc},
    {"wNumBalls", &Addresses::wNumBalls, 0xd5fc, 0xd8d7},
    {"wTMsHMs", &Addresses::wTMsHMs, 0xd57e, 0xd859},
    {"wCurPocket", &Addresses::wCurPocket, 0xce65, 0xcf65},
    {"wMoney", &Addresses::wMoney, 0xd573, 0xd84e},
    {"wCoins", &Addresses::wCoins, 0xd57a, 0xd855},
    {"wPlayerName", &Addresses::wPlayerName, 0xd1a3, 0xd47d},
    {"wJohtoBadges", &Addresses::wJohtoBadges, 0xd57c, 0xd857},
    {"wKantoBadges", &Addresses::wKantoBadges, 0xd57d, 0xd858},
    {"wPokedexCaught", &Addresses::wPokedexCaught, 0xdbe4, 0xde99},
    {"wEventFlags", &Addresses::wEventFlags, 0xd7b7, 0xda72},
    {"wOptions", &Addresses::wOptions, 0xd199, 0xcfcc},
    {"wPokegearFlags", &Addresses::wPokegearFlags, 0xd67c, 0xd957},
    {"wStatusFlags", &Addresses::wStatusFlags, 0xd571, 0xd84c},
    {"wStatusFlags2", &Addresses::wStatusFlags2, 0xd572, 0xd84d},
    {"wBikeFlags", &Addresses::wBikeFlags, 0xd93f, 0xdbf5},
    {"wCurBox", &Addresses::wCurBox, 0xd8bc, 0xdb72},
    {"sBoxCount", &Addresses::sBoxCount, 0xad6c, 0xad10},
    {"wVisitedSpawns", &Addresses::wVisitedSpawns, 0xd9ee, 0xdca5},
    {"wTimeOfDay", &Addresses::wTimeOfDay, 0xd157, 0xd269},
    {"wCurDay", &Addresses::wCurDay, 0xd1f2, 0xd4cb},
    {"hHours", &Addresses::hHours, 0xff96, 0xff94},
    {"hMinutes", &Addresses::hMinutes, 0xff98, 0xff96},
    {"wRepelEffect", &Addresses::wRepelEffect, 0xd9eb, 0xdca1},
    {"wHallOfFameCount", &Addresses::wHallOfFameCount, 0xd683, 0xd95e},
    {"wSpecialPhoneCallID", &Addresses::wSpecialPhoneCallID, 0xd97b, 0xdc31},
    {"wBattleMode", &Addresses::wBattleMode, 0xd116, 0xd22d},
    {"wBattleType", &Addresses::wBattleType, 0xd119, 0xd230},
    {"wBattleMon", &Addresses::wBattleMon, 0xcb0c, 0xc62c},
    {"wBattleMonNickname", &Addresses::wBattleMonNickname, 0xcb01, 0xc621},
    {"wEnemyMon", &Addresses::wEnemyMon, 0xd0ef, 0xd206},
    {"wOtherTrainerClass", &Addresses::wOtherTrainerClass, 0xd118, 0xd22f},
    {"wOTPartyCount", &Addresses::wOTPartyCount, 0xdd55, 0xd280},
    {"wPlayerStatLevels", &Addresses::wPlayerStatLevels, 0xcbaa, 0xc6cc},
    {"wEnemyStatLevels", &Addresses::wEnemyStatLevels, 0xcbb2, 0xc6d4},
    {"wPlayerSubStatus1", &Addresses::wPlayerSubStatus1, 0xcb46, 0xc668},
    {"wPlayerRolloutCount", &Addresses::wPlayerRolloutCount, 0xcb50, 0xc672},
    {"wPlayerFuryCutterCount", &Addresses::wPlayerFuryCutterCount, 0xcb56, 0xc678},
    {"wEnemySubStatus1", &Addresses::wEnemySubStatus1, 0xcb4b, 0xc66d},
    {"wEnemyRolloutCount", &Addresses::wEnemyRolloutCount, 0xcb58, 0xc67a},
    {"wEnemyFuryCutterCount", &Addresses::wEnemyFuryCutterCount, 0xcb5e, 0xc680},
    {"wPlayerSubStatus3", &Addresses::wPlayerSubStatus3, 0xcb48, 0xc66a},
    {"wPlayerSubStatus4", &Addresses::wPlayerSubStatus4, 0xcb49, 0xc66b},
    {"wEnemySubStatus3", &Addresses::wEnemySubStatus3, 0xcb4d, 0xc66f},
    {"wEnemySubStatus4", &Addresses::wEnemySubStatus4, 0xcb4e, 0xc670},
    {"wPlayerScreens", &Addresses::wPlayerScreens, 0xcbdd, 0xc6ff},
    {"wEnemyScreens", &Addresses::wEnemyScreens, 0xcbde, 0xc700},
    {"wPlayerDisableCount", &Addresses::wPlayerDisableCount, 0xcb53, 0xc675},
    {"wParkBallsRemaining", &Addresses::wParkBallsRemaining, 0xd9c3, 0xdc79},
    {"w2DMenuCursorInitY", &Addresses::w2DMenuCursorInitY, 0xced8, 0xcfa1},
    {"w2DMenuCursorInitX", &Addresses::w2DMenuCursorInitX, 0xced9, 0xcfa2},
    {"w2DMenuNumRows", &Addresses::w2DMenuNumRows, 0xceda, 0xcfa3},
    {"w2DMenuNumCols", &Addresses::w2DMenuNumCols, 0xcedb, 0xcfa4},
    {"w2DMenuFlags1", &Addresses::w2DMenuFlags1, 0xcedc, 0xcfa5},
    {"w2DMenuCursorOffsets", &Addresses::w2DMenuCursorOffsets, 0xcede, 0xcfa7},
    {"wMenuCursorY", &Addresses::wMenuCursorY, 0xcee0, 0xcfa9},
    {"wMenuCursorX", &Addresses::wMenuCursorX, 0xcee1, 0xcfaa},
    {"wMenuScrollPosition", &Addresses::wMenuScrollPosition, 0xcfd4, 0xd0e4},
    {"wScrollingMenuListSize", &Addresses::wScrollingMenuListSize, 0xd041, 0xd144},
    {"wMenuData_ScrollingMenuItemFormat", &Addresses::wMenuData_ScrollingMenuItemFormat, 0xcecb, 0xcf94},
    {"wMenuData_ItemsPointerAddr", &Addresses::wMenuData_ItemsPointerAddr, 0xcecd, 0xcf96},
    {"wMenuBorderTopCoord", &Addresses::wMenuBorderTopCoord, 0xceb9, 0xcf82},
    {"wTMHMPocketCursor", &Addresses::wTMHMPocketCursor, 0xcfcd, 0xd0dc},
    {"wTMHMPocketScrollPosition", &Addresses::wTMHMPocketScrollPosition, 0xcfd2, 0xd0e2},
    {"wItemQuantity", &Addresses::wItemQuantity, 0xd00a, 0xd10d},
    {"wItemQuantityChange", &Addresses::wItemQuantityChange, 0xd009, 0xd10c},
    {"wCurMartCount", &Addresses::wCurMartCount, 0xcfec, 0xd0f0},
    {"wNamingScreenMaxNameLength", &Addresses::wNamingScreenMaxNameLength, 0xc5d3, 0xc6d3},
    {"wNamingScreenCurNameLength", &Addresses::wNamingScreenCurNameLength, 0xc5d2, 0xc6d2},
    {"wNamingScreenCursorObjectPointer", &Addresses::wNamingScreenCursorObjectPointer, 0xc5d5, 0xc6d5},
    {"wNamingScreenLetterCase", &Addresses::wNamingScreenLetterCase, 0xce64, 0xcf64},
    {"wTownMapPlayerIconLandmark", &Addresses::wTownMapPlayerIconLandmark, 0xceed, 0xd002},
    {"wJumptableIndex", &Addresses::wJumptableIndex, 0xce63, 0xcf63},
    {"wPokegearCard", &Addresses::wPokegearCard, 0xce64, 0xcf64},
    {"wRadioTuningKnob", &Addresses::wRadioTuningKnob, 0xd67d, 0xd958},
    {"wCurElevatorCount", &Addresses::wCurElevatorCount, 0xcfec, 0xd0f0},
    {"wPhoneList", &Addresses::wPhoneList, 0xd9c6, 0xdc7c},
    {"hInMenu", &Addresses::hInMenu, 0xffac, 0xffaa},
    {"hWY", &Addresses::hWY, 0xffd4, 0xffd2},
};

const CartridgePlaces PLACES_GOLD_SILVER = {
    0x25, 0x40ed, 0x05, 0x56be, 0x05, 0x5319, 0x24, 0x5bcc,
    0x25, 0x65f9, 0xd159, 0x032e, 0xceea,
};
const CartridgePlaces PLACES_CRYSTAL = {
    0x25, 0x4000, 0x13, 0x5596, 0x05, 0x52ab, 0x24, 0x5c5e,
    0x25, 0x66b0, 0xd432, 0x045a, 0xcfb3,
};

//  Group and number, in Gold and Silver and in Crystal (0: not there).
const MapRow MAP_NAMES[] = {
    {0x0101, 0x0101, "Olivine Pokecenter 1F"},
    {0x0102, 0x0102, "Olivine Gym"},
    {0x0103, 0x0103, "Olivine Tim's House"},
    {0x0104, 0x0104, "Olivine House Beta"},
    {0x0105, 0x0105, "Olivine Punishment Speech House"},
    {0x0106, 0x0106, "Olivine Good Rod House"},
    {0x0107, 0x0107, "Olivine Cafe"},
    {0x0108, 0x0108, "Olivine Mart"},
    {0x0109, 0x0109, "Route 38 Ecruteak Gate"},
    {0x010a, 0x010a, "Route 39 Barn"},
    {0x010b, 0x010b, "Route 39 Farmhouse"},
    {0x010c, 0x010c, "Route 38"},
    {0x010d, 0x010d, "Route 39"},
    {0x010e, 0x010e, "Olivine City"},
    {0x0201, 0x0201, "Mahogany Red Gyarados Speech House"},
    {0x0202, 0x0202, "Mahogany Gym"},
    {0x0203, 0x0203, "Mahogany Pokecenter 1F"},
    {0x0204, 0x0204, "Route 42 Ecruteak Gate"},
    {0x0205, 0x0205, "Route 42"},
    {0x0206, 0x0206, "Route 44"},
    {0x0207, 0x0207, "Mahogany Town"},
    {0x0301, 0x0301, "Sprout Tower 1F"},
    {0x0302, 0x0302, "Sprout Tower 2F"},
    {0x0303, 0x0303, "Sprout Tower 3F"},
    {0x0304, 0x0304, "Tin Tower 1F"},
    {0x0305, 0x0305, "Tin Tower 2F"},
    {0x0306, 0x0306, "Tin Tower 3F"},
    {0x0307, 0x0307, "Tin Tower 4F"},
    {0x0308, 0x0308, "Tin Tower 5F"},
    {0x0309, 0x0309, "Tin Tower 6F"},
    {0x030a, 0x030a, "Tin Tower 7F"},
    {0x030b, 0x030b, "Tin Tower 8F"},
    {0x030c, 0x030c, "Tin Tower 9F"},
    {0x030d, 0x030d, "Burned Tower 1F"},
    {0x030e, 0x030e, "Burned Tower B1F"},
    {0x030f, 0x030f, "National Park"},
    {0x0310, 0x0310, "National Park Bug Contest"},
    {0x0311, 0x0311, "Radio Tower 1F"},
    {0x0312, 0x0312, "Radio Tower 2F"},
    {0x0313, 0x0313, "Radio Tower 3F"},
    {0x0314, 0x0314, "Radio Tower 4F"},
    {0x0315, 0x0315, "Radio Tower 5F"},
    {0x0316, 0x0316, "Ruins of Alph Outside"},
    {0x0317, 0x0317, "Ruins of Alph Ho-Oh Chamber"},
    {0x0318, 0x0318, "Ruins of Alph Kabuto Chamber"},
    {0x0319, 0x0319, "Ruins of Alph Omanyte Chamber"},
    {0x031a, 0x031a, "Ruins of Alph Aerodactyl Chamber"},
    {0x031b, 0x031b, "Ruins of Alph Inner Chamber"},
    {0x031c, 0x031c, "Ruins of Alph Research Center"},
    {0x0000, 0x031d, "Ruins of Alph Ho-Oh Item Room"},
    {0x0000, 0x031e, "Ruins of Alph Kabuto Item Room"},
    {0x0000, 0x031f, "Ruins of Alph Omanyte Item Room"},
    {0x0000, 0x0320, "Ruins of Alph Aerodactyl Item Room"},
    {0x0000, 0x0321, "Ruins of Alph Ho-Oh Word Room"},
    {0x0000, 0x0322, "Ruins of Alph Kabuto Word Room"},
    {0x0000, 0x0323, "Ruins of Alph Omanyte Word Room"},
    {0x0000, 0x0324, "Ruins of Alph Aerodactyl Word Room"},
    {0x031d, 0x0325, "Union Cave 1F"},
    {0x031e, 0x0326, "Union Cave B1F"},
    {0x031f, 0x0327, "Union Cave B2F"},
    {0x0320, 0x0328, "Slowpoke Well B1F"},
    {0x0321, 0x0329, "Slowpoke Well B2F"},
    {0x0322, 0x032a, "Olivine Lighthouse 1F"},
    {0x0323, 0x032b, "Olivine Lighthouse 2F"},
    {0x0324, 0x032c, "Olivine Lighthouse 3F"},
    {0x0325, 0x032d, "Olivine Lighthouse 4F"},
    {0x0326, 0x032e, "Olivine Lighthouse 5F"},
    {0x0327, 0x032f, "Olivine Lighthouse 6F"},
    {0x0328, 0x0330, "Mahogany Mart 1F"},
    {0x0329, 0x0331, "Team Rocket Base B1F"},
    {0x032a, 0x0332, "Team Rocket Base B2F"},
    {0x032b, 0x0333, "Team Rocket Base B3F"},
    {0x032c, 0x0334, "Ilex Forest"},
    {0x032d, 0x0335, "Goldenrod Underground"},
    {0x032e, 0x0336, "Goldenrod Underground Switch Room Entrances"},
    {0x032f, 0x0337, "Goldenrod Dept. Store B1F"},
    {0x0330, 0x0338, "Goldenrod Underground Warehouse"},
    {0x0331, 0x0339, "Mt. Mortar 1F Outside"},
    {0x0332, 0x033a, "Mt. Mortar 1F Inside"},
    {0x0333, 0x033b, "Mt. Mortar 2F Inside"},
    {0x0334, 0x033c, "Mt. Mortar B1F"},
    {0x0335, 0x033d, "Ice Path 1F"},
    {0x0336, 0x033e, "Ice Path B1F"},
    {0x0337, 0x033f, "Ice Path B2F Mahogany Side"},
    {0x0338, 0x0340, "Ice Path B2F Blackthorn Side"},
    {0x0339, 0x0341, "Ice Path B3F"},
    {0x033a, 0x0342, "Whirl Island NW"},
    {0x033b, 0x0343, "Whirl Island NE"},
    {0x033c, 0x0344, "Whirl Island SW"},
    {0x033d, 0x0345, "Whirl Island Cave"},
    {0x033e, 0x0346, "Whirl Island SE"},
    {0x033f, 0x0347, "Whirl Island B1F"},
    {0x0340, 0x0348, "Whirl Island B2F"},
    {0x0341, 0x0349, "Whirl Island Lugia Chamber"},
    {0x0342, 0x034a, "Silver Cave Room 1"},
    {0x0343, 0x034b, "Silver Cave Room 2"},
    {0x0344, 0x034c, "Silver Cave Room 3"},
    {0x0345, 0x034d, "Silver Cave Item Rooms"},
    {0x0346, 0x034e, "Dark Cave Violet Entrance"},
    {0x0347, 0x034f, "Dark Cave Blackthorn Entrance"},
    {0x0348, 0x0350, "Dragon's Den 1F"},
    {0x0349, 0x0351, "Dragon's Den B1F"},
    {0x0000, 0x0352, "Dragon Shrine"},
    {0x034a, 0x0353, "Tohjo Falls"},
    {0x034b, 0x0354, "Diglett's Cave"},
    {0x034c, 0x0355, "Mt. Moon"},
    {0x034d, 0x0356, "Underground Path"},
    {0x034e, 0x0357, "Rock Tunnel 1F"},
    {0x034f, 0x0358, "Rock Tunnel B1F"},
    {0x0350, 0x0359, "Safari Zone Fuchsia Gate Beta"},
    {0x0351, 0x035a, "Safari Zone Beta"},
    {0x0352, 0x035b, "Victory Road"},
    {0x0401, 0x0401, "Ecruteak Tin Tower Entrance"},
    {0x0000, 0x0402, "Wise Trio's Room"},
    {0x0403, 0x0403, "Ecruteak Pokecenter 1F"},
    {0x0404, 0x0404, "Ecruteak Lugia Speech House"},
    {0x0405, 0x0405, "Dance Theater"},
    {0x0406, 0x0406, "Ecruteak Mart"},
    {0x0407, 0x0407, "Ecruteak Gym"},
    {0x0408, 0x0408, "Ecruteak Itemfinder House"},
    {0x0409, 0x0409, "Ecruteak City"},
    {0x0501, 0x0501, "Blackthorn Gym 1F"},
    {0x0502, 0x0502, "Blackthorn Gym 2F"},
    {0x0503, 0x0503, "Blackthorn Dragon Speech House"},
    {0x0504, 0x0504, "Blackthorn Emy's House"},
    {0x0505, 0x0505, "Blackthorn Mart"},
    {0x0506, 0x0506, "Blackthorn Pokecenter 1F"},
    {0x0507, 0x0507, "Move Deleter's House"},
    {0x0508, 0x0508, "Route 45"},
    {0x0509, 0x0509, "Route 46"},
    {0x050a, 0x050a, "Blackthorn City"},
    {0x0601, 0x0601, "Cinnabar Pokecenter 1F"},
    {0x0602, 0x0602, "Cinnabar Pokecenter 2F Beta"},
    {0x0603, 0x0603, "Route 19 Fuchsia Gate"},
    {0x0604, 0x0604, "Seafoam Gym"},
    {0x0605, 0x0605, "Route 19"},
    {0x0606, 0x0606, "Route 20"},
    {0x0607, 0x0607, "Route 21"},
    {0x0608, 0x0608, "Cinnabar Island"},
    {0x0701, 0x0701, "Cerulean Gym Badge Speech House"},
    {0x0702, 0x0702, "Cerulean Police Station"},
    {0x0703, 0x0703, "Cerulean Trade Speech House"},
    {0x0704, 0x0704, "Cerulean Pokecenter 1F"},
    {0x0705, 0x0705, "Cerulean Pokecenter 2F Beta"},
    {0x0706, 0x0706, "Cerulean Gym"},
    {0x0707, 0x0707, "Cerulean Mart"},
    {0x0708, 0x0708, "Route 10 Pokecenter 1F"},
    {0x0709, 0x0709, "Route 10 Pokecenter 2F Beta"},
    {0x070a, 0x070a, "Power Plant"},
    {0x070b, 0x070b, "Bill's House"},
    {0x070c, 0x070c, "Route 4"},
    {0x070d, 0x070d, "Route 9"},
    {0x070e, 0x070e, "Route 10 North"},
    {0x070f, 0x070f, "Route 24"},
    {0x0710, 0x0710, "Route 25"},
    {0x0711, 0x0711, "Cerulean City"},
    {0x0801, 0x0801, "Azalea Pokecenter 1F"},
    {0x0802, 0x0802, "Charcoal Kiln"},
    {0x0803, 0x0803, "Azalea Mart"},
    {0x0804, 0x0804, "Kurt's House"},
    {0x0805, 0x0805, "Azalea Gym"},
    {0x0806, 0x0806, "Route 33"},
    {0x0807, 0x0807, "Azalea Town"},
    {0x0901, 0x0901, "Lake of Rage Hidden Power House"},
    {0x0902, 0x0902, "Lake of Rage Magikarp House"},
    {0x0903, 0x0903, "Route 43 Mahogany Gate"},
    {0x0904, 0x0904, "Route 43 Gate"},
    {0x0905, 0x0905, "Route 43"},
    {0x0906, 0x0906, "Lake of Rage"},
    {0x0a01, 0x0a01, "Route 32"},
    {0x0a02, 0x0a02, "Route 35"},
    {0x0a03, 0x0a03, "Route 36"},
    {0x0a04, 0x0a04, "Route 37"},
    {0x0a05, 0x0a05, "Violet City"},
    {0x0a06, 0x0a06, "Violet Mart"},
    {0x0a07, 0x0a07, "Violet Gym"},
    {0x0a08, 0x0a08, "Earl's Pokemon Academy"},
    {0x0a09, 0x0a09, "Violet Nickname Speech House"},
    {0x0a0a, 0x0a0a, "Violet Pokecenter 1F"},
    {0x0a0b, 0x0a0b, "Violet Kyle's House"},
    {0x0a0c, 0x0a0c, "Route 32 Ruins of Alph Gate"},
    {0x0a0d, 0x0a0d, "Route 32 Pokecenter 1F"},
    {0x0a0e, 0x0a0e, "Route 35 Goldenrod Gate"},
    {0x0a0f, 0x0a0f, "Route 35 National Park Gate"},
    {0x0a10, 0x0a10, "Route 36 Ruins of Alph Gate"},
    {0x0a11, 0x0a11, "Route 36 National Park Gate"},
    {0x0b01, 0x0b01, "Route 34"},
    {0x0b02, 0x0b02, "Goldenrod City"},
    {0x0b03, 0x0b03, "Goldenrod Gym"},
    {0x0b04, 0x0b04, "Goldenrod Bike Shop"},
    {0x0b05, 0x0b05, "Goldenrod Happiness Rater"},
    {0x0b06, 0x0b06, "Bill's Family House"},
    {0x0b07, 0x0b07, "Goldenrod Magnet Train Station"},
    {0x0b08, 0x0b08, "Goldenrod Flower Shop"},
    {0x0b0a, 0x0b09, "Goldenrod PP Speech House"},
    {0x0b0b, 0x0b0a, "Goldenrod Name Rater"},
    {0x0b0c, 0x0b0b, "Goldenrod Dept. Store 1F"},
    {0x0b0d, 0x0b0c, "Goldenrod Dept. Store 2F"},
    {0x0b0e, 0x0b0d, "Goldenrod Dept. Store 3F"},
    {0x0b0f, 0x0b0e, "Goldenrod Dept. Store 4F"},
    {0x0b10, 0x0b0f, "Goldenrod Dept. Store 5F"},
    {0x0b11, 0x0b10, "Goldenrod Dept. Store 6F"},
    {0x0b12, 0x0b11, "Goldenrod Dept. Store Elevator"},
    {0x0000, 0x0b12, "Goldenrod Dept. Store Roof"},
    {0x0b13, 0x0b13, "Goldenrod Game Corner"},
    {0x0b09, 0x0b14, "Goldenrod Pokecenter 1F"},
    {0x0000, 0x0b15, "Pokecom Center Admin Office Mobile"},
    {0x0b14, 0x0b16, "Ilex Forest Azalea Gate"},
    {0x0b15, 0x0b17, "Route 34 Ilex Forest Gate"},
    {0x0b16, 0x0b18, "Day Care"},
    {0x0c01, 0x0c01, "Route 6"},
    {0x0c02, 0x0c02, "Route 11"},
    {0x0c03, 0x0c03, "Vermilion City"},
    {0x0c04, 0x0c04, "Vermilion Fishing Speech House"},
    {0x0c05, 0x0c05, "Vermilion Pokecenter 1F"},
    {0x0c06, 0x0c06, "Vermilion Pokecenter 2F Beta"},
    {0x0c07, 0x0c07, "Pokemon Fan Club"},
    {0x0c08, 0x0c08, "Vermilion Magnet Train Speech House"},
    {0x0c09, 0x0c09, "Vermilion Mart"},
    {0x0c0a, 0x0c0a, "Vermilion Diglett's Cave Speech House"},
    {0x0c0b, 0x0c0b, "Vermilion Gym"},
    {0x0c0c, 0x0c0c, "Route 6 Saffron Gate"},
    {0x0c0d, 0x0c0d, "Route 6 Underground Path Entrance"},
    {0x0d01, 0x0d01, "Route 1"},
    {0x0d02, 0x0d02, "Pallet Town"},
    {0x0d03, 0x0d03, "Red's House 1F"},
    {0x0d04, 0x0d04, "Red's House 2F"},
    {0x0d05, 0x0d05, "Blue's House"},
    {0x0d06, 0x0d06, "Oak's Lab"},
    {0x0e01, 0x0e01, "Route 3"},
    {0x0e02, 0x0e02, "Pewter City"},
    {0x0e03, 0x0e03, "Pewter Nidoran Speech House"},
    {0x0e04, 0x0e04, "Pewter Gym"},
    {0x0e05, 0x0e05, "Pewter Mart"},
    {0x0e06, 0x0e06, "Pewter Pokecenter 1F"},
    {0x0e07, 0x0e07, "Pewter Pokecenter 2F Beta"},
    {0x0e08, 0x0e08, "Pewter Snooze Speech House"},
    {0x0f01, 0x0f01, "Olivine Port"},
    {0x0f02, 0x0f02, "Vermilion Port"},
    {0x0f03, 0x0f03, "Fast Ship 1F"},
    {0x0f04, 0x0f04, "Fast Ship Cabins NNW NNE NE"},
    {0x0f05, 0x0f05, "Fast Ship Cabins SW SSW NW"},
    {0x0f06, 0x0f06, "Fast Ship Cabins SE SSE Captain's Cabin"},
    {0x0f07, 0x0f07, "Fast Ship B1F"},
    {0x0f08, 0x0f08, "Olivine Port Passage"},
    {0x0f09, 0x0f09, "Vermilion Port Passage"},
    {0x0f0a, 0x0f0a, "Mt. Moon Square"},
    {0x0f0b, 0x0f0b, "Mt. Moon Gift Shop"},
    {0x0f0c, 0x0f0c, "Tin Tower Roof"},
    {0x1001, 0x1001, "Route 23"},
    {0x1002, 0x1002, "Indigo Plateau Pokecenter 1F"},
    {0x1003, 0x1003, "Will's Room"},
    {0x1004, 0x1004, "Koga's Room"},
    {0x1005, 0x1005, "Bruno's Room"},
    {0x1006, 0x1006, "Karen's Room"},
    {0x1007, 0x1007, "Lance's Room"},
    {0x1008, 0x1008, "Hall of Fame"},
    {0x1101, 0x1101, "Route 13"},
    {0x1102, 0x1102, "Route 14"},
    {0x1103, 0x1103, "Route 15"},
    {0x1104, 0x1104, "Route 18"},
    {0x1105, 0x1105, "Fuchsia City"},
    {0x1106, 0x1106, "Fuchsia Mart"},
    {0x1107, 0x1107, "Safari Zone Main Office"},
    {0x1108, 0x1108, "Fuchsia Gym"},
    {0x1109, 0x1109, "Bill's Older Sister's House"},
    {0x110a, 0x110a, "Fuchsia Pokecenter 1F"},
    {0x110b, 0x110b, "Fuchsia Pokecenter 2F Beta"},
    {0x110c, 0x110c, "Safari Zone Warden's Home"},
    {0x110d, 0x110d, "Route 15 Fuchsia Gate"},
    {0x1201, 0x1201, "Route 8"},
    {0x1202, 0x1202, "Route 12"},
    {0x1203, 0x1203, "Route 10 South"},
    {0x1204, 0x1204, "Lavender Town"},
    {0x1205, 0x1205, "Lavender Pokecenter 1F"},
    {0x1206, 0x1206, "Lavender Pokecenter 2F Beta"},
    {0x1207, 0x1207, "Mr. Fuji's House"},
    {0x1208, 0x1208, "Lavender Speech House"},
    {0x1209, 0x1209, "Lavender Name Rater"},
    {0x120a, 0x120a, "Lavender Mart"},
    {0x120b, 0x120b, "Soul House"},
    {0x120c, 0x120c, "Lavender Radio Tower 1F"},
    {0x120d, 0x120d, "Route 8 Saffron Gate"},
    {0x120e, 0x120e, "Route 12 Super Rod House"},
    {0x1301, 0x1301, "Route 28"},
    {0x1302, 0x1302, "Silver Cave Outside"},
    {0x1303, 0x1303, "Silver Cave Pokecenter 1F"},
    {0x1304, 0x1304, "Route 28 Steel Wing House"},
    {0x1401, 0x1401, "Pokecenter 2F"},
    {0x1402, 0x1402, "Trade Center"},
    {0x1403, 0x1403, "Colosseum"},
    {0x1404, 0x1404, "Time Capsule"},
    {0x0000, 0x1405, "Mobile Trade Room"},
    {0x0000, 0x1406, "Mobile Battle Room"},
    {0x1501, 0x1501, "Route 7"},
    {0x1502, 0x1502, "Route 16"},
    {0x1503, 0x1503, "Route 17"},
    {0x1504, 0x1504, "Celadon City"},
    {0x1505, 0x1505, "Celadon Dept. Store 1F"},
    {0x1506, 0x1506, "Celadon Dept. Store 2F"},
    {0x1507, 0x1507, "Celadon Dept. Store 3F"},
    {0x1508, 0x1508, "Celadon Dept. Store 4F"},
    {0x1509, 0x1509, "Celadon Dept. Store 5F"},
    {0x150a, 0x150a, "Celadon Dept. Store 6F"},
    {0x150b, 0x150b, "Celadon Dept. Store Elevator"},
    {0x150c, 0x150c, "Celadon Mansion 1F"},
    {0x150d, 0x150d, "Celadon Mansion 2F"},
    {0x150e, 0x150e, "Celadon Mansion 3F"},
    {0x150f, 0x150f, "Celadon Mansion Roof"},
    {0x1510, 0x1510, "Celadon Mansion Roof House"},
    {0x1511, 0x1511, "Celadon Pokecenter 1F"},
    {0x1512, 0x1512, "Celadon Pokecenter 2F Beta"},
    {0x1513, 0x1513, "Celadon Game Corner"},
    {0x1514, 0x1514, "Celadon Game Corner Prize Room"},
    {0x1515, 0x1515, "Celadon Gym"},
    {0x1516, 0x1516, "Celadon Cafe"},
    {0x1517, 0x1517, "Route 16 Fuchsia Speech House"},
    {0x1518, 0x1518, "Route 16 Gate"},
    {0x1519, 0x1519, "Route 7 Saffron Gate"},
    {0x151a, 0x151a, "Route 17 Route 18 Gate"},
    {0x1601, 0x1601, "Route 40"},
    {0x1602, 0x1602, "Route 41"},
    {0x1603, 0x1603, "Cianwood City"},
    {0x1604, 0x1604, "Mania's House"},
    {0x1605, 0x1605, "Cianwood Gym"},
    {0x1606, 0x1606, "Cianwood Pokecenter 1F"},
    {0x1607, 0x1607, "Cianwood Pharmacy"},
    {0x1608, 0x1608, "Cianwood Photo Studio"},
    {0x1609, 0x1609, "Cianwood Lugia Speech House"},
    {0x0000, 0x160a, "Poke Seer's House"},
    {0x0000, 0x160b, "Battle Tower 1F"},
    {0x0000, 0x160c, "Battle Tower Battle Room"},
    {0x0000, 0x160d, "Battle Tower Elevator"},
    {0x0000, 0x160e, "Battle Tower Hallway"},
    {0x0000, 0x160f, "Route 40 Battle Tower Gate"},
    {0x0000, 0x1610, "Battle Tower Outside"},
    {0x1701, 0x1701, "Route 2"},
    {0x1702, 0x1702, "Route 22"},
    {0x1703, 0x1703, "Viridian City"},
    {0x1704, 0x1704, "Viridian Gym"},
    {0x1705, 0x1705, "Viridian Nickname Speech House"},
    {0x1706, 0x1706, "Trainer House 1F"},
    {0x1707, 0x1707, "Trainer House B1F"},
    {0x1708, 0x1708, "Viridian Mart"},
    {0x1709, 0x1709, "Viridian Pokecenter 1F"},
    {0x170a, 0x170a, "Viridian Pokecenter 2F Beta"},
    {0x170b, 0x170b, "Route 2 Nugget House"},
    {0x170c, 0x170c, "Route 2 Gate"},
    {0x170d, 0x170d, "Victory Road Gate"},
    {0x1801, 0x1801, "Route 26"},
    {0x1802, 0x1802, "Route 27"},
    {0x1803, 0x1803, "Route 29"},
    {0x1804, 0x1804, "New Bark Town"},
    {0x1805, 0x1805, "Elm's Lab"},
    {0x1806, 0x1806, "Player's House 1F"},
    {0x1807, 0x1807, "Player's House 2F"},
    {0x1808, 0x1808, "Player's Neighbor's House"},
    {0x1809, 0x1809, "Elm's House"},
    {0x180a, 0x180a, "Route 26 Heal House"},
    {0x180b, 0x180b, "Day of Week Siblings' House"},
    {0x180c, 0x180c, "Route 27 Sandstorm House"},
    {0x180d, 0x180d, "Route 29 Route 46 Gate"},
    {0x1901, 0x1901, "Route 5"},
    {0x1902, 0x1902, "Saffron City"},
    {0x1903, 0x1903, "Fighting Dojo"},
    {0x1904, 0x1904, "Saffron Gym"},
    {0x1905, 0x1905, "Saffron Mart"},
    {0x1906, 0x1906, "Saffron Pokecenter 1F"},
    {0x1907, 0x1907, "Saffron Pokecenter 2F Beta"},
    {0x1908, 0x1908, "Mr. Psychic's House"},
    {0x1909, 0x1909, "Saffron Magnet Train Station"},
    {0x190a, 0x190a, "Silph Co. 1F"},
    {0x190b, 0x190b, "Copycat's House 1F"},
    {0x190c, 0x190c, "Copycat's House 2F"},
    {0x190d, 0x190d, "Route 5 Underground Path Entrance"},
    {0x190e, 0x190e, "Route 5 Saffron Gate"},
    {0x190f, 0x190f, "Route 5 Cleanse Tag House"},
    {0x1a01, 0x1a01, "Route 30"},
    {0x1a02, 0x1a02, "Route 31"},
    {0x1a03, 0x1a03, "Cherrygrove City"},
    {0x1a04, 0x1a04, "Cherrygrove Mart"},
    {0x1a05, 0x1a05, "Cherrygrove Pokecenter 1F"},
    {0x1a06, 0x1a06, "Cherrygrove Gym Speech House"},
    {0x1a07, 0x1a07, "Guide Gent's House"},
    {0x1a08, 0x1a08, "Cherrygrove Evolution Speech House"},
    {0x1a09, 0x1a09, "Route 30 Berry House"},
    {0x1a0a, 0x1a0a, "Mr. Pokemon's House"},
    {0x1a0b, 0x1a0b, "Route 31 Violet Gate"},
    {0x0402, 0x0000, "Ecruteak Tin Tower Back Entrance"},
};

//  How many maps each group has.
const uint8_t GROUPS_GOLD_SILVER[] = {14, 7, 82, 9, 10, 8, 17, 7, 6, 17, 22, 13, 6, 8, 12, 8, 13, 14, 4, 4, 26, 9, 13, 13, 15, 11};
const uint8_t GROUPS_CRYSTAL[] = {14, 7, 91, 9, 10, 8, 17, 7, 6, 17, 24, 13, 6, 8, 12, 8, 13, 14, 4, 6, 26, 16, 13, 13, 15, 11};

//  What each collision byte is: 0x00 land, 0x01 water, 0x0f a wall; 0x10 besides:
//  something happens when A is pressed in front of it.
const uint8_t PERMISSIONS[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f,
    0x00, 0x00, 0x1f, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x1f, 0x00, 0x00,
    0x01, 0x01, 0x11, 0x00, 0x11, 0x01, 0x01, 0x0f, 0x01, 0x01, 0x11, 0x00, 0x11, 0x01, 0x01, 0x0f,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x0f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x00, 0x00, 0x00, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x00, 0x00, 0x00,
    0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f,
};

//  By the number: the pocket of the bag it belongs in, and its name.
const ItemRow ITEMS[] = {
    {0, ""},
    {1, "MASTER BALL"},
    {1, "ULTRA BALL"},
    {0, "BRIGHTPOWDER"},
    {1, "GREAT BALL"},
    {1, "POKe BALL"},
    {0, ""},
    {2, "BICYCLE"},
    {0, "MOON STONE"},
    {0, "ANTIDOTE"},
    {0, "BURN HEAL"},
    {0, "ICE HEAL"},
    {0, "AWAKENING"},
    {0, "PARLYZ HEAL"},
    {0, "FULL RESTORE"},
    {0, "MAX POTION"},
    {0, "HYPER POTION"},
    {0, "SUPER POTION"},
    {0, "POTION"},
    {0, "ESCAPE ROPE"},
    {0, "REPEL"},
    {0, "MAX ELIXER"},
    {0, "FIRE STONE"},
    {0, "THUNDERSTONE"},
    {0, "WATER STONE"},
    {0, ""},
    {0, "HP UP"},
    {0, "PROTEIN"},
    {0, "IRON"},
    {0, "CARBOS"},
    {0, "LUCKY PUNCH"},
    {0, "CALCIUM"},
    {0, "RARE CANDY"},
    {0, "X ACCURACY"},
    {0, "LEAF STONE"},
    {0, "METAL POWDER"},
    {0, "NUGGET"},
    {0, "POKe DOLL"},
    {0, "FULL HEAL"},
    {0, "REVIVE"},
    {0, "MAX REVIVE"},
    {0, "GUARD SPEC."},
    {0, "SUPER REPEL"},
    {0, "MAX REPEL"},
    {0, "DIRE HIT"},
    {0, ""},
    {0, "FRESH WATER"},
    {0, "SODA POP"},
    {0, "LEMONADE"},
    {0, "X ATTACK"},
    {0, ""},
    {0, "X DEFEND"},
    {0, "X SPEED"},
    {0, "X SPECIAL"},
    {2, "COIN CASE"},
    {2, "ITEMFINDER"},
    {0, ""},
    {0, "EXP.SHARE"},
    {2, "OLD ROD"},
    {2, "GOOD ROD"},
    {0, "SILVER LEAF"},
    {2, "SUPER ROD"},
    {0, "PP UP"},
    {0, "ETHER"},
    {0, "MAX ETHER"},
    {0, "ELIXER"},
    {2, "RED SCALE"},
    {2, "SECRETPOTION"},
    {2, "S.S.TICKET"},
    {2, "MYSTERY EGG"},
    {2, "CLEAR BELL"},
    {2, "SILVER WING"},
    {0, "MOOMOO MILK"},
    {0, "QUICK CLAW"},
    {0, "PSNCUREBERRY"},
    {0, "GOLD LEAF"},
    {0, "SOFT SAND"},
    {0, "SHARP BEAK"},
    {0, "PRZCUREBERRY"},
    {0, "BURNT BERRY"},
    {0, "ICE BERRY"},
    {0, "POISON BARB"},
    {0, "KING'S ROCK"},
    {0, "BITTER BERRY"},
    {0, "MINT BERRY"},
    {0, "RED APRICORN"},
    {0, "TINYMUSHROOM"},
    {0, "BIG MUSHROOM"},
    {0, "SILVERPOWDER"},
    {0, "BLU APRICORN"},
    {0, ""},
    {0, "AMULET COIN"},
    {0, "YLW APRICORN"},
    {0, "GRN APRICORN"},
    {0, "CLEANSE TAG"},
    {0, "MYSTIC WATER"},
    {0, "TWISTEDSPOON"},
    {0, "WHT APRICORN"},
    {0, "BLACKBELT"},
    {0, "BLK APRICORN"},
    {0, ""},
    {0, "PNK APRICORN"},
    {0, "BLACKGLASSES"},
    {0, "SLOWPOKETAIL"},
    {0, "PINK BOW"},
    {0, "STICK"},
    {0, "SMOKE BALL"},
    {0, "NEVERMELTICE"},
    {0, "MAGNET"},
    {0, "MIRACLEBERRY"},
    {0, "PEARL"},
    {0, "BIG PEARL"},
    {0, "EVERSTONE"},
    {0, "SPELL TAG"},
    {0, "RAGECANDYBAR"},
    {2, "GS BALL"},
    {2, "BLUE CARD"},
    {0, "MIRACLE SEED"},
    {0, "THICK CLUB"},
    {0, "FOCUS BAND"},
    {0, ""},
    {0, "ENERGYPOWDER"},
    {0, "ENERGY ROOT"},
    {0, "HEAL POWDER"},
    {0, "REVIVAL HERB"},
    {0, "HARD STONE"},
    {0, "LUCKY EGG"},
    {2, "CARD KEY"},
    {2, "MACHINE PART"},
    {2, "EGG TICKET"},
    {2, "LOST ITEM"},
    {0, "STARDUST"},
    {0, "STAR PIECE"},
    {2, "BASEMENT KEY"},
    {2, "PASS"},
    {0, ""},
    {0, ""},
    {0, ""},
    {0, "CHARCOAL"},
    {0, "BERRY JUICE"},
    {0, "SCOPE LENS"},
    {0, ""},
    {0, ""},
    {0, "METAL COAT"},
    {0, "DRAGON FANG"},
    {0, ""},
    {0, "LEFTOVERS"},
    {0, ""},
    {0, ""},
    {0, ""},
    {0, "MYSTERYBERRY"},
    {0, "DRAGON SCALE"},
    {0, "BERSERK GENE"},
    {0, ""},
    {0, ""},
    {0, ""},
    {0, "SACRED ASH"},
    {1, "HEAVY BALL"},
    {0, "FLOWER MAIL"},
    {1, "LEVEL BALL"},
    {1, "LURE BALL"},
    {1, "FAST BALL"},
    {0, ""},
    {0, "LIGHT BALL"},
    {1, "FRIEND BALL"},
    {1, "MOON BALL"},
    {1, "LOVE BALL"},
    {0, "NORMAL BOX"},
    {0, "GORGEOUS BOX"},
    {0, "SUN STONE"},
    {0, "POLKADOT BOW"},
    {0, ""},
    {0, "UP-GRADE"},
    {0, "BERRY"},
    {0, "GOLD BERRY"},
    {2, "SQUIRTBOTTLE"},
    {0, ""},
    {1, "PARK BALL"},
    {2, "RAINBOW WING"},
    {0, ""},
    {0, "BRICK PIECE"},
    {0, "SURF MAIL"},
    {0, "LITEBLUEMAIL"},
    {0, "PORTRAITMAIL"},
    {0, "LOVELY MAIL"},
    {0, "EON MAIL"},
    {0, "MORPH MAIL"},
    {0, "BLUESKY MAIL"},
    {0, "MUSIC MAIL"},
    {0, "MIRAGE MAIL"},
    {0, ""},
    {3, "TM01"},
    {3, "TM02"},
    {3, "TM03"},
    {3, "TM04"},
    {0, ""},
    {3, "TM05"},
    {3, "TM06"},
    {3, "TM07"},
    {3, "TM08"},
    {3, "TM09"},
    {3, "TM10"},
    {3, "TM11"},
    {3, "TM12"},
    {3, "TM13"},
    {3, "TM14"},
    {3, "TM15"},
    {3, "TM16"},
    {3, "TM17"},
    {3, "TM18"},
    {3, "TM19"},
    {3, "TM20"},
    {3, "TM21"},
    {3, "TM22"},
    {3, "TM23"},
    {3, "TM24"},
    {3, "TM25"},
    {3, "TM26"},
    {3, "TM27"},
    {3, "TM28"},
    {0, ""},
    {3, "TM29"},
    {3, "TM30"},
    {3, "TM31"},
    {3, "TM32"},
    {3, "TM33"},
    {3, "TM34"},
    {3, "TM35"},
    {3, "TM36"},
    {3, "TM37"},
    {3, "TM38"},
    {3, "TM39"},
    {3, "TM40"},
    {3, "TM41"},
    {3, "TM42"},
    {3, "TM43"},
    {3, "TM44"},
    {3, "TM45"},
    {3, "TM46"},
    {3, "TM47"},
    {3, "TM48"},
    {3, "TM49"},
    {3, "TM50"},
    {3, "HM01"},
    {3, "HM02"},
    {3, "HM03"},
    {3, "HM04"},
    {3, "HM05"},
    {3, "HM06"},
    {3, "HM07"},
    {0, ""},
    {0, ""},
    {0, ""},
    {0, ""},
    {0, ""},
    {0, ""},
    {0, ""},
};

//  The moves of TM01 to TM50 and of HM01 to HM07.
const uint8_t MACHINE_MOVES[] = {
    223, 29, 174, 205, 46, 92, 192, 249, 244, 237,
    241, 230, 173, 59, 63, 196, 182, 240, 202, 203,
    218, 76, 231, 225, 87, 89, 216, 91, 94, 247,
    189, 104, 8, 207, 214, 188, 201, 126, 129, 111,
    9, 138, 197, 156, 213, 168, 211, 7, 210, 171,
    15, 19, 57, 70, 148, 250, 127,
};

const EventName EVENTS[] = {
    {"GOT_A_POKEMON_FROM_ELM", (uint16_t)Event::GOT_A_POKEMON_FROM_ELM},
    {"GOT_MYSTERY_EGG_FROM_MR_POKEMON", (uint16_t)Event::GOT_MYSTERY_EGG_FROM_MR_POKEMON},
    {"GAVE_MYSTERY_EGG_TO_ELM", (uint16_t)Event::GAVE_MYSTERY_EGG_TO_ELM},
    {"GOT_TOGEPI_EGG_FROM_ELMS_AIDE", (uint16_t)Event::GOT_TOGEPI_EGG_FROM_ELMS_AIDE},
    {"GOT_HM05_FLASH", (uint16_t)Event::GOT_HM05_FLASH},
    {"CLEARED_SLOWPOKE_WELL", (uint16_t)Event::CLEARED_SLOWPOKE_WELL},
    {"HERDED_FARFETCHD", (uint16_t)Event::HERDED_FARFETCHD},
    {"GOT_HM01_CUT", (uint16_t)Event::GOT_HM01_CUT},
    {"GOT_BICYCLE", (uint16_t)Event::GOT_BICYCLE},
    {"BEAT_WHITNEY", (uint16_t)Event::BEAT_WHITNEY},
    {"GOT_SQUIRTBOTTLE", (uint16_t)Event::GOT_SQUIRTBOTTLE},
    {"FOUGHT_SUDOWOODO", (uint16_t)Event::FOUGHT_SUDOWOODO},
    {"RELEASED_THE_BEASTS", (uint16_t)Event::RELEASED_THE_BEASTS},
    {"GOT_HM03_SURF", (uint16_t)Event::GOT_HM03_SURF},
    {"JASMINE_EXPLAINED_AMPHYS_SICKNESS", (uint16_t)Event::JASMINE_EXPLAINED_AMPHYS_SICKNESS},
    {"GOT_HM04_STRENGTH", (uint16_t)Event::GOT_HM04_STRENGTH},
    {"GOT_SECRETPOTION_FROM_PHARMACY", (uint16_t)Event::GOT_SECRETPOTION_FROM_PHARMACY},
    {"GOT_HM02_FLY", (uint16_t)Event::GOT_HM02_FLY},
    {"JASMINE_RETURNED_TO_GYM", (uint16_t)Event::JASMINE_RETURNED_TO_GYM},
    {"DECIDED_TO_HELP_LANCE", (uint16_t)Event::DECIDED_TO_HELP_LANCE},
    {"GOT_HM06_WHIRLPOOL", (uint16_t)Event::GOT_HM06_WHIRLPOOL},
    {"CLEARED_ROCKET_HIDEOUT", (uint16_t)Event::CLEARED_ROCKET_HIDEOUT},
    {"BEAT_ROCKET_EXECUTIVEM_3", (uint16_t)Event::BEAT_ROCKET_EXECUTIVEM_3},
    {"USED_BASEMENT_KEY", (uint16_t)Event::USED_BASEMENT_KEY},
    {"RECEIVED_CARD_KEY", (uint16_t)Event::RECEIVED_CARD_KEY},
    {"USED_THE_CARD_KEY_IN_THE_RADIO_TOWER", (uint16_t)Event::USED_THE_CARD_KEY_IN_THE_RADIO_TOWER},
    {"CLEARED_RADIO_TOWER", (uint16_t)Event::CLEARED_RADIO_TOWER},
    {"GOT_HM07_WATERFALL", (uint16_t)Event::GOT_HM07_WATERFALL},
    {"BEAT_CLAIR", (uint16_t)Event::BEAT_CLAIR},
    {"GOT_MASTER_BALL_FROM_ELM", (uint16_t)Event::GOT_MASTER_BALL_FROM_ELM},
    {"RIVAL_VICTORY_ROAD", (uint16_t)Event::RIVAL_VICTORY_ROAD},
    {"GOT_SS_TICKET_FROM_ELM", (uint16_t)Event::GOT_SS_TICKET_FROM_ELM},
    {"FAST_SHIP_FIRST_TIME", (uint16_t)Event::FAST_SHIP_FIRST_TIME},
    {"MET_MANAGER_AT_POWER_PLANT", (uint16_t)Event::MET_MANAGER_AT_POWER_PLANT},
    {"MET_ROCKET_GRUNT_AT_CERULEAN_GYM", (uint16_t)Event::MET_ROCKET_GRUNT_AT_CERULEAN_GYM},
    {"FOUND_MACHINE_PART_IN_CERULEAN_GYM", (uint16_t)Event::FOUND_MACHINE_PART_IN_CERULEAN_GYM},
    {"RETURNED_MACHINE_PART", (uint16_t)Event::RETURNED_MACHINE_PART},
    {"FOUGHT_SNORLAX", (uint16_t)Event::FOUGHT_SNORLAX},
    {"BLUE_IN_CINNABAR", (uint16_t)Event::BLUE_IN_CINNABAR},
    {"OPENED_MT_SILVER", (uint16_t)Event::OPENED_MT_SILVER},
    {"RED_IN_MT_SILVER", (uint16_t)Event::RED_IN_MT_SILVER},
};

//  By the number in the Pokedex, from 1: a Pokemon is female when its attack and
//  speed genes together are not above it (0xff: no gender, 0x00: always male).
const uint8_t GENDER_RATIOS[] = {
    0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f,
    0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0xfe, 0xfe, 0xfe, 0x00,
    0x00, 0x00, 0xbf, 0xbf, 0xbf, 0xbf, 0xbf, 0xbf, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f,
    0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x3f, 0x3f, 0x7f, 0x7f, 0x7f, 0x3f, 0x3f,
    0x3f, 0x3f, 0x3f, 0x3f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f,
    0xff, 0xff, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f,
    0x7f, 0x7f, 0x7f, 0xff, 0xff, 0x7f, 0x7f, 0x7f, 0x7f, 0x00, 0x00, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f,
    0xfe, 0x7f, 0xfe, 0x7f, 0x7f, 0x7f, 0x7f, 0xff, 0xff, 0x7f, 0x7f, 0xfe, 0x3f, 0x3f, 0x7f, 0x00,
    0x7f, 0x7f, 0x7f, 0xff, 0x1f, 0x1f, 0x1f, 0x1f, 0xff, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0xff,
    0xff, 0xff, 0x7f, 0x7f, 0x7f, 0xff, 0xff, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f,
    0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0xbf, 0xbf, 0x1f, 0x1f,
    0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f,
    0x7f, 0x7f, 0x7f, 0x1f, 0x1f, 0x7f, 0x7f, 0x7f, 0xff, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f,
    0xbf, 0xbf, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0xbf, 0x7f, 0x7f,
    0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0xff, 0x7f, 0x7f, 0x00, 0x00, 0xfe, 0x3f, 0x3f,
    0xfe, 0xfe, 0xff, 0xff, 0xff, 0x7f, 0x7f, 0x7f, 0xff, 0xff, 0xff,
};

//  By the number of the picture.
const char* const PERSON_NAMES[] = {
    "nobody", "a boy", "a boy on a bicycle", "a boy with a Game Boy", "the rival", "Professor Oak", "Red", "Blue",
    "Bill", "the elder", "Janine", "Kurt", "Mom", "Blaine", "Red's mother", "Daisy",
    "Professor Elm", "Will", "Falkner", "Whitney", "Bugsy", "Morty", "Chuck", "Jasmine",
    "Pryce", "Clair", "Brock", "Karen", "Bruno", "Misty", "Lance", "Lt. Surge",
    "Erika", "Koga", "Sabrina", "a man", "a woman", "a bug catcher", "a girl", "a boy",
    "a girl", "a woman", "a woman", "a man", "a man", "a man", "a woman", "an old man",
    "an old woman", "a swimmer", "a swimmer", "the sleeping Snorlax", "a surfing Pikachu", "a Team Rocket member", "a Team Rocket member", "the nurse",
    "a receptionist", "the clerk", "a fisher", "a fishing guru", "a scientist", "a kimono girl", "a sage", "a man",
    "a gentleman", "a black belt", "a receptionist", "an officer", "a trainer", "a Slowpoke", "the captain", "a Lapras",
    "the guide of the gym", "a sailor", "a biker", "a man", "a Pokemon", "a Pokemon", "a bird Pokemon", "a dragon Pokemon",
    "an Onix", "a game console", "the odd tree (Sudowoodo)", "somebody who surfs", "an item ball", "a Pokedex", "a paper", "a game console",
    "a receptionist", "a rock to smash", "a boulder", "a game console", "a game console", "a berry or Apricorn tree", "a golden trophy", "a silver trophy",
    "a girl", "a girl on a bicycle", "Kurt", "Suicune", "Entei", "Raikou", "a boy",
};
//  From 0x80 on: Pokemon that stand there.
const char* const POKEMON_NAMES[] = {
    "an Unown", "a Geodude", "a Growlithe", "a Weedle", "a Shellder", "an Oddish", "a Gengar", "a Zubat",
    "a Magikarp", "a Squirtle", "a Togepi", "a Butterfree", "a Diglett", "a Poliwag", "a Pikachu", "a Clefairy",
    "a Charmander", "a Jynx", "a Starmie", "a Bulbasaur", "a Jigglypuff", "a Grimer", "an Ekans", "a Paras",
    "a Tentacool", "a Tauros", "a Machop", "a Voltorb", "a Lapras", "a Rhydon", "Moltres", "a Snorlax",
    "a Gyarados", "Lugia", "Ho-Oh",
};
const char* const TRAINER_NAMES[] = {
    "a trainer", "Gym Leader Falkner", "Gym Leader Whitney", "Gym Leader Bugsy", "Gym Leader Morty", "Gym Leader Pryce", "Gym Leader Jasmine", "Gym Leader Chuck",
    "Gym Leader Clair", "the rival", "a Pokemon professor", "Will of the Elite Four", "a trainer", "Bruno of the Elite Four", "Karen of the Elite Four", "Koga of the Elite Four",
    "Champion Lance", "Gym Leader Brock", "Gym Leader Misty", "Gym Leader Lt. Surge", "Scientist", "Gym Leader Erika", "Youngster", "Schoolboy",
    "Bird Keeper", "Lass", "Gym Leader Janine", "Cooltrainer", "Cooltrainer", "Beauty", "Pokemaniac", "Team Rocket member",
    "Gentleman", "Skier", "Teacher", "Gym Leader Sabrina", "Bug Catcher", "Fisher", "Swimmer", "Swimmer",
    "Sailor", "Super Nerd", "the rival", "Guitarist", "Hiker", "Biker", "Gym Leader Blaine", "Burglar",
    "Firebreather", "Juggler", "Black Belt", "Team Rocket executive", "Psychic", "Picnicker", "Camper", "Team Rocket executive",
    "Sage", "Medium", "Boarder", "Pokefan", "Kimono Girl", "Twins", "Pokefan", "Red",
    "Gym Leader Blue", "Officer", "Team Rocket member", "Eusine",
};

const std::vector<StoryStep> STORY = {
    {
        "The first Pokemon",
        "Downstairs Mom gives the Pokegear and asks for the day of the week. Then go to Elm's Lab in New Bark Town, talk to Professor Elm, say YES and take one of the three balls on the table: Cyndaquil or Totodile make the first badges easier than Chikorita.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_A_POKEMON_FROM_ELM); },
    },
    {
        "The Mystery Egg",
        "West over Route 29 to Cherrygrove City (heal there), then north over Route 30 to Mr. Pokemon's House at its north end. Professor Oak is there too and gives the Pokedex.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_MYSTERY_EGG_FROM_MR_POKEMON); },
    },
    {
        "Back to Professor Elm",
        "Walk back to New Bark Town. The rival waits at the east end of Cherrygrove City (a battle; losing costs nothing). In Elm's Lab an officer asks for the rival's name: type any name. Then talk to Elm.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GAVE_MYSTERY_EGG_TO_ELM); },
    },
    {
        "The Zephyr Badge",
        "Now Poke Balls can be bought in the Cherrygrove Mart. North over Route 30 and Route 31 to Violet City. Falkner in the Violet Gym has Flying Pokemon of level 7 and 9: come with level 10 or more; Rock and Electric are strong, Grass is weak. The sage at the top of the Sprout Tower gives HM05 (Flash), which is needed only for dark caves.", nullptr,
        [](const StoryState& s){ return s.badge(0); },
    },
    {
        "The egg from the aide",
        "Professor Elm phones after the gym: his aide waits in the Violet Pokecenter 1F with an egg. It needs a free place in the team. Without it a man on Route 32 does not let you go on.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_TOGEPI_EGG_FROM_ELMS_AIDE); },
    },
    {
        "The Slowpoke Well",
        "South over Route 32, through Union Cave and Route 33 to Azalea Town. First talk to Kurt in Kurt's House: he runs off to the well. Then into the Slowpoke Well (east side of the town) and beat the Team Rocket members of the Slowpoke Well B1F.", nullptr,
        [](const StoryState& s){ return s.happened(Event::CLEARED_SLOWPOKE_WELL); },
    },
    {
        "The Hive Badge",
        "The Azalea Gym is open once the well is cleared. Bugsy has Bug Pokemon; his Scyther (level 16) grows stronger with each FURY CUTTER: beat it fast. Fire, Flying and Rock are strong.", nullptr,
        [](const StoryState& s){ return s.badge(1); },
    },
    {
        "The lost Farfetch'd",
        "The rival attacks at the west exit of Azalea Town: heal first. In Ilex Forest talk to the boy, then to the Farfetch'd: it runs off each time, to where it does not look; come from the side that drives it back, until it is with the boy again.", nullptr,
        [](const StoryState& s){ return s.happened(Event::HERDED_FARFETCHD) || s.happened(Event::GOT_HM01_CUT); },
    },
    {
        "HM01 (Cut)",
        "The man in Ilex Forest gives HM01 for the Farfetch'd. Teach it (item, on a Pokemon) and cut the small tree that blocks the path of the forest. Farther north in it a man gives TM02 (Headbutt).", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_HM01_CUT); },
    },
    {
        "Whitney beaten",
        "North through Ilex Forest and over Route 34 to Goldenrod City. Whitney's MILTANK (level 20: ROLLOUT, ATTRACT, STOMP) ends many a run: come with level 22 or more, with a Fighting Pokemon (on Goldenrod Dept. Store 5F somebody trades a Machop for a Drowzee), with SAND-ATTACK or another way to lower its accuracy, or with a female one, on which ATTRACT does nothing.",
        "North through Ilex Forest and over Route 34 to Goldenrod City. Whitney's MILTANK (level 20: ROLLOUT, ATTRACT, STOMP) ends many a run: come with level 22 or more, with a Fighting Pokemon (on Goldenrod Dept. Store 5F somebody trades a Machop for an Abra), with SAND-ATTACK or another way to lower its accuracy, or with a female one, on which ATTRACT does nothing.",
        [](const StoryState& s){ return s.happened(Event::BEAT_WHITNEY) || s.badge(2); },
    },
    {
        "The Plain Badge",
        "Whitney cries and gives no badge at first. Walk toward the way out of the Goldenrod Gym until a girl of the gym speaks to you, then talk to Whitney again.", nullptr,
        [](const StoryState& s){ return s.badge(2); },
    },
    {
        "The SquirtBottle",
        "With the Plain Badge the woman in the Goldenrod Flower Shop gives the SQUIRTBOTTLE. In Goldenrod City too: a free BICYCLE in the Goldenrod Bike Shop, and the radio card for the right answers in the Radio Tower 1F.",
        "First walk to the odd tree on Route 36 (north of Goldenrod City: Route 35, National Park) and talk to Floria beside it. Then to the Goldenrod Flower Shop: talk to Floria there and to the shop's owner, with the Plain Badge: SQUIRTBOTTLE. In Goldenrod City too: a free BICYCLE in the Goldenrod Bike Shop, and the radio card for the right answers in the Radio Tower 1F.",
        [](const StoryState& s){ return s.happened(Event::GOT_SQUIRTBOTTLE) || s.happened(Event::FOUGHT_SUDOWOODO); },
    },
    {
        "The odd tree on Route 36",
        "Talk to the tree that blocks the crossing on Route 36 and say YES to the SQUIRTBOTTLE. It is Sudowoodo, level 20, pure Rock: Water, Grass, Fighting. Catch it or beat it; who runs away finds it there again.", nullptr,
        [](const StoryState& s){ return s.happened(Event::FOUGHT_SUDOWOODO); },
    },
    {
        "The Burned Tower",
        "North over Route 37 to Ecruteak City. The Burned Tower stands in its northwest; the rival waits on Burned Tower 1F. Down through the holes to Burned Tower B1F and up to the three sleeping beasts: they wake and roam Johto from now on. (Not needed for the badge.)",
        "North over Route 37 to Ecruteak City. The Burned Tower stands in its northwest; the rival waits on Burned Tower 1F. Down through the holes to Burned Tower B1F and walk up to the three beasts. Only after that the Ecruteak Gym opens.",
        [](const StoryState& s){ return s.happened(Event::RELEASED_THE_BEASTS) || s.badge(3); },
    },
    {
        "HM03 (Surf)",
        "In the Dance Theater of Ecruteak City beat the five kimono girls (the five evolutions of Eevee, level 17) one after the other, then talk to the gentleman in front of the stage.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_HM03_SURF); },
    },
    {
        "The Fog Badge",
        "In the Ecruteak Gym a wrong step on the dark floor leads back to the entrance: walk_to knows the holes and goes around them. Morty has Ghost Pokemon (Gengar level 25): Normal and Fighting do nothing to them; Dark, Ghost, Psychic and Ground are strong. With this badge SURF works outside of battles.", nullptr,
        [](const StoryState& s){ return s.badge(3); },
    },
    {
        "Jasmine in the lighthouse",
        "West over Route 38 and Route 39 to Olivine City. The gym leader is not in her gym: climb the lighthouse to Olivine Lighthouse 6F (some floors are reached only by falling through a hole of the floor above) and talk to Jasmine. A sailor in the Olivine Cafe gives HM04 (Strength).", nullptr,
        [](const StoryState& s){ return s.happened(Event::JASMINE_EXPLAINED_AMPHYS_SICKNESS) || s.happened(Event::JASMINE_RETURNED_TO_GYM); },
    },
    {
        "The SecretPotion",
        "From Olivine City west to Route 40 and with SURF south over Route 41 to Cianwood City (keep out of the whirlpools). In the Cianwood Pharmacy talk to the man: he gives the SECRETPOTION once Jasmine has asked for it.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_SECRETPOTION_FROM_PHARMACY); },
    },
    {
        "The Storm Badge",
        "In the Cianwood Gym three boulders are in the way: with STRENGTH (HM04 from the Olivine Cafe, and the Plain Badge) push (5,7) to (5,6), (3,7) to (3,6), then (4,7) to (5,7). Chuck has Fighting Pokemon (Poliwrath level 30): Flying and Psychic are strong.", nullptr,
        [](const StoryState& s){ return s.badge(5); },
    },
    {
        "HM02 (Fly)",
        "Chuck's wife stands in front of the Cianwood Gym and gives HM02 after the badge. Teach it to a Flying Pokemon: it saves hours. It works outside only and goes to towns where you have been.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_HM02_FLY); },
    },
    {
        "The medicine for Ampharos",
        "Back to Olivine City and up to Olivine Lighthouse 6F: talk to Jasmine and say YES to giving the SECRETPOTION.", nullptr,
        [](const StoryState& s){ return s.happened(Event::JASMINE_RETURNED_TO_GYM); },
    },
    {
        "The Mineral Badge",
        "Now Jasmine is in the Olivine Gym. Magnemite and Steelix (level 35), Steel: Fire, Fighting and Ground; Water too against Steelix.", nullptr,
        [](const StoryState& s){ return s.badge(4); },
    },
    {
        "The red Gyarados",
        "From Ecruteak City east over Route 42 (SURF over its water) to Mahogany Town, then north over Route 43 to the Lake of Rage. Surf to the red Gyarados in the middle and talk to it (level 30): catch it or beat it. Then talk to Lance on the shore and say YES.", nullptr,
        [](const StoryState& s){ return s.happened(Event::DECIDED_TO_HELP_LANCE) || s.happened(Event::CLEARED_ROCKET_HIDEOUT); },
    },
    {
        "The Team Rocket base",
        "Lance opens the stairs in the Mahogany Mart 1F. The statues are cameras: walking past one calls Team Rocket members, a switch on Team Rocket Base B1F turns them off. On Team Rocket Base B3F beat the members who know the two passwords, open the boss's room, beat him, and hear the last password from the Murkrow. With it open the door on Team Rocket Base B2F, beat the executives with Lance, then beat the three Electrode of your side (talk to each) and talk to Lance: HM06 (Whirlpool).", nullptr,
        [](const StoryState& s){ return s.happened(Event::CLEARED_ROCKET_HIDEOUT); },
    },
    {
        "The Glacier Badge",
        "The man in front of the Mahogany Gym is gone. Its floor is ice: you slide until something stops you; walk_to counts with it. Pryce has Ice Pokemon (Piloswine level 31): Fire, Fighting, Rock, Steel.", nullptr,
        [](const StoryState& s){ return s.badge(6); },
    },
    {
        "The Basement Key",
        "With seven badges Professor Elm phones: Team Rocket holds the Radio Tower in Goldenrod City. Climb the stairs that are open to the Radio Tower 5F and beat the false director: BASEMENT KEY.", nullptr,
        [](const StoryState& s){ return s.happened(Event::BEAT_ROCKET_EXECUTIVEM_3) || s.happened(Event::RECEIVED_CARD_KEY); },
    },
    {
        "The Card Key",
        "Down into the Goldenrod Underground (stairs in the north or south of Goldenrod City), open the locked door in it with the BASEMENT KEY. Behind it switches move the shutters: turn on switch 3, then 2, then 1; the rival waits there. At the end, in the Goldenrod Underground Warehouse, talk to the real director: CARD KEY.", nullptr,
        [](const StoryState& s){ return s.happened(Event::RECEIVED_CARD_KEY); },
    },
    {
        "The Radio Tower freed",
        "On Radio Tower 3F use the CARD KEY at the slot beside the shutter (face it, press A), go on up on that side to the Radio Tower 5F and beat the last executives there.", nullptr,
        [](const StoryState& s){ return s.happened(Event::CLEARED_RADIO_TOWER); },
    },
    {
        "Clair beaten",
        "From Mahogany Town east over Route 44 and through the Ice Path to Blackthorn City. HM07 (Waterfall) lies on Ice Path 1F: take it. On Ice Path B1F push four boulders down the holes with STRENGTH, in this order: (8,9) to (5,12), (11,7) to (11,2), (7,8) to (4,7), (17,7) to (12,13); sliding floors: walk_to counts with them. In the Blackthorn Gym 2F push boulders into the holes so that they bridge the lava of 1F: (3,3) to (3,1), then (2,3) to (2,5); (6,1) to (9,1), then (8,2) to (8,3); (8,14) to (8,17), then (6,16) to (8,7). Clair has Dragons (Kingdra level 40): Ice and Dragon; against Kingdra only Dragon is strong.", nullptr,
        [](const StoryState& s){ return s.happened(Event::BEAT_CLAIR) || s.badge(7); },
    },
    {
        "The Rising Badge",
        "Clair keeps the badge back. The Dragon's Den lies north of her gym, over the pond (SURF). In Dragon's Den B1F surf past the whirlpool (WHIRLPOOL) and take the DRAGON FANG that lies there; then Clair comes with the badge.",
        "Clair keeps the badge back. The Dragon's Den lies north of her gym, over the pond (SURF). In Dragon's Den B1F surf past the whirlpool (WHIRLPOOL) into the Dragon Shrine and answer the elder: PAL, STRATEGY, TOUGH PERSON, LOVE, BOTH. Then Clair gives the badge.",
        [](const StoryState& s){ return s.badge(7); },
    },
    {
        "Through Victory Road",
        "Fetch the MASTER BALL from Professor Elm. Then from New Bark Town east with SURF over Route 27, through Tohjo Falls (WATERFALL) and north over Route 26 to the Victory Road Gate, which counts the eight badges. Buy FULL RESTOREs and REVIVEs first and have level 40 or more. The rival waits near the end of Victory Road.", nullptr,
        [](const StoryState& s){ return s.happened(Event::RIVAL_VICTORY_ROAD) || s.kanto(); },
    },
    {
        "The Elite Four and Lance",
        "In the Indigo Plateau Pokecenter 1F heal, buy items and save. Then five battles in a row, with no way back: Will (Psychic), Koga (Poison), Bruno (Fighting), Karen (Dark), Lance (Dragonite up to level 50: Ice). Heal with items between them.", nullptr,
        [](const StoryState& s){ return s.kanto(); },
    },
    {
        "The S.S. Ticket",
        "You wake up at home in New Bark Town. Talk to Professor Elm in Elm's Lab: S.S.TICKET for the ship to Kanto.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_SS_TICKET_FROM_ELM); },
    },
    {
        "By ship to Vermilion City",
        "In the Olivine Port (south of Olivine City) talk to the sailor at the ship: the first trip goes on any day, later ones from here on Monday and Friday. On board a grandfather has lost his granddaughter: the sailor on Fast Ship B1F lets you pass once you have beaten the lazy sailor in the cabins; the girl is in the captain's cabin. Afterwards sleep in the bed of your cabin until the ship arrives, and go off board.", nullptr,
        [](const StoryState& s){ return s.happened(Event::FAST_SHIP_FIRST_TIME) || s.badge(10); },
    },
    {
        "The Thunder Badge",
        "In the Vermilion Gym. Lt. Surge has Electric Pokemon (Electabuzz level 46): Ground is safe and strong. The rubbish bins do not matter this time.", nullptr,
        [](const StoryState& s){ return s.badge(10); },
    },
    {
        "The Marsh Badge",
        "North over Route 6 to Saffron City. The rooms of the Saffron Gym are joined by warp panels: walk_to finds the way to Sabrina. Psychic Pokemon (Alakazam level 48): Dark, Ghost, Bug.", nullptr,
        [](const StoryState& s){ return s.badge(13); },
    },
    {
        "The Rainbow Badge",
        "West over Route 7 to Celadon City; a tree to CUT stands in front of the Celadon Gym. Erika has Grass Pokemon (Bellossom and Victreebel level 46): Fire, Flying, Ice.", nullptr,
        [](const StoryState& s){ return s.badge(11); },
    },
    {
        "The Soul Badge",
        "West of Celadon City Route 16 and the Cycling Road (Route 17, needs the BICYCLE) and Route 18 lead to Fuchsia City. In the Fuchsia Gym several people look like Janine, the real one stands behind walls that nobody sees. Poison Pokemon (Venomoth level 39): Psychic, Ground, Fire.", nullptr,
        [](const StoryState& s){ return s.badge(12); },
    },
    {
        "The manager of the Power Plant",
        "Kanto's trains and radio have no power. East of Cerulean City over Route 9 to Route 10 North, SURF down to the Power Plant and talk to the manager: the machine part was stolen.", nullptr,
        [](const StoryState& s){ return s.happened(Event::MET_MANAGER_AT_POWER_PLANT) || s.happened(Event::RETURNED_MACHINE_PART); },
    },
    {
        "The thief in the Cerulean Gym",
        "Walk into the Cerulean Gym: a Team Rocket member runs into you and flees.", nullptr,
        [](const StoryState& s){ return s.happened(Event::MET_ROCKET_GRUNT_AT_CERULEAN_GYM) || s.happened(Event::RETURNED_MACHINE_PART); },
    },
    {
        "The Machine Part",
        "The thief stands on the bridge of Route 24, north of Cerulean City: beat him. The part lies hidden in the pool of the Cerulean Gym at (3, 8): go beside it, face it and press A. Bring it to the manager of the Power Plant.", nullptr,
        [](const StoryState& s){ return s.happened(Event::RETURNED_MACHINE_PART); },
    },
    {
        "The Cascade Badge",
        "Misty is out: walk over Route 24 and Route 25 to the cape at its east end, up to her. After that she is in the Cerulean Gym. Water Pokemon (Starmie level 47): Electric, Grass.", nullptr,
        [](const StoryState& s){ return s.badge(9); },
    },
    {
        "The EXPN Card",
        "East and south of Cerulean City (Route 9, Rock Tunnel) or east of Saffron City (Route 8) lies Lavender Town. In the Lavender Radio Tower 1F the director gives the EXPN CARD now that the power is back: the radio of the Pokegear can play the POKe FLUTE.", nullptr,
        [](const StoryState& s){ return (s.pokegear >> 3 & 1) != 0; },
    },
    {
        "Snorlax",
        "It sleeps in the east of Vermilion City, in front of Diglett's Cave. Stand beside it, open the Pokegear (field_move with move radio does it), tune the radio to the POKe FLUTE at 20.0, leave it playing, and talk to Snorlax: level 50, catch it or beat it.", nullptr,
        [](const StoryState& s){ return s.happened(Event::FOUGHT_SNORLAX); },
    },
    {
        "The Boulder Badge",
        "Through Diglett's Cave to Route 2 and north to Pewter City. Brock in the Pewter Gym has Rock Pokemon (Onix level 44): Water, Grass, Fighting.", nullptr,
        [](const StoryState& s){ return s.badge(8); },
    },
    {
        "The Volcano Badge",
        "SURF south from Pallet Town over Route 21 to Cinnabar Island and talk to Blue there (only then he goes to his gym in Viridian City). Then east over Route 20 to the Seafoam Gym in the rocks: Blaine has Fire Pokemon (Rapidash level 50): Water, Rock, Ground.", nullptr,
        [](const StoryState& s){ return s.badge(14); },
    },
    {
        "The Earth Badge",
        "Blue is in the Viridian Gym after you met him on Cinnabar Island. Six Pokemon of many types, level 54 to 58: a balanced team, all healed.", nullptr,
        [](const StoryState& s){ return s.badge(15); },
    },
    {
        "Mt. Silver opened",
        "With all sixteen badges talk to Professor Oak in Oak's Lab in Pallet Town.", nullptr,
        [](const StoryState& s){ return s.happened(Event::OPENED_MT_SILVER); },
    },
    {
        "Red",
        "Through the Victory Road Gate and west over Route 28 to Silver Cave Outside (a Pokemon Center is there; FLY goes there later). Inside, FLASH, SURF and WATERFALL help to get to Silver Cave Room 3, at whose top Red stands: Pikachu level 81, five others 73 to 77. Have level 65 or more and a bag full of FULL RESTOREs and REVIVEs, and save before you talk to him.", nullptr,
        [](const StoryState& s){ return s.happened(Event::OPENED_MT_SILVER) && s.happened(Event::RED_IN_MT_SILVER); },
    },
};

Addresses make_addresses(Edition edition){
    Addresses ret;
    for (const AddressRow& row : ADDRESSES){
        ret.*row.field = edition == Edition::CRYSTAL ? row.crystal : row.gold_silver;
    }
    return ret;
}

}


const Addresses& addresses(Edition edition){
    static const Addresses GOLD_SILVER = make_addresses(Edition::GOLD);
    static const Addresses CRYSTAL = make_addresses(Edition::CRYSTAL);
    return edition == Edition::CRYSTAL ? CRYSTAL : GOLD_SILVER;
}
std::vector<AddressName> address_names(Edition edition){
    std::vector<AddressName> ret;
    for (const AddressRow& row : ADDRESSES){
        ret.push_back({row.name, edition == Edition::CRYSTAL ? row.crystal : row.gold_silver});
    }
    return ret;
}
const CartridgePlaces& cartridge_places(Edition edition){
    return edition == Edition::CRYSTAL ? PLACES_CRYSTAL : PLACES_GOLD_SILVER;
}


int maps_in_group(Edition edition, int group){
    if (group < 1 || group > (int)std::size(GROUPS_CRYSTAL)){
        return 0;
    }
    return edition == Edition::CRYSTAL ? GROUPS_CRYSTAL[group - 1] : GROUPS_GOLD_SILVER[group - 1];
}
bool is_map(Edition edition, uint16_t map){
    const int number = map & 0xff;
    return number >= 1 && number <= maps_in_group(edition, map >> 8);
}
std::string map_name(Edition edition, uint16_t map){
    if (map != 0){
        for (const MapRow& row : MAP_NAMES){
            if ((edition == Edition::CRYSTAL ? row.crystal : row.gold_silver) == map){
                return row.name;
            }
        }
    }
    return "";
}
uint16_t map_by_name(Edition edition, const std::string& name){
    for (const MapRow& row : MAP_NAMES){
        if (name == row.name){
            return edition == Edition::CRYSTAL ? row.crystal : row.gold_silver;
        }
    }
    return 0;
}


const char* pocket_name(Pocket pocket){
    switch (pocket){
    case Pocket::ITEMS: return "items";
    case Pocket::BALLS: return "balls";
    case Pocket::KEY_ITEMS: return "key items";
    case Pocket::MACHINES: return "TMs and HMs";
    }
    return "";
}
//  (The table has a line for every number a byte can be.)
static_assert(std::size(ITEMS) >= 256);
Pocket pocket_of(uint8_t item){
    return (Pocket)ITEMS[item].pocket;
}
int machine_place(uint8_t item){
    if (item < Items::TM01 || item > Items::HM07 || item == 0xc3 || item == 0xdc){
        return -1;
    }
    //  Two numbers between them are no machines.
    return item - Items::TM01 - (item > 0xc3 ? 1 : 0) - (item > 0xdc ? 1 : 0);
}
uint8_t machine_item(int place){
    if (place < 0 || place >= MACHINES){
        return 0;
    }
    return (uint8_t)(Items::TM01 + place + (place >= 4 ? 1 : 0) + (place >= 28 ? 1 : 0));
}
int machine_move(uint8_t item){
    const int place = machine_place(item);
    return place < 0 ? 0 : MACHINE_MOVES[place];
}
std::string item_name_in_game(uint8_t item){
    return ITEMS[item].name;
}
std::string item_name(uint8_t item){
    std::string ret = item_name_in_game(item);
    const int move = machine_move(item);
    if (move != 0){
        ret += " (" + BattleBrain::move_by_number(BattleBrain::Generation::GOLD_SILVER_CRYSTAL, move).name + ")";
    }
    return ret;
}
bool is_ball(uint8_t item){
    return item != 0 && pocket_of(item) == Pocket::BALLS;
}


std::string person_name(uint8_t picture){
    if (picture < std::size(PERSON_NAMES)){
        return PERSON_NAMES[picture];
    }
    if (picture >= 0x80 && picture < 0x80 + std::size(POKEMON_NAMES)){
        return POKEMON_NAMES[picture - 0x80];
    }
    switch (picture){
    case 0xe0:
    case 0xe1: return "a Pokemon of the Day Care";
    case 0xf0: return "a game console";
    case 0xf1:
    case 0xf2:
    case 0xf3: return "a doll";
    case Pictures::WEIRD_TREE: return "the odd tree (Sudowoodo)";
    case 0xf5: return "the rival";
    case 0xf6: return "a Team Rocket member";
    case 0xf7:
    case 0xf8:
    case 0xf9:
    case 0xfa: return "somebody who looks like Janine";
    case 0xfb: return "the copycat";
    case 0xfc: return "somebody who looks like Janine";
    default: return "somebody";
    }
}
std::string trainer_name(uint8_t trainer_class){
    return trainer_class < std::size(TRAINER_NAMES) ? TRAINER_NAMES[trainer_class] : "a trainer";
}
std::string badge_name(int badge){
    static const char* const NAMES[] = {
        "Zephyr", "Hive", "Plain", "Fog", "Mineral", "Storm", "Glacier", "Rising",
        "Boulder", "Cascade", "Thunder", "Rainbow", "Soul", "Marsh", "Volcano", "Earth",
    };
    return badge >= 0 && badge < BADGES ? NAMES[badge] : "";
}

std::string short_form(const std::string& text){
    std::string ret;
    for (size_t c = 0; c < text.size(); c++){
        const unsigned char letter = (unsigned char)text[c];
        if (letter == 0xc3 && c + 1 < text.size() && (unsigned char)text[c + 1] == 0xa9){
            ret += 'e';     //  The one of "POKE", as the game writes it.
            c++;
        }else if (letter < 0x80 && std::isalnum(letter)){
            ret += (char)std::tolower(letter);
        }
    }
    return ret;
}


Permission permission(uint8_t collision){
    switch (PERMISSIONS[collision] & 0x0f){
    case 0: return Permission::LAND;
    case 1: return Permission::WATER;
    default: return Permission::WALL;
    }
}
bool is_ice(uint8_t collision){
    return collision == 0x23 || collision == 0x2b;
}
bool is_grass(uint8_t collision){
    return collision == 0x08 || collision == 0x14 || collision == 0x18 || collision == 0x28 ||
        (collision >= 0x48 && collision <= 0x4c);
}
bool is_cut_tree(uint8_t collision){
    return collision == 0x12 || collision == 0x1a;
}
bool is_headbutt_tree(uint8_t collision){
    return collision == 0x15 || collision == 0x1d;
}
bool is_whirlpool(uint8_t collision){
    return collision == 0x24 || collision == 0x2c;
}
bool is_waterfall(uint8_t collision){
    return collision == 0x33;
}
bool is_counter(uint8_t collision){
    return collision == 0x90 || collision == 0x98;
}
bool is_pit(uint8_t collision){
    return collision == 0x60 || collision == 0x68;
}
bool is_carpet(uint8_t collision, Step& step){
    switch (collision){
    case 0x70: step = Step::DOWN; return true;
    case 0x76: step = Step::LEFT; return true;
    case 0x78: step = Step::UP; return true;
    case 0x7e: step = Step::RIGHT; return true;
    default: return false;
    }
}
bool is_exit_by_itself(uint8_t collision){
    Step step;
    return is_pit(collision) || ((collision & 0xf0) == 0x70 && !is_carpet(collision, step));
}
bool is_ledge(uint8_t collision, Step step){
    switch (collision){
    case 0xa0: return step == Step::RIGHT;
    case 0xa1: return step == Step::LEFT;
    case 0xa2: return step == Step::UP;
    case 0xa3: return step == Step::DOWN;
    case 0xa4: return step == Step::RIGHT || step == Step::DOWN;
    case 0xa5: return step == Step::DOWN || step == Step::LEFT;
    case 0xa6: return step == Step::UP || step == Step::RIGHT;
    case 0xa7: return step == Step::UP || step == Step::LEFT;
    default: return false;
    }
}
bool has_side_wall(uint8_t collision, Step side){
    if ((collision & 0xf0) != 0xb0 && (collision & 0xf0) != 0xc0){
        return false;
    }
    switch (collision & 7){
    case 0: return side == Step::RIGHT;
    case 1: return side == Step::LEFT;
    case 2: return side == Step::UP;
    case 3: return side == Step::DOWN;
    case 4: return side == Step::DOWN || side == Step::RIGHT;
    case 5: return side == Step::DOWN || side == Step::LEFT;
    case 6: return side == Step::UP || side == Step::RIGHT;
    default: return side == Step::UP || side == Step::LEFT;
    }
}
bool carries(uint8_t collision, Step& step){
    static const Step STEPS[] = {Step::RIGHT, Step::LEFT, Step::UP, Step::DOWN};
    if ((collision & 0xf0) == 0x30){
        step = STEPS[collision & 3];
        return true;
    }
    //  The same on land.
    if (collision >= 0x41 && collision <= 0x44){
        step = STEPS[collision - 0x41];
        return true;
    }
    if (collision >= 0x50 && collision <= 0x53){
        step = STEPS[collision - 0x50];
        return true;
    }
    return false;
}


std::string thing_name(uint8_t collision){
    if (is_counter(collision)){
        return "a counter";
    }
    switch (collision){
    case 0x91: return "a bookshelf";
    case 0x93: return "a PC";
    case 0x94: return "a radio";
    case 0x95: return "a town map";
    case 0x96: return "a shelf of goods";
    case 0x97: return "a TV";
    case 0x9d: return "a window";
    case 0x9f: return "an incense burner";
    default: return "";
    }
}
uint8_t gender_ratio(int national_dex){
    return national_dex >= 1 && national_dex <= (int)std::size(GENDER_RATIOS) ? GENDER_RATIOS[national_dex - 1] : (uint8_t)0xff;
}


std::vector<EventName> event_names(){
    return std::vector<EventName>(std::begin(EVENTS), std::end(EVENTS));
}

const std::vector<StoryStep>& story(){
    return STORY;
}
size_t story_step(const StoryState& state){
    for (size_t step = 0; step < STORY.size(); step++){
        if (!STORY[step].done(state)){
            return step;
        }
    }
    return STORY.size();
}


}
}
}
}
