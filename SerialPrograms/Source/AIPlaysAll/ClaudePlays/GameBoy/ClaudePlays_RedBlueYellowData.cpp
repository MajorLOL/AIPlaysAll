/*  AIPlaysAll AI Plays: facts of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "../ClaudePlays_BattleBrain.h"
#include "ClaudePlays_RedBlueYellowData.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace RedBlueYellow{

namespace{

struct AddressRow{
    const char* name;
    uint16_t Addresses::* field;
    uint16_t red_blue;
    uint16_t yellow;
};
struct LedgeRow{
    Step step;
    uint8_t standing;
    uint8_t ahead;
};
struct TilePairRow{
    uint8_t tileset;
    uint8_t first;
    uint8_t second;
};
struct CarpetRow{
    Step step;
    std::vector<uint8_t> tiles;
};
struct SpinnerRow{
    uint8_t map;
    uint8_t x;
    uint8_t y;
    uint8_t end_x;
    uint8_t end_y;
};
struct EventRow{
    Event event;
    const char* name;
    uint16_t red_blue;
    uint16_t yellow;
};

const AddressRow ADDRESSES[] = {
    {"wSpriteStateData1", &Addresses::wSpriteStateData1, 0xc100, 0xc100},
    {"wSpriteStateData2", &Addresses::wSpriteStateData2, 0xc200, 0xc200},
    {"wTileMap", &Addresses::wTileMap, 0xc3a0, 0xc3a0},
    {"wOverworldMap", &Addresses::wOverworldMap, 0xc6e8, 0xc6e8},
    {"wTopMenuItemY", &Addresses::wTopMenuItemY, 0xcc24, 0xcc24},
    {"wTopMenuItemX", &Addresses::wTopMenuItemX, 0xcc25, 0xcc25},
    {"wCurrentMenuItem", &Addresses::wCurrentMenuItem, 0xcc26, 0xcc26},
    {"wMaxMenuItem", &Addresses::wMaxMenuItem, 0xcc28, 0xcc28},
    {"wMenuWatchedKeys", &Addresses::wMenuWatchedKeys, 0xcc29, 0xcc29},
    {"wListScrollOffset", &Addresses::wListScrollOffset, 0xcc36, 0xcc36},
    {"wListMenuID", &Addresses::wListMenuID, 0xcf94, 0xcf93},
    {"wListCount", &Addresses::wListCount, 0xd12a, 0xd129},
    {"wListPointer", &Addresses::wListPointer, 0xcf8b, 0xcf8a},
    {"wPlayerMonNumber", &Addresses::wPlayerMonNumber, 0xcc2f, 0xcc2f},
    {"wMenuItemToSwap", &Addresses::wMenuItemToSwap, 0xcc35, 0xcc35},
    {"wPartyMenuTypeOrMessageID", &Addresses::wPartyMenuTypeOrMessageID, 0xd07d, 0xd07c},
    {"wItemQuantity", &Addresses::wItemQuantity, 0xcf96, 0xcf95},
    {"wMaxItemQuantity", &Addresses::wMaxItemQuantity, 0xcf97, 0xcf96},
    {"wItemList", &Addresses::wItemList, 0xcf7b, 0xcf7a},
    {"wNamingScreenType", &Addresses::wNamingScreenType, 0xd07d, 0xd07c},
    {"wNamingScreenNameLength", &Addresses::wNamingScreenNameLength, 0xcee9, 0xcee9},
    {"wAlphabetCase", &Addresses::wAlphabetCase, 0xceeb, 0xceeb},
    {"wWalkCounter", &Addresses::wWalkCounter, 0xcfc5, 0xcfc4},
    {"wJoyIgnore", &Addresses::wJoyIgnore, 0xcd6b, 0xcd6b},
    {"wSimulatedJoypadStatesIndex", &Addresses::wSimulatedJoypadStatesIndex, 0xcd38, 0xcd38},
    {"wNPCMovementScriptPointerTableNum", &Addresses::wNPCMovementScriptPointerTableNum, 0xcc57, 0xcc57},
    {"wMiscFlags", &Addresses::wMiscFlags, 0xcd60, 0xcd60},
    {"wCurMap", &Addresses::wCurMap, 0xd35e, 0xd35d},
    {"wYCoord", &Addresses::wYCoord, 0xd361, 0xd360},
    {"wXCoord", &Addresses::wXCoord, 0xd362, 0xd361},
    {"wLastMap", &Addresses::wLastMap, 0xd365, 0xd364},
    {"wCurMapTileset", &Addresses::wCurMapTileset, 0xd367, 0xd366},
    {"wCurMapHeight", &Addresses::wCurMapHeight, 0xd368, 0xd367},
    {"wCurMapWidth", &Addresses::wCurMapWidth, 0xd369, 0xd368},
    {"wCurMapConnections", &Addresses::wCurMapConnections, 0xd370, 0xd36f},
    {"wNorthConnectedMap", &Addresses::wNorthConnectedMap, 0xd371, 0xd370},
    {"wSouthConnectedMap", &Addresses::wSouthConnectedMap, 0xd37c, 0xd37b},
    {"wWestConnectedMap", &Addresses::wWestConnectedMap, 0xd387, 0xd386},
    {"wEastConnectedMap", &Addresses::wEastConnectedMap, 0xd392, 0xd391},
    {"wNumberOfWarps", &Addresses::wNumberOfWarps, 0xd3ae, 0xd3ad},
    {"wWarpEntries", &Addresses::wWarpEntries, 0xd3af, 0xd3ae},
    {"wNumSigns", &Addresses::wNumSigns, 0xd4b0, 0xd4af},
    {"wSignCoords", &Addresses::wSignCoords, 0xd4b1, 0xd4b0},
    {"wSignTextIDs", &Addresses::wSignTextIDs, 0xd4d1, 0xd4d0},
    {"wNumSprites", &Addresses::wNumSprites, 0xd4e1, 0xd4e0},
    {"wMapSpriteData", &Addresses::wMapSpriteData, 0xd4e4, 0xd4e3},
    {"wMapSpriteExtraData", &Addresses::wMapSpriteExtraData, 0xd504, 0xd503},
    {"wTilesetBank", &Addresses::wTilesetBank, 0xd52b, 0xd52a},
    {"wTilesetBlocksPtr", &Addresses::wTilesetBlocksPtr, 0xd52c, 0xd52b},
    {"wGrassTile", &Addresses::wGrassTile, 0xd535, 0xd534},
    {"wTilesetTalkingOverTiles", &Addresses::wTilesetTalkingOverTiles, 0xd532, 0xd531},
    {"wToggleableObjectList", &Addresses::wToggleableObjectList, 0xd5ce, 0xd5cd},
    {"wToggleableObjectFlags", &Addresses::wToggleableObjectFlags, 0xd5a6, 0xd5a5},
    {"wPartyCount", &Addresses::wPartyCount, 0xd163, 0xd162},
    {"wPartySpecies", &Addresses::wPartySpecies, 0xd164, 0xd163},
    {"wPartyMons", &Addresses::wPartyMons, 0xd16b, 0xd16a},
    {"wPartyMonNicks", &Addresses::wPartyMonNicks, 0xd2b5, 0xd2b4},
    {"wNumBagItems", &Addresses::wNumBagItems, 0xd31d, 0xd31c},
    {"wBagItems", &Addresses::wBagItems, 0xd31e, 0xd31d},
    {"wNumBoxItems", &Addresses::wNumBoxItems, 0xd53a, 0xd539},
    {"wBoxItems", &Addresses::wBoxItems, 0xd53b, 0xd53a},
    {"wPlayerMoney", &Addresses::wPlayerMoney, 0xd347, 0xd346},
    {"wPlayerCoins", &Addresses::wPlayerCoins, 0xd5a4, 0xd5a3},
    {"wPlayerName", &Addresses::wPlayerName, 0xd158, 0xd157},
    {"wRivalName", &Addresses::wRivalName, 0xd34a, 0xd349},
    {"wOptions", &Addresses::wOptions, 0xd355, 0xd354},
    {"wObtainedBadges", &Addresses::wObtainedBadges, 0xd356, 0xd355},
    {"wPokedexOwned", &Addresses::wPokedexOwned, 0xd2f7, 0xd2f6},
    {"wPokedexSeen", &Addresses::wPokedexSeen, 0xd30a, 0xd309},
    {"wCurrentBoxNum", &Addresses::wCurrentBoxNum, 0xd5a0, 0xd59f},
    {"wBoxCount", &Addresses::wBoxCount, 0xda80, 0xda7f},
    {"wBoxSpecies", &Addresses::wBoxSpecies, 0xda81, 0xda80},
    {"wBoxMons", &Addresses::wBoxMons, 0xda96, 0xda95},
    {"wBoxMonNicks", &Addresses::wBoxMonNicks, 0xde06, 0xde05},
    {"wEventFlags", &Addresses::wEventFlags, 0xd747, 0xd746},
    {"wPlayTimeHours", &Addresses::wPlayTimeHours, 0xda41, 0xda40},
    {"wNumHoFTeams", &Addresses::wNumHoFTeams, 0xd5a2, 0xd5a1},
    {"wStatusFlags1", &Addresses::wStatusFlags1, 0xd728, 0xd727},
    {"wStatusFlags3", &Addresses::wStatusFlags3, 0xd72d, 0xd72c},
    {"wStatusFlags4", &Addresses::wStatusFlags4, 0xd72e, 0xd72d},
    {"wStatusFlags5", &Addresses::wStatusFlags5, 0xd730, 0xd72f},
    {"wStatusFlags6", &Addresses::wStatusFlags6, 0xd732, 0xd731},
    {"wMovementFlags", &Addresses::wMovementFlags, 0xd736, 0xd735},
    {"wWalkBikeSurfState", &Addresses::wWalkBikeSurfState, 0xd700, 0xd6ff},
    {"wTownVisitedFlag", &Addresses::wTownVisitedFlag, 0xd70b, 0xd70a},
    {"wSafariSteps", &Addresses::wSafariSteps, 0xd70d, 0xd70c},
    {"wNumSafariBalls", &Addresses::wNumSafariBalls, 0xda47, 0xda46},
    {"wMapPalOffset", &Addresses::wMapPalOffset, 0xd35d, 0xd35c},
    {"wRepelRemainingSteps", &Addresses::wRepelRemainingSteps, 0xd0db, 0xd0da},
    {"wIsInBattle", &Addresses::wIsInBattle, 0xd057, 0xd056},
    {"wBattleType", &Addresses::wBattleType, 0xd05a, 0xd059},
    {"wBattleMon", &Addresses::wBattleMon, 0xd014, 0xd013},
    {"wBattleMonNick", &Addresses::wBattleMonNick, 0xd009, 0xd008},
    {"wEnemyMon", &Addresses::wEnemyMon, 0xcfe5, 0xcfe4},
    {"wEnemyMonNick", &Addresses::wEnemyMonNick, 0xcfda, 0xcfd9},
    {"wTrainerClass", &Addresses::wTrainerClass, 0xd031, 0xd030},
    {"wEnemyPartyCount", &Addresses::wEnemyPartyCount, 0xd89c, 0xd89b},
    {"wEnemyMonPartyPos", &Addresses::wEnemyMonPartyPos, 0xcfe8, 0xcfe7},
    {"wEnemyMons", &Addresses::wEnemyMons, 0xd8a4, 0xd8a3},
    {"wPlayerMonStatMods", &Addresses::wPlayerMonStatMods, 0xcd1a, 0xcd1a},
    {"wEnemyMonStatMods", &Addresses::wEnemyMonStatMods, 0xcd2e, 0xcd2e},
    {"wPlayerBattleStatus1", &Addresses::wPlayerBattleStatus1, 0xd062, 0xd061},
    {"wEnemyBattleStatus1", &Addresses::wEnemyBattleStatus1, 0xd067, 0xd066},
    {"wPlayerDisabledMove", &Addresses::wPlayerDisabledMove, 0xd06d, 0xd06c},
    {"wBattleResult", &Addresses::wBattleResult, 0xcf0b, 0xcf0b},
    {"wPikachuHappiness", &Addresses::wPikachuHappiness, 0x0000, 0xd46f},
    {"wFirstLockTrashCanIndex", &Addresses::wFirstLockTrashCanIndex, 0xd743, 0xd742},
    {"wSecondLockTrashCanIndex", &Addresses::wSecondLockTrashCanIndex, 0xd744, 0xd743},
    {"hUILayoutFlags", &Addresses::hUILayoutFlags, 0xfff6, 0xfffa},
    {"hWY", &Addresses::hWY, 0xffb0, 0xffb0},
};
const char* const MAP_NAMES[] = {
    "Pallet Town",                                 //  0x00
    "Viridian City",                               //  0x01
    "Pewter City",                                 //  0x02
    "Cerulean City",                               //  0x03
    "Lavender Town",                               //  0x04
    "Vermilion City",                              //  0x05
    "Celadon City",                                //  0x06
    "Fuchsia City",                                //  0x07
    "Cinnabar Island",                             //  0x08
    "Indigo Plateau",                              //  0x09
    "Saffron City",                                //  0x0a
    "",                                            //  0x0b
    "Route 1",                                     //  0x0c
    "Route 2",                                     //  0x0d
    "Route 3",                                     //  0x0e
    "Route 4",                                     //  0x0f
    "Route 5",                                     //  0x10
    "Route 6",                                     //  0x11
    "Route 7",                                     //  0x12
    "Route 8",                                     //  0x13
    "Route 9",                                     //  0x14
    "Route 10",                                    //  0x15
    "Route 11",                                    //  0x16
    "Route 12",                                    //  0x17
    "Route 13",                                    //  0x18
    "Route 14",                                    //  0x19
    "Route 15",                                    //  0x1a
    "Route 16",                                    //  0x1b
    "Route 17",                                    //  0x1c
    "Route 18",                                    //  0x1d
    "Route 19",                                    //  0x1e
    "Route 20",                                    //  0x1f
    "Route 21",                                    //  0x20
    "Route 22",                                    //  0x21
    "Route 23",                                    //  0x22
    "Route 24",                                    //  0x23
    "Route 25",                                    //  0x24
    "Red's House 1F",                              //  0x25
    "Red's House 2F",                              //  0x26
    "Blue's House",                                //  0x27
    "Oak's Lab",                                   //  0x28
    "Viridian Pokemon Center",                     //  0x29
    "Viridian Mart",                               //  0x2a
    "Viridian School House",                       //  0x2b
    "Viridian Nickname House",                     //  0x2c
    "Viridian Gym",                                //  0x2d
    "Diglett's Cave entrance (Route 2)",           //  0x2e
    "Viridian Forest North Gate",                  //  0x2f
    "Route 2 Trade House",                         //  0x30
    "Route 2 Gate",                                //  0x31
    "Viridian Forest South Gate",                  //  0x32
    "Viridian Forest",                             //  0x33
    "Museum 1F",                                   //  0x34
    "Museum 2F",                                   //  0x35
    "Pewter Gym",                                  //  0x36
    "Pewter Nidoran House",                        //  0x37
    "Pewter Mart",                                 //  0x38
    "Pewter Speech House",                         //  0x39
    "Pewter Pokemon Center",                       //  0x3a
    "Mt. Moon 1F",                                 //  0x3b
    "Mt. Moon B1F",                                //  0x3c
    "Mt. Moon B2F",                                //  0x3d
    "Cerulean Trashed House",                      //  0x3e
    "Cerulean Trade House",                        //  0x3f
    "Cerulean Pokemon Center",                     //  0x40
    "Cerulean Gym",                                //  0x41
    "Bike Shop",                                   //  0x42
    "Cerulean Mart",                               //  0x43
    "Mt. Moon Pokemon Center",                     //  0x44
    "Cerulean Trashed House",                      //  0x45
    "Route 5 Gate",                                //  0x46
    "Underground Path entrance (Route 5)",         //  0x47
    "Day Care",                                    //  0x48
    "Route 6 Gate",                                //  0x49
    "Underground Path entrance (Route 6)",         //  0x4a
    "Underground Path Route 6",                    //  0x4b
    "Route 7 Gate",                                //  0x4c
    "Underground Path entrance (Route 7)",         //  0x4d
    "Underground Path Route 7",                    //  0x4e
    "Route 8 Gate",                                //  0x4f
    "Underground Path entrance (Route 8)",         //  0x50
    "Rock Tunnel Pokemon Center",                  //  0x51
    "Rock Tunnel 1F",                              //  0x52
    "Power Plant",                                 //  0x53
    "Route 11 Gate 1F",                            //  0x54
    "Diglett's Cave entrance (Route 11)",          //  0x55
    "Route 11 Gate 2F",                            //  0x56
    "Route 12 Gate 1F",                            //  0x57
    "Bill's House",                                //  0x58
    "Vermilion Pokemon Center",                    //  0x59
    "Pokemon Fan Club",                            //  0x5a
    "Vermilion Mart",                              //  0x5b
    "Vermilion Gym",                               //  0x5c
    "Vermilion Pidgey House",                      //  0x5d
    "Vermilion Dock",                              //  0x5e
    "S.S. Anne 1F",                                //  0x5f
    "S.S. Anne 2F",                                //  0x60
    "S.S. Anne 3F",                                //  0x61
    "S.S. Anne B1F",                               //  0x62
    "S.S. Anne Bow",                               //  0x63
    "S.S. Anne Kitchen",                           //  0x64
    "S.S. Anne Captain's Room",                    //  0x65
    "S.S. Anne 1F Rooms",                          //  0x66
    "S.S. Anne 2F Rooms",                          //  0x67
    "S.S. Anne B1F Rooms",                         //  0x68
    "",                                            //  0x69
    "",                                            //  0x6a
    "",                                            //  0x6b
    "Victory Road 1F",                             //  0x6c
    "",                                            //  0x6d
    "",                                            //  0x6e
    "",                                            //  0x6f
    "",                                            //  0x70
    "Lance's Room",                                //  0x71
    "",                                            //  0x72
    "",                                            //  0x73
    "",                                            //  0x74
    "",                                            //  0x75
    "Hall Of Fame",                                //  0x76
    "Underground Path (Route 5 to 6)",             //  0x77
    "Champion's Room",                             //  0x78
    "Underground Path (Route 7 to 8)",             //  0x79
    "Celadon Mart 1F",                             //  0x7a
    "Celadon Mart 2F",                             //  0x7b
    "Celadon Mart 3F",                             //  0x7c
    "Celadon Mart 4F",                             //  0x7d
    "Celadon Mart Roof",                           //  0x7e
    "Celadon Mart Elevator",                       //  0x7f
    "Celadon Mansion 1F",                          //  0x80
    "Celadon Mansion 2F",                          //  0x81
    "Celadon Mansion 3F",                          //  0x82
    "Celadon Mansion Roof",                        //  0x83
    "Celadon Mansion Roof House",                  //  0x84
    "Celadon Pokemon Center",                      //  0x85
    "Celadon Gym",                                 //  0x86
    "Celadon Game Corner",                         //  0x87
    "Celadon Mart 5F",                             //  0x88
    "Game Corner Prize Room",                      //  0x89
    "Celadon Diner",                               //  0x8a
    "Celadon Chief House",                         //  0x8b
    "Celadon Hotel",                               //  0x8c
    "Lavender Pokemon Center",                     //  0x8d
    "Pokemon Tower 1F",                            //  0x8e
    "Pokemon Tower 2F",                            //  0x8f
    "Pokemon Tower 3F",                            //  0x90
    "Pokemon Tower 4F",                            //  0x91
    "Pokemon Tower 5F",                            //  0x92
    "Pokemon Tower 6F",                            //  0x93
    "Pokemon Tower 7F",                            //  0x94
    "Mr. Fuji's House",                            //  0x95
    "Lavender Mart",                               //  0x96
    "Lavender Cubone House",                       //  0x97
    "Fuchsia Mart",                                //  0x98
    "Bill's Grandpa's House",                      //  0x99
    "Fuchsia Pokemon Center",                      //  0x9a
    "Warden's House",                              //  0x9b
    "Safari Zone Gate",                            //  0x9c
    "Fuchsia Gym",                                 //  0x9d
    "Fuchsia Meeting Room",                        //  0x9e
    "Seafoam Islands B1F",                         //  0x9f
    "Seafoam Islands B2F",                         //  0xa0
    "Seafoam Islands B3F",                         //  0xa1
    "Seafoam Islands B4F",                         //  0xa2
    "Vermilion Old Rod House",                     //  0xa3
    "Fuchsia Good Rod House",                      //  0xa4
    "Pokemon Mansion 1F",                          //  0xa5
    "Cinnabar Gym",                                //  0xa6
    "Cinnabar Lab",                                //  0xa7
    "Cinnabar Lab Trade Room",                     //  0xa8
    "Cinnabar Lab Metronome Room",                 //  0xa9
    "Cinnabar Lab Fossil Room",                    //  0xaa
    "Cinnabar Pokemon Center",                     //  0xab
    "Cinnabar Mart",                               //  0xac
    "Cinnabar Mart",                               //  0xad
    "Indigo Plateau Lobby (Pokemon Center)",       //  0xae
    "Copycat's House 1F",                          //  0xaf
    "Copycat's House 2F",                          //  0xb0
    "Fighting Dojo",                               //  0xb1
    "Saffron Gym",                                 //  0xb2
    "Saffron Pidgey House",                        //  0xb3
    "Saffron Mart",                                //  0xb4
    "Silph Co 1F",                                 //  0xb5
    "Saffron Pokemon Center",                      //  0xb6
    "Mr. Psychic's House",                         //  0xb7
    "Route 15 Gate 1F",                            //  0xb8
    "Route 15 Gate 2F",                            //  0xb9
    "Route 16 Gate 1F",                            //  0xba
    "Route 16 Gate 2F",                            //  0xbb
    "Route 16 House (HM02 Fly)",                   //  0xbc
    "Route 12 Super Rod House",                    //  0xbd
    "Route 18 Gate 1F",                            //  0xbe
    "Route 18 Gate 2F",                            //  0xbf
    "Seafoam Islands 1F",                          //  0xc0
    "Route 22 Gate",                               //  0xc1
    "Victory Road 2F",                             //  0xc2
    "Route 12 Gate 2F",                            //  0xc3
    "Vermilion Trade House",                       //  0xc4
    "Diglett's Cave",                              //  0xc5
    "Victory Road 3F",                             //  0xc6
    "Rocket Hideout B1F",                          //  0xc7
    "Rocket Hideout B2F",                          //  0xc8
    "Rocket Hideout B3F",                          //  0xc9
    "Rocket Hideout B4F",                          //  0xca
    "Rocket Hideout Elevator",                     //  0xcb
    "",                                            //  0xcc
    "",                                            //  0xcd
    "",                                            //  0xce
    "Silph Co 2F",                                 //  0xcf
    "Silph Co 3F",                                 //  0xd0
    "Silph Co 4F",                                 //  0xd1
    "Silph Co 5F",                                 //  0xd2
    "Silph Co 6F",                                 //  0xd3
    "Silph Co 7F",                                 //  0xd4
    "Silph Co 8F",                                 //  0xd5
    "Pokemon Mansion 2F",                          //  0xd6
    "Pokemon Mansion 3F",                          //  0xd7
    "Pokemon Mansion B1F",                         //  0xd8
    "Safari Zone East",                            //  0xd9
    "Safari Zone North",                           //  0xda
    "Safari Zone West",                            //  0xdb
    "Safari Zone Center",                          //  0xdc
    "Safari Zone Center Rest House",               //  0xdd
    "Safari Zone Secret House",                    //  0xde
    "Safari Zone West Rest House",                 //  0xdf
    "Safari Zone East Rest House",                 //  0xe0
    "Safari Zone North Rest House",                //  0xe1
    "Cerulean Cave 2F",                            //  0xe2
    "Cerulean Cave B1F",                           //  0xe3
    "Cerulean Cave 1F",                            //  0xe4
    "Name Rater's House",                          //  0xe5
    "Cerulean Badge House",                        //  0xe6
    "",                                            //  0xe7
    "Rock Tunnel B1F",                             //  0xe8
    "Silph Co 9F",                                 //  0xe9
    "Silph Co 10F",                                //  0xea
    "Silph Co 11F",                                //  0xeb
    "Silph Co Elevator",                           //  0xec
    "",                                            //  0xed
    "",                                            //  0xee
    "Trade Center",                                //  0xef
    "Colosseum",                                   //  0xf0
    "",                                            //  0xf1
    "",                                            //  0xf2
    "",                                            //  0xf3
    "",                                            //  0xf4
    "Lorelei's Room",                              //  0xf5
    "Bruno's Room",                                //  0xf6
    "Agatha's Room",                               //  0xf7
    "Summer Beach House",                          //  0xf8
};
const char* const ITEM_NAMES[] = {
    "",                  //  0x00
    "MASTER BALL",       //  0x01
    "ULTRA BALL",        //  0x02
    "GREAT BALL",        //  0x03
    "POKE BALL",         //  0x04
    "TOWN MAP",          //  0x05
    "BICYCLE",           //  0x06
    "",                  //  0x07
    "SAFARI BALL",       //  0x08
    "POKEDEX",           //  0x09
    "MOON STONE",        //  0x0a
    "ANTIDOTE",          //  0x0b
    "BURN HEAL",         //  0x0c
    "ICE HEAL",          //  0x0d
    "AWAKENING",         //  0x0e
    "PARLYZ HEAL",       //  0x0f
    "FULL RESTORE",      //  0x10
    "MAX POTION",        //  0x11
    "HYPER POTION",      //  0x12
    "SUPER POTION",      //  0x13
    "POTION",            //  0x14
    "BOULDERBADGE",      //  0x15
    "CASCADEBADGE",      //  0x16
    "THUNDERBADGE",      //  0x17
    "RAINBOWBADGE",      //  0x18
    "SOULBADGE",         //  0x19
    "MARSHBADGE",        //  0x1a
    "VOLCANOBADGE",      //  0x1b
    "EARTHBADGE",        //  0x1c
    "ESCAPE ROPE",       //  0x1d
    "REPEL",             //  0x1e
    "OLD AMBER",         //  0x1f
    "FIRE STONE",        //  0x20
    "THUNDERSTONE",      //  0x21
    "WATER STONE",       //  0x22
    "HP UP",             //  0x23
    "PROTEIN",           //  0x24
    "IRON",              //  0x25
    "CARBOS",            //  0x26
    "CALCIUM",           //  0x27
    "RARE CANDY",        //  0x28
    "DOME FOSSIL",       //  0x29
    "HELIX FOSSIL",      //  0x2a
    "SECRET KEY",        //  0x2b
    "",                  //  0x2c
    "BIKE VOUCHER",      //  0x2d
    "X ACCURACY",        //  0x2e
    "LEAF STONE",        //  0x2f
    "CARD KEY",          //  0x30
    "NUGGET",            //  0x31
    "",                  //  0x32
    "POKE DOLL",         //  0x33
    "FULL HEAL",         //  0x34
    "REVIVE",            //  0x35
    "MAX REVIVE",        //  0x36
    "GUARD SPEC.",       //  0x37
    "SUPER REPEL",       //  0x38
    "MAX REPEL",         //  0x39
    "DIRE HIT",          //  0x3a
    "COIN",              //  0x3b
    "FRESH WATER",       //  0x3c
    "SODA POP",          //  0x3d
    "LEMONADE",          //  0x3e
    "S.S.TICKET",        //  0x3f
    "GOLD TEETH",        //  0x40
    "X ATTACK",          //  0x41
    "X DEFEND",          //  0x42
    "X SPEED",           //  0x43
    "X SPECIAL",         //  0x44
    "COIN CASE",         //  0x45
    "OAK's PARCEL",      //  0x46
    "ITEMFINDER",        //  0x47
    "SILPH SCOPE",       //  0x48
    "POKE FLUTE",        //  0x49
    "LIFT KEY",          //  0x4a
    "EXP.ALL",           //  0x4b
    "OLD ROD",           //  0x4c
    "GOOD ROD",          //  0x4d
    "SUPER ROD",         //  0x4e
    "PP UP",             //  0x4f
    "ETHER",             //  0x50
    "MAX ETHER",         //  0x51
    "ELIXER",            //  0x52
    "MAX ELIXER",        //  0x53
    "B2F",               //  0x54
    "B1F",               //  0x55
    "1F",                //  0x56
    "2F",                //  0x57
    "3F",                //  0x58
    "4F",                //  0x59
    "5F",                //  0x5a
    "6F",                //  0x5b
    "7F",                //  0x5c
    "8F",                //  0x5d
    "9F",                //  0x5e
    "10F",               //  0x5f
    "11F",               //  0x60
    "B4F",               //  0x61
};
//  The move of HM01 to HM05 and of TM01 to TM50.
const uint8_t HM_MOVES[] = {15, 19, 57, 70, 148};
const uint8_t TM_MOVES[] = {
    5, 13, 14, 18, 25, 92, 32, 34, 36, 38,
    61, 55, 58, 59, 63, 6, 66, 68, 69, 99,
    72, 76, 82, 85, 87, 89, 90, 91, 94, 100,
    102, 104, 115, 117, 118, 120, 121, 126, 129, 130,
    135, 138, 143, 156, 86, 149, 153, 157, 161, 164,
};
const uint8_t KEY_ITEMS[] = {
    0x05, 0x06, 0x07, 0x08, 0x09, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1f, 0x29, 0x2a,
    0x2b, 0x2c, 0x2d, 0x30, 0x3f, 0x40, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x4c, 0x4d, 0x4e,
};
//  The number in the Pokedex of each species number of the game, from 1.
const uint8_t DEX_NUMBERS[] = {
    112, 115, 32, 35, 21, 100, 34, 80, 2, 103, 108, 102, 88, 94, 29, 31,
    104, 111, 131, 59, 151, 130, 90, 72, 92, 123, 120, 9, 127, 114, 0, 0,
    58, 95, 22, 16, 79, 64, 75, 113, 67, 122, 106, 107, 24, 47, 54, 96,
    76, 0, 126, 0, 125, 82, 109, 0, 56, 86, 50, 128, 0, 0, 0, 83,
    48, 149, 0, 0, 0, 84, 60, 124, 146, 144, 145, 132, 52, 98, 0, 0,
    0, 37, 38, 25, 26, 0, 0, 147, 148, 140, 141, 116, 117, 0, 0, 27,
    28, 138, 139, 39, 40, 133, 136, 135, 134, 66, 41, 23, 46, 61, 62, 13,
    14, 15, 0, 85, 57, 51, 49, 87, 0, 0, 10, 11, 12, 68, 0, 55,
    97, 42, 150, 143, 129, 0, 0, 89, 0, 99, 91, 0, 101, 36, 110, 53,
    105, 0, 93, 63, 65, 17, 18, 121, 1, 3, 73, 0, 118, 119, 0, 0,
    0, 0, 77, 78, 19, 20, 33, 30, 74, 137, 142, 0, 81, 0, 0, 4,
    7, 5, 8, 6, 0, 0, 0, 0, 43, 44, 45, 69, 70, 71,
};
const char* const SPRITE_NAMES_RED[] = {
    "",                              //  0x00
    "you",                           //  0x01
    "the rival",                     //  0x02
    "Professor Oak",                 //  0x03
    "a youngster",                   //  0x04
    "a Pokemon",                     //  0x05
    "a woman (Cooltrainer)",         //  0x06
    "a man (Cooltrainer)",           //  0x07
    "a little girl",                 //  0x08
    "a bird Pokemon",                //  0x09
    "a middle aged man",             //  0x0a
    "a gambler",                     //  0x0b
    "a super nerd",                  //  0x0c
    "a girl",                        //  0x0d
    "a hiker",                       //  0x0e
    "a beauty",                      //  0x0f
    "a gentleman",                   //  0x10
    "Daisy (the rival's sister)",    //  0x11
    "a biker",                       //  0x12
    "a sailor",                      //  0x13
    "a cook",                        //  0x14
    "the bike shop clerk",           //  0x15
    "Mr. Fuji",                      //  0x16
    "Giovanni",                      //  0x17
    "a Team Rocket member",          //  0x18
    "a channeler",                   //  0x19
    "a waiter",                      //  0x1a
    "a Silph worker",                //  0x1b
    "a middle aged woman",           //  0x1c
    "a brunette girl",               //  0x1d
    "Lance",                         //  0x1e
    "a scientist",                   //  0x1f
    "a scientist",                   //  0x20
    "a rocker",                      //  0x21
    "a swimmer",                     //  0x22
    "a Safari Zone worker",          //  0x23
    "the gym guide",                 //  0x24
    "an old man",                    //  0x25
    "the clerk",                     //  0x26
    "the Fishing Guru",              //  0x27
    "an old woman",                  //  0x28
    "the nurse",                     //  0x29
    "the Cable Club receptionist",   //  0x2a
    "Silph's president",             //  0x2b
    "a Silph worker",                //  0x2c
    "the Safari Zone Warden",        //  0x2d
    "the captain",                   //  0x2e
    "a fisher",                      //  0x2f
    "Koga",                          //  0x30
    "a guard",                       //  0x31
    "a guard",                       //  0x32
    "Mom",                           //  0x33
    "a balding guy",                 //  0x34
    "a little boy",                  //  0x35
    "a kid with a Game Boy",         //  0x36
    "a kid with a Game Boy",         //  0x37
    "a fairy Pokemon",               //  0x38
    "Agatha",                        //  0x39
    "Bruno",                         //  0x3a
    "Lorelei",                       //  0x3b
    "a Seel",                        //  0x3c
    "an item ball",                  //  0x3d
    "a fossil",                      //  0x3e
    "a boulder",                     //  0x3f
    "a paper",                       //  0x40
    "a Pokedex",                     //  0x41
    "a clipboard",                   //  0x42
    "a sleeping Snorlax",            //  0x43
    "the Old Amber",                 //  0x44
    "the Old Amber",                 //  0x45
    "a gambler",                     //  0x46
    "a gambler",                     //  0x47
    "a sleeping old man",            //  0x48
};
const char* const SPRITE_NAMES_YELLOW[] = {
    "",                              //  0x00
    "you",                           //  0x01
    "the rival",                     //  0x02
    "Professor Oak",                 //  0x03
    "a youngster",                   //  0x04
    "a Pokemon",                     //  0x05
    "a woman (Cooltrainer)",         //  0x06
    "a man (Cooltrainer)",           //  0x07
    "a little girl",                 //  0x08
    "a bird Pokemon",                //  0x09
    "a middle aged man",             //  0x0a
    "a gambler",                     //  0x0b
    "a super nerd",                  //  0x0c
    "a girl",                        //  0x0d
    "a hiker",                       //  0x0e
    "a beauty",                      //  0x0f
    "a gentleman",                   //  0x10
    "Daisy (the rival's sister)",    //  0x11
    "a biker",                       //  0x12
    "a sailor",                      //  0x13
    "a cook",                        //  0x14
    "the bike shop clerk",           //  0x15
    "Mr. Fuji",                      //  0x16
    "Giovanni",                      //  0x17
    "a Team Rocket member",          //  0x18
    "a channeler",                   //  0x19
    "a waiter",                      //  0x1a
    "a Silph worker",                //  0x1b
    "a middle aged woman",           //  0x1c
    "a brunette girl",               //  0x1d
    "Lance",                         //  0x1e
    "you",                           //  0x1f
    "a scientist",                   //  0x20
    "a rocker",                      //  0x21
    "a swimmer",                     //  0x22
    "a Safari Zone worker",          //  0x23
    "the gym guide",                 //  0x24
    "an old man",                    //  0x25
    "the clerk",                     //  0x26
    "the Fishing Guru",              //  0x27
    "an old woman",                  //  0x28
    "the nurse",                     //  0x29
    "the Cable Club receptionist",   //  0x2a
    "Silph's president",             //  0x2b
    "a Silph worker",                //  0x2c
    "the Safari Zone Warden",        //  0x2d
    "the captain",                   //  0x2e
    "a fisher",                      //  0x2f
    "Koga",                          //  0x30
    "a guard",                       //  0x31
    "you",                           //  0x32
    "Mom",                           //  0x33
    "a balding guy",                 //  0x34
    "a little boy",                  //  0x35
    "you",                           //  0x36
    "a kid with a Game Boy",         //  0x37
    "a fairy Pokemon",               //  0x38
    "Agatha",                        //  0x39
    "Bruno",                         //  0x3a
    "Lorelei",                       //  0x3b
    "a Seel",                        //  0x3c
    "Pikachu",                       //  0x3d
    "Officer Jenny",                 //  0x3e
    "a Sandshrew",                   //  0x3f
    "an Oddish",                     //  0x40
    "a Bulbasaur",                   //  0x41
    "a Jigglypuff",                  //  0x42
    "a Clefairy",                    //  0x43
    "a Chansey",                     //  0x44
    "Jessie",                        //  0x45
    "James",                         //  0x46
    "an item ball",                  //  0x47
    "a fossil",                      //  0x48
    "a boulder",                     //  0x49
    "a paper",                       //  0x4a
    "a Pokedex",                     //  0x4b
    "a clipboard",                   //  0x4c
    "a sleeping Snorlax",            //  0x4d
    "the Old Amber",                 //  0x4e
    "the Old Amber",                 //  0x4f
    "a gambler",                     //  0x50
    "a gambler",                     //  0x51
    "a sleeping old man",            //  0x52
};
const char* const TRAINER_NAMES[] = {
    "",                        //  0x00
    "Youngster",               //  0x01
    "Bug Catcher",             //  0x02
    "Lass",                    //  0x03
    "Sailor",                  //  0x04
    "Jr. Trainer (m)",         //  0x05
    "Jr. Trainer (f)",         //  0x06
    "Pokemaniac",              //  0x07
    "Super Nerd",              //  0x08
    "Hiker",                   //  0x09
    "Biker",                   //  0x0a
    "Burglar",                 //  0x0b
    "Engineer",                //  0x0c
    "Juggler",                 //  0x0d
    "Fisher",                  //  0x0e
    "Swimmer",                 //  0x0f
    "Cue Ball",                //  0x10
    "Gambler",                 //  0x11
    "Beauty",                  //  0x12
    "Psychic",                 //  0x13
    "Rocker",                  //  0x14
    "Juggler",                 //  0x15
    "Tamer",                   //  0x16
    "Bird Keeper",             //  0x17
    "Blackbelt",               //  0x18
    "the rival",               //  0x19
    "Professor Oak",           //  0x1a
    "Chief",                   //  0x1b
    "Scientist",               //  0x1c
    "Giovanni",                //  0x1d
    "Team Rocket",             //  0x1e
    "Cooltrainer (m)",         //  0x1f
    "Cooltrainer (f)",         //  0x20
    "Bruno",                   //  0x21
    "Brock",                   //  0x22
    "Misty",                   //  0x23
    "Lt. Surge",               //  0x24
    "Erika",                   //  0x25
    "Koga",                    //  0x26
    "Blaine",                  //  0x27
    "Sabrina",                 //  0x28
    "Gentleman",               //  0x29
    "the rival",               //  0x2a
    "the rival (Champion)",    //  0x2b
    "Lorelei",                 //  0x2c
    "Channeler",               //  0x2d
    "Agatha",                  //  0x2e
    "Lance",                   //  0x2f
};
const TilesetRow TILESETS[] = {
    //  0: Overworld
    {{0x00, 0x10, 0x1b, 0x20, 0x21, 0x23, 0x2c, 0x2d, 0x2e, 0x30, 0x31, 0x33, 0x39, 0x3c, 0x3e, 0x52, 0x54, 0x58, 0x5b}, {0x1b, 0x58}, {}, 0x52},
    //  1: RedsHouse1
    {{0x01, 0x02, 0x03, 0x11, 0x12, 0x13, 0x14, 0x1c, 0x1a}, {0x1a, 0x1c}, {}, 0xff},
    //  2: Mart
    {{0x11, 0x1a, 0x1c, 0x3c, 0x5e}, {0x5e}, {0x18, 0x19, 0x1e}, 0xff},
    //  3: Forest
    {{0x1e, 0x20, 0x2e, 0x30, 0x34, 0x37, 0x39, 0x3a, 0x40, 0x51, 0x52, 0x5a, 0x5c, 0x5e, 0x5f}, {0x3a, 0x5a, 0x5c}, {}, 0x20},
    //  4: RedsHouse2
    {{0x01, 0x02, 0x03, 0x11, 0x12, 0x13, 0x14, 0x1c, 0x1a}, {0x1a, 0x1c}, {}, 0xff},
    //  5: Dojo
    {{0x11, 0x16, 0x19, 0x2b, 0x3c, 0x3d, 0x3f, 0x4a, 0x4c, 0x4d, 0x03}, {0x4a}, {0x3a}, 0xff},
    //  6: Pokecenter
    {{0x11, 0x1a, 0x1c, 0x3c, 0x5e}, {0x5e}, {0x18, 0x19, 0x1e}, 0xff},
    //  7: Gym
    {{0x11, 0x16, 0x19, 0x2b, 0x3c, 0x3d, 0x3f, 0x4a, 0x4c, 0x4d, 0x03}, {0x4a}, {0x3a}, 0xff},
    //  8: House
    {{0x01, 0x12, 0x14, 0x28, 0x32, 0x37, 0x44, 0x54, 0x5c}, {0x32, 0x54, 0x5c}, {}, 0xff},
    //  9: ForestGate
    {{0x01, 0x12, 0x14, 0x1a, 0x1c, 0x37, 0x38, 0x3b, 0x3c, 0x5e}, {0x1a, 0x1c, 0x3b}, {0x17, 0x32}, 0xff},
    //  10: Museum
    {{0x01, 0x12, 0x14, 0x1a, 0x1c, 0x37, 0x38, 0x3b, 0x3c, 0x5e}, {0x1a, 0x1c, 0x3b}, {0x17, 0x32}, 0xff},
    //  11: Underground
    {{0x0b, 0x0c, 0x13, 0x15, 0x18}, {0x13}, {}, 0xff},
    //  12: Gate
    {{0x01, 0x12, 0x14, 0x1a, 0x1c, 0x37, 0x38, 0x3b, 0x3c, 0x5e}, {0x1a, 0x1c, 0x3b}, {0x17, 0x32}, 0xff},
    //  13: Ship
    {{0x04, 0x0d, 0x17, 0x1d, 0x1e, 0x23, 0x34, 0x37, 0x39, 0x4a}, {0x1e, 0x37, 0x39, 0x4a}, {}, 0xff},
    //  14: ShipPort
    {{0x0a, 0x1a, 0x32, 0x3b}, {}, {}, 0xff},
    //  15: Cemetery
    {{0x01, 0x10, 0x13, 0x1b, 0x22, 0x42, 0x52}, {0x13, 0x1b}, {0x12}, 0xff},
    //  16: Interior
    {{0x04, 0x0f, 0x15, 0x1f, 0x3b, 0x45, 0x47, 0x55, 0x56}, {0x04, 0x15, 0x55}, {}, 0xff},
    //  17: Cavern
    {{0x05, 0x15, 0x18, 0x1a, 0x20, 0x21, 0x22, 0x2a, 0x2d, 0x30}, {0x18, 0x1a, 0x22}, {}, 0xff},
    //  18: Lobby
    {{0x14, 0x17, 0x1a, 0x1c, 0x20, 0x38, 0x45}, {0x1a, 0x1c, 0x38}, {0x15, 0x36}, 0xff},
    //  19: Mansion
    {{0x01, 0x05, 0x11, 0x12, 0x14, 0x1a, 0x1c, 0x2c, 0x53}, {0x1a, 0x1c, 0x53}, {}, 0xff},
    //  20: Lab
    {{0x0c, 0x26, 0x16, 0x1e, 0x34, 0x37}, {0x34}, {}, 0xff},
    //  21: Club
    {{0x0f, 0x1a, 0x1f, 0x26, 0x28, 0x29, 0x2c, 0x2d, 0x2e, 0x2f, 0x41}, {}, {0x07, 0x17}, 0xff},
    //  22: Facility
    {{0x01, 0x10, 0x11, 0x13, 0x1b, 0x20, 0x21, 0x22, 0x30, 0x31, 0x32, 0x42, 0x43, 0x48, 0x52, 0x55, 0x58, 0x5e}, {0x13, 0x1b, 0x20, 0x43, 0x58}, {0x12}, 0xff},
    //  23: Plateau
    {{0x1b, 0x23, 0x2c, 0x2d, 0x3b, 0x45}, {0x1b, 0x3b}, {}, 0x45},
    //  24: BeachHouse
    {{0x01, 0x11, 0x12, 0x14}, {}, {}, 0xff},
};
const uint8_t WATER_TILESETS[] = {0, 3, 5, 7, 13, 14, 17, 22, 23};
//  Standing on the first tile and going that way onto the second one: a jump.
const LedgeRow LEDGES[] = {
    {Step::DOWN, 0x2c, 0x37},
    {Step::DOWN, 0x39, 0x36},
    {Step::DOWN, 0x39, 0x37},
    {Step::LEFT, 0x2c, 0x27},
    {Step::LEFT, 0x39, 0x27},
    {Step::RIGHT, 0x2c, 0x0d},
    {Step::RIGHT, 0x2c, 0x1d},
    {Step::RIGHT, 0x39, 0x0d},
};
const TilePairRow PAIRS_ON_LAND[] = {
    {17, 0x20, 0x05},
    {17, 0x41, 0x05},
    {3, 0x30, 0x2e},
    {17, 0x2a, 0x05},
    {17, 0x05, 0x21},
    {3, 0x52, 0x2e},
    {3, 0x55, 0x2e},
    {3, 0x56, 0x2e},
    {3, 0x20, 0x2e},
    {3, 0x5e, 0x2e},
    {3, 0x5f, 0x2e},
};
const TilePairRow PAIRS_ON_WATER[] = {
    {3, 0x14, 0x2e},
    {3, 0x48, 0x2e},
    {17, 0x14, 0x05},
};
//  The tile in front of a player who stands on an exit: that way leads out.
const CarpetRow CARPETS[] = {
    {Step::UP, {0x01, 0x5c}},
    {Step::DOWN, {0x01, 0x12, 0x17, 0x3d, 0x04, 0x18, 0x33}},
    {Step::LEFT, {0x1a, 0x4b}},
    {Step::RIGHT, {0x0f, 0x4e}},
};
//  Arrow tiles: whoever steps on one is carried off, to where it ends.
const SpinnerRow SPINNERS[] = {
    {0xc8, 4, 9, 2, 9}, {0xc8, 4, 11, 8, 11}, {0xc8, 4, 15, 8, 11}, {0xc8, 4, 16, 8, 11},
    {0xc8, 4, 19, 2, 19}, {0xc8, 4, 22, 2, 19}, {0xc8, 5, 14, 9, 16}, {0xc8, 6, 22, 6, 20},
    {0xc8, 6, 24, 6, 20}, {0xc8, 8, 9, 2, 9}, {0xc8, 8, 12, 8, 11}, {0xc8, 8, 15, 8, 11},
    {0xc8, 8, 19, 2, 19}, {0xc8, 8, 23, 2, 19}, {0xc8, 9, 14, 9, 16}, {0xc8, 9, 22, 9, 24},
    {0xc8, 10, 9, 2, 9}, {0xc8, 10, 10, 2, 9}, {0xc8, 10, 15, 2, 9}, {0xc8, 10, 17, 14, 15},
    {0xc8, 10, 19, 14, 15}, {0xc8, 10, 25, 14, 25}, {0xc8, 11, 14, 15, 18}, {0xc8, 11, 16, 15, 18},
    {0xc8, 11, 18, 11, 20}, {0xc8, 12, 9, 2, 9}, {0xc8, 12, 11, 2, 9}, {0xc8, 12, 13, 2, 9},
    {0xc8, 12, 17, 14, 15}, {0xc8, 13, 10, 14, 12}, {0xc8, 13, 12, 14, 12}, {0xc8, 13, 16, 15, 18},
    {0xc8, 13, 18, 11, 20}, {0xc8, 13, 19, 14, 15}, {0xc8, 13, 22, 9, 24}, {0xc8, 13, 23, 2, 19},
    {0xc8, 14, 17, 14, 15}, {0xc8, 15, 16, 15, 18}, {0xc8, 16, 14, 16, 13}, {0xc8, 16, 16, 16, 13},
    {0xc8, 16, 18, 16, 13}, {0xc8, 17, 10, 14, 12}, {0xc8, 17, 11, 2, 9},
    {0xc9, 10, 13, 14, 13}, {0xc9, 10, 19, 18, 15}, {0xc9, 11, 18, 15, 22}, {0xc9, 12, 11, 10, 11},
    {0xc9, 12, 17, 18, 15}, {0xc9, 12, 20, 18, 15}, {0xc9, 13, 16, 17, 16}, {0xc9, 14, 11, 16, 11},
    {0xc9, 14, 15, 18, 15}, {0xc9, 14, 17, 18, 15}, {0xc9, 14, 19, 18, 15}, {0xc9, 15, 16, 17, 16},
    {0xc9, 15, 18, 15, 22}, {0xc9, 16, 13, 16, 11}, {0xc9, 17, 12, 17, 16}, {0xc9, 18, 16, 18, 15},
    {0x2d, 19, 11, 19, 2}, {0x2d, 19, 1, 11, 1}, {0x2d, 18, 2, 18, 11}, {0x2d, 11, 2, 17, 2},
    {0x2d, 16, 10, 16, 12}, {0x2d, 4, 6, 4, 13}, {0x2d, 5, 13, 13, 13}, {0x2d, 4, 14, 13, 14},
    {0x2d, 0, 15, 0, 7}, {0x2d, 1, 15, 1, 9}, {0x2d, 13, 16, 7, 16}, {0x2d, 13, 17, 1, 17},
};
const EventRow EVENTS[] = {
    {Event::GOT_STARTER, "GOT_STARTER", 0x022, 0x022},
    {Event::BATTLED_RIVAL_IN_OAKS_LAB, "BATTLED_RIVAL_IN_OAKS_LAB", 0x023, 0x023},
    {Event::GOT_OAKS_PARCEL, "GOT_OAKS_PARCEL", 0x039, 0x039},
    {Event::OAK_GOT_PARCEL, "OAK_GOT_PARCEL", 0x038, 0x038},
    {Event::GOT_POKEDEX, "GOT_POKEDEX", 0x025, 0x025},
    {Event::BEAT_BROCK, "BEAT_BROCK", 0x077, 0x077},
    {Event::BEAT_MT_MOON_EXIT_SUPER_NERD, "BEAT_MT_MOON_EXIT_SUPER_NERD", 0x579, 0x579},
    {Event::BEAT_CERULEAN_RIVAL, "BEAT_CERULEAN_RIVAL", 0x098, 0x098},
    {Event::GOT_NUGGET, "GOT_NUGGET", 0x540, 0x540},
    {Event::GOT_SS_TICKET, "GOT_SS_TICKET", 0x55c, 0x55d},
    {Event::BEAT_MISTY, "BEAT_MISTY", 0x0bf, 0x0bf},
    {Event::BEAT_CERULEAN_ROCKET_THIEF, "BEAT_CERULEAN_ROCKET_THIEF", 0x0a7, 0x0a7},
    {Event::GOT_HM01, "GOT_HM01", 0x5e0, 0x5e0},
    {Event::SS_ANNE_LEFT, "SS_ANNE_LEFT", 0x5e2, 0x5e2},
    {Event::BEAT_LT_SURGE, "BEAT_LT_SURGE", 0x167, 0x167},
    {Event::GOT_BIKE_VOUCHER, "GOT_BIKE_VOUCHER", 0x151, 0x151},
    {Event::GOT_BICYCLE, "GOT_BICYCLE", 0x0c0, 0x0c0},
    {Event::GOT_HM05, "GOT_HM05", 0x3d8, 0x3d8},
    {Event::FOUND_ROCKET_HIDEOUT, "FOUND_ROCKET_HIDEOUT", 0x1b9, 0x1b9},
    {Event::ROCKET_DROPPED_LIFT_KEY, "ROCKET_DROPPED_LIFT_KEY", 0x6a6, 0x6a6},
    {Event::BEAT_ROCKET_HIDEOUT_GIOVANNI, "BEAT_ROCKET_HIDEOUT_GIOVANNI", 0x6a7, 0x6a7},
    {Event::BEAT_ERIKA, "BEAT_ERIKA", 0x1a9, 0x1a9},
    {Event::BEAT_POKEMON_TOWER_RIVAL, "BEAT_POKEMON_TOWER_RIVAL", 0x0f1, 0x0f1},
    {Event::BEAT_GHOST_MAROWAK, "BEAT_GHOST_MAROWAK", 0x111, 0x111},
    {Event::RESCUED_MR_FUJI, "RESCUED_MR_FUJI", 0x4cf, 0x4cf},
    {Event::GOT_POKE_FLUTE, "GOT_POKE_FLUTE", 0x12a, 0x12a},
    {Event::BEAT_ROUTE12_SNORLAX, "BEAT_ROUTE12_SNORLAX", 0x48f, 0x48f},
    {Event::BEAT_ROUTE16_SNORLAX, "BEAT_ROUTE16_SNORLAX", 0x4c9, 0x4c9},
    {Event::GOT_HM02, "GOT_HM02", 0x4ce, 0x4ce},
    {Event::GOT_HM03, "GOT_HM03", 0x880, 0x880},
    {Event::GOT_HM04, "GOT_HM04", 0x238, 0x238},
    {Event::GAVE_GOLD_TEETH, "GAVE_GOLD_TEETH", 0x239, 0x239},
    {Event::BEAT_KOGA, "BEAT_KOGA", 0x259, 0x259},
    {Event::BEAT_SILPH_CO_RIVAL, "BEAT_SILPH_CO_RIVAL", 0x740, 0x740},
    {Event::BEAT_SILPH_CO_GIOVANNI, "BEAT_SILPH_CO_GIOVANNI", 0x78f, 0x78f},
    {Event::GOT_MASTER_BALL, "GOT_MASTER_BALL", 0x78d, 0x78d},
    {Event::BEAT_SABRINA, "BEAT_SABRINA", 0x361, 0x361},
    {Event::BEAT_BLAINE, "BEAT_BLAINE", 0x299, 0x299},
    {Event::BEAT_VIRIDIAN_GYM_GIOVANNI, "BEAT_VIRIDIAN_GYM_GIOVANNI", 0x051, 0x051},
    {Event::BEAT_ROUTE22_RIVAL_1ST_BATTLE, "BEAT_ROUTE22_RIVAL_1ST_BATTLE", 0x525, 0x525},
    {Event::BEAT_ROUTE22_RIVAL_2ND_BATTLE, "BEAT_ROUTE22_RIVAL_2ND_BATTLE", 0x526, 0x526},
    {Event::PASSED_CASCADEBADGE_CHECK, "PASSED_CASCADEBADGE_CHECK", 0x530, 0x530},
    {Event::PASSED_EARTHBADGE_CHECK, "PASSED_EARTHBADGE_CHECK", 0x536, 0x536},
    {Event::VICTORY_ROAD_1_BOULDER_ON_SWITCH, "VICTORY_ROAD_1_BOULDER_ON_SWITCH", 0x917, 0x917},
    {Event::VICTORY_ROAD_2_BOULDER_ON_SWITCH1, "VICTORY_ROAD_2_BOULDER_ON_SWITCH1", 0x538, 0x538},
    {Event::VICTORY_ROAD_2_BOULDER_ON_SWITCH2, "VICTORY_ROAD_2_BOULDER_ON_SWITCH2", 0x53f, 0x53f},
    {Event::VICTORY_ROAD_3_BOULDER_ON_SWITCH1, "VICTORY_ROAD_3_BOULDER_ON_SWITCH1", 0x660, 0x660},
    {Event::VICTORY_ROAD_3_BOULDER_ON_SWITCH2, "VICTORY_ROAD_3_BOULDER_ON_SWITCH2", 0x666, 0x666},
    {Event::BEAT_LORELEIS_ROOM_TRAINER_0, "BEAT_LORELEIS_ROOM_TRAINER_0", 0x8e1, 0x8e1},
    {Event::BEAT_BRUNOS_ROOM_TRAINER_0, "BEAT_BRUNOS_ROOM_TRAINER_0", 0x8e9, 0x8e9},
    {Event::BEAT_AGATHAS_ROOM_TRAINER_0, "BEAT_AGATHAS_ROOM_TRAINER_0", 0x8f1, 0x8f1},
    {Event::BEAT_LANCE, "BEAT_LANCE", 0x8fe, 0x8fe},
    {Event::BEAT_CHAMPION_RIVAL, "BEAT_CHAMPION_RIVAL", 0x901, 0x901},
    {Event::IN_SAFARI_ZONE, "IN_SAFARI_ZONE", 0x24f, 0x24f},
    {Event::MANSION_SWITCH_ON, "MANSION_SWITCH_ON", 0x278, 0x278},
    {Event::GOT_TM06, "GOT_TM06", 0x258, 0x258},
    {Event::VIRIDIAN_GYM_OPEN, "VIRIDIAN_GYM_OPEN", 0x028, 0x028},
    {Event::FIRST_LOCK_OPENED, "FIRST_LOCK_OPENED", 0x161, 0x161},
    {Event::SECOND_LOCK_OPENED, "SECOND_LOCK_OPENED", 0x160, 0x160},
};

const std::vector<StoryStep> STORY = {
    {
        "Get your first Pokemon",
        "Leave the house and walk to the north end of Pallet Town (10,1): Professor Oak stops you and brings you to his lab. There talk to one of the three balls on the table and say YES.",
        "Leave the house and walk to the north end of Pallet Town (10,1): Professor Oak stops you, catches a Pikachu and brings you to his lab. There take the ball on the table (the rival is faster) and talk to Oak: Pikachu is yours.",
        [](const StoryState& s){ return s.happened(Event::GOT_STARTER) || s.happened(Event::GOT_POKEDEX); },
    },
    {
        "The first battle with the rival",
        "Walk to the way out of Oak's Lab: the rival wants to battle. (Losing it costs nothing.)", nullptr,
        [](const StoryState& s){ return s.happened(Event::BATTLED_RIVAL_IN_OAKS_LAB) || s.happened(Event::GOT_POKEDEX); },
    },
    {
        "Fetch Oak's Parcel",
        "North over Route 1 to Viridian City and into the Viridian Mart: the clerk gives you OAK's PARCEL.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_OAKS_PARCEL) || s.happened(Event::OAK_GOT_PARCEL); },
    },
    {
        "Bring the parcel to Professor Oak",
        "Back to Oak's Lab in Pallet Town and talk to Professor Oak: you get the Pokedex. (After that the rival's sister in Blue's House gives a TOWN MAP: not needed.)", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_POKEDEX); },
    },
    {
        "The Boulder Badge",
        "Buy a few POKE BALLs in the Viridian Mart, go north over Route 2 and through Viridian Forest to Pewter City, heal, and beat Brock in the Pewter Gym (Geodude and Onix, level 12 and 14, Rock and Ground). Grass and Water moves win easily; Charmander needs about level 14 with EMBER, or a caught Butterfree.",
        "Buy a few POKE BALLs in the Viridian Mart, go north over Route 2 and through Viridian Forest to Pewter City, heal, and beat Brock in the Pewter Gym (Geodude and Onix, Rock and Ground). Pikachu's Electric moves do nothing there: catch a Mankey (Route 22, west of Viridian City; LOW KICK), a Nidoran (Route 2; DOUBLE KICK at level 12) or a Caterpie (Butterfree learns CONFUSION) and train it.",
        [](const StoryState& s){ return s.badge(0); },
    },
    {
        "Through Mt. Moon to Cerulean City",
        "East over Route 3 to Route 4, heal in the Mt. Moon Pokemon Center, then through Mt. Moon (1F, B1F, B2F). At the end a man guards two fossils: beat him and take one. The way out leads to Route 4 and Cerulean City.", nullptr,
        [](const StoryState& s){ return s.town(3) || s.badge(1); },
    },
    {
        "The Cascade Badge",
        "Beat Misty in the Cerulean Gym (Staryu level 18, Starmie level 21, Water): Grass or Electric moves. If it is too hard, train on the trainers of Route 24 and Route 25 first (the next step).", nullptr,
        [](const StoryState& s){ return s.badge(1); },
    },
    {
        "The S.S. Ticket",
        "North of Cerulean City: the rival waits at the bridge, five trainers on it (Route 24), then east over Route 25 to Bill's House. Talk to Bill, say YES, use the computer in his room, and talk to him again: S.S.TICKET.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_SS_TICKET) || s.happened(Event::GOT_HM01); },
    },
    {
        "On to Vermilion City",
        "Through the Cerulean Trashed House (the guard in front of it is gone now) and out of its back door: a Team Rocket member there gives back TM28 (DIG). Then south over Route 5 to the house with the Underground Path (the gate to Saffron City stays shut for now), and over Route 6 to Vermilion City.", nullptr,
        [](const StoryState& s){ return s.town(5) || s.happened(Event::GOT_HM01); },
    },
    {
        "HM01 (Cut) on the S.S. Anne",
        "The ship lies in the south of Vermilion City (Vermilion Dock). The rival waits on S.S. Anne 2F in front of the captain's room; talk to the captain: HM01. The ship leaves for ever once you walk off it with the HM: take its items first if you want them.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_HM01) || s.has_item(Items::HM01); },
    },
    {
        "The Thunder Badge",
        "Teach CUT (it needs the Cascade Badge, which you have) and cut the tree in front of the Vermilion Gym. Two of the trash cans inside hide the switches of the door. Lt. Surge has Electric Pokemon: a Ground Pokemon (Diglett from Diglett's Cave, at the east end of Vermilion City on Route 11) wins easily.", nullptr,
        [](const StoryState& s){ return s.badge(2); },
    },
    {
        "The bicycle",
        "Listen to the chairman of the Pokemon Fan Club in Vermilion City (say YES): BIKE VOUCHER. The Bike Shop in Cerulean City gives a BICYCLE for it. It is not needed for the story, but it doubles your speed and the Cycling Road needs it.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_BICYCLE) || s.has_item(Items::BICYCLE) || s.badge(3); },
    },
    {
        "Through the Rock Tunnel to Lavender Town",
        "From Cerulean City east: cut the tree, Route 9, Route 10 with the Rock Tunnel Pokemon Center, and through the Rock Tunnel. It is dark there on the screen, but walk_to finds the way without FLASH. (HM05 FLASH: an aide of Oak in the Route 2 Gate gives it for 10 kinds of caught Pokemon.)", nullptr,
        [](const StoryState& s){ return s.town(4) || s.badge(3); },
    },
    {
        "On to Celadon City",
        "West over Route 8 into the house with the Underground Path, under Saffron City to Route 7, and west to Celadon City.", nullptr,
        [](const StoryState& s){ return s.town(6) || s.badge(3); },
    },
    {
        "The Rainbow Badge",
        "Cut the tree and beat Erika in the Celadon Gym (Grass, up to level 29): Fire, Ice, Flying, Poison or Psychic moves.",
        "Cut the tree and beat Erika in the Celadon Gym (Grass, up to level 32): Fire, Ice, Flying, Poison or Psychic moves.",
        [](const StoryState& s){ return s.badge(3); },
    },
    {
        "A drink for Saffron's guards",
        "Celadon Mart, up the stairs to the roof: the vending machines there sell FRESH WATER. Buy one for the guards (and more: they heal well for their price). With it in the bag walk through any gate of Saffron City (Route 7 Gate is the closest): the guard takes it and lets you pass from now on.", nullptr,
        [](const StoryState& s){ return s.guards_have_their_drink; },
    },
    {
        "HM02 (Fly)",
        "Celadon City west to Route 16: cut the tree there and enter the house north of the road (Route 16 House): a girl gives HM02. FLY needs the Thunder Badge and a flying Pokemon, and saves hours of walking.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_HM02) || s.has_item(0xc5) || s.badge(6); },
    },
    {
        "Find the Rocket Hideout",
        "Celadon Game Corner: a Team Rocket member stands in front of a poster on the back wall (9,5). Beat him, then press A at the poster (9,4): stairs open.", nullptr,
        [](const StoryState& s){ return s.happened(Event::FOUND_ROCKET_HIDEOUT) || s.has_item(Items::SILPH_SCOPE) || s.happened(Event::RESCUED_MR_FUJI); },
    },
    {
        "The LIFT KEY",
        "Rocket Hideout, down the stairs to B4F (the arrow tiles of B2F and B3F carry you off; walk_to knows where to): beat the Team Rocket member in the part of B4F the stairs lead to and talk to him again: he drops the LIFT KEY (10,2).", nullptr,
        [](const StoryState& s){ return s.has_item(Items::LIFT_KEY) || s.has_item(Items::SILPH_SCOPE) || s.happened(Event::BEAT_ROCKET_HIDEOUT_GIOVANNI) || s.happened(Event::RESCUED_MR_FUJI); },
    },
    {
        "The SILPH SCOPE",
        "Rocket Hideout Elevator (from B1F, B2F or B4F) to B4F: beat the two guards at the door, then Giovanni, and take the SILPH SCOPE (25,2) he leaves.", nullptr,
        [](const StoryState& s){ return s.has_item(Items::SILPH_SCOPE) || s.happened(Event::RESCUED_MR_FUJI); },
    },
    {
        "Mr. Fuji in the Pokemon Tower",
        "Pokemon Tower in Lavender Town: the rival on 2F, a ghost in front of the stairs of 6F (with the SILPH SCOPE in the bag it is a Marowak that can be beaten, not caught), Team Rocket on 7F, and Mr. Fuji behind them. A tile on 5F heals the team.", nullptr,
        [](const StoryState& s){ return s.happened(Event::RESCUED_MR_FUJI) || s.happened(Event::GOT_POKE_FLUTE); },
    },
    {
        "The POKE FLUTE",
        "Talk to Mr. Fuji in Mr. Fuji's House in Lavender Town.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_POKE_FLUTE) || s.has_item(Items::POKE_FLUTE); },
    },
    {
        "The CARD KEY of Silph Co.",
        "Saffron City, Silph Co 1F, up the stairs (or the elevator) to 5F: the CARD KEY lies at (21,16). It opens the locked doors of every floor (walk_to does that by itself).", nullptr,
        [](const StoryState& s){ return s.has_item(Items::CARD_KEY) || s.happened(Event::BEAT_SILPH_CO_GIOVANNI); },
    },
    {
        "Free Silph Co.",
        "Silph Co 3F, behind the locked door: the teleporter at (11,11) leads to 7F, where the rival waits (and a man gives a Lapras). The teleporter at (5,7) there leads to 11F: Giovanni, and behind him the president with the MASTER BALL.", nullptr,
        [](const StoryState& s){ return s.happened(Event::BEAT_SILPH_CO_GIOVANNI); },
    },
    {
        "The Marsh Badge",
        "Saffron Gym, a maze of teleporters that walk_to knows: walk_to Sabrina. Her Psychic Pokemon (up to level 43) are fast: strong physical attacks, Bug moves; Poison and Fighting Pokemon are lost there.",
        "Saffron Gym, a maze of teleporters that walk_to knows: walk_to Sabrina. Her Abra, Kadabra and Alakazam (level 50) are fast and frail: strong physical attacks; Poison and Fighting Pokemon are lost there.",
        [](const StoryState& s){ return s.badge(5); },
    },
    {
        "Wake a Snorlax",
        "One sleeps on Route 12 (10,62), south of Lavender Town, one on Route 16 (26,10), west of Celadon City. Stand in front of it and use the POKE FLUTE: it wakes up and attacks (level 30). Route 12 to 15 on foot, or the Cycling Road (Route 16 to 18, with the BICYCLE) lead to Fuchsia City.", nullptr,
        [](const StoryState& s){ return s.happened(Event::BEAT_ROUTE12_SNORLAX) || s.happened(Event::BEAT_ROUTE16_SNORLAX) || s.town(7); },
    },
    {
        "On to Fuchsia City",
        "From Route 12 south and west over Route 13, 14 and 15; or from Celadon City over Route 16, 17 and 18 with the BICYCLE.", nullptr,
        [](const StoryState& s){ return s.town(7) || s.badge(4); },
    },
    {
        "HM03 (Surf) in the Safari Zone",
        "Safari Zone Gate in the north of Fuchsia City, 500 for 500 steps. Center, east, north, west: in Safari Zone West lie the GOLD TEETH (19,7), and the Safari Zone Secret House at its far end gives HM03. Go straight there: about 400 steps. If the steps run out, pay again.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_HM03) || s.has_item(0xc6); },
    },
    {
        "HM04 (Strength)",
        "The GOLD TEETH of Safari Zone West (19,7) to the Warden in the Warden's House in Fuchsia City: HM04.", nullptr,
        [](const StoryState& s){ return s.happened(Event::GOT_HM04) || s.has_item(0xc7); },
    },
    {
        "The Soul Badge",
        "Fuchsia Gym: the walls between you and Koga cannot be seen, but walk_to knows them. Poison Pokemon (up to level 43): Psychic and Ground moves. The badge is needed for SURF.",
        "Fuchsia Gym: the walls between you and Koga cannot be seen, but walk_to knows them. Venonats and a Venomoth (up to level 50): Psychic, Fire, Flying and Rock moves. The badge is needed for SURF.",
        [](const StoryState& s){ return s.badge(4); },
    },
    {
        "Across the sea to Cinnabar Island",
        "Teach SURF. The short way: to Pallet Town (FLY), onto the water at its south end and over Route 21 to Cinnabar Island. (The way from Fuchsia City goes through the Seafoam Islands, with boulders.)", nullptr,
        [](const StoryState& s){ return s.town(8) || s.badge(6); },
    },
    {
        "The SECRET KEY",
        "Pokemon Mansion on Cinnabar Island: statues hide a switch that opens and shuts the doors of all floors (press A from below: 1F (2,5), 2F (2,11), 3F (10,5), B1F (18,25) and (20,3)). Up to 3F, jump into the hole behind the railing (16,14) to 1F, down to B1F: the SECRET KEY lies at (5,13).", nullptr,
        [](const StoryState& s){ return s.has_item(Items::SECRET_KEY) || s.badge(6); },
    },
    {
        "The Volcano Badge",
        "Cinnabar Gym: at each door a quiz machine asks something (yes, no, no, no, yes, no); a wrong answer is a battle. Blaine has Fire Pokemon (up to level 47): Water, Ground and Rock.",
        "Cinnabar Gym: at each door a quiz machine asks something (yes, no, no, no, yes, no); a wrong answer is a battle. Blaine has Fire Pokemon (up to level 54): Water, Ground and Rock.",
        [](const StoryState& s){ return s.badge(6); },
    },
    {
        "The Earth Badge",
        "The Viridian Gym is open now. Its arrow tiles carry you off; walk_to knows where to. Giovanni has Ground Pokemon (up to level 50): Water, Grass and Ice.",
        "The Viridian Gym is open now. Its arrow tiles carry you off; walk_to knows where to. Giovanni has Ground Pokemon (up to level 55): Water, Grass and Ice.",
        [](const StoryState& s){ return s.badge(7); },
    },
    {
        "To Victory Road",
        "West of Viridian City over Route 22 (the rival, up to level 53), through the Route 22 Gate and north over Route 23: a guard looks at each badge, and it takes SURF. Bring SURF and STRENGTH, REVIVEs, FULL HEALs and HYPER POTIONs.", nullptr,
        [](const StoryState& s){ return s.happened(Event::PASSED_EARTHBADGE_CHECK) || s.town(9); },
    },
    {
        "Victory Road",
        "1F: a boulder onto the switch at (17,13), then the stairs at (1,1). 2F: a boulder onto the switch at (1,16) opens the way on; the second switch at (9,16) needs the boulder of 3F: push it onto the switch at (3,5) there first, then another one into the hole at (23,15), and it lands on 2F. The way out of 2F is at (29,7). (field_move STRENGTH with a target does the pushing.)", nullptr,
        [](const StoryState& s){ return s.town(9); },
    },
    {
        "Get ready for the Elite Four",
        "Indigo Plateau Lobby: heal, sell what you do not need, buy FULL RESTOREs and REVIVEs, save. Five battles without a Pokemon Center between them; between two battles items can be used. A team around level 50 to 55 with good types gets through.", nullptr,
        [](const StoryState& s){ return s.halls_of_fame > 0 || s.happened(Event::BEAT_LORELEIS_ROOM_TRAINER_0); },
    },
    {
        "Lorelei",
        "Ice and Water, up to level 56: Electric, Fighting, Rock (and Grass against her Water Pokemon). Heal with items before you walk on to the next room.", nullptr,
        [](const StoryState& s){ return s.halls_of_fame > 0 || s.happened(Event::BEAT_BRUNOS_ROOM_TRAINER_0) || s.happened(Event::BEAT_LORELEIS_ROOM_TRAINER_0); },
    },
    {
        "Bruno",
        "Fighting Pokemon and two Onix, up to level 58: Psychic and Flying; Water and Grass for the Onix.", nullptr,
        [](const StoryState& s){ return s.halls_of_fame > 0 || s.happened(Event::BEAT_BRUNOS_ROOM_TRAINER_0); },
    },
    {
        "Agatha",
        "Gengar, Haunter, Golbat and Arbok, up to level 60, all part Poison: Psychic and Ground. Normal and Fighting moves do nothing to the Ghosts.", nullptr,
        [](const StoryState& s){ return s.halls_of_fame > 0 || s.happened(Event::BEAT_AGATHAS_ROOM_TRAINER_0); },
    },
    {
        "Lance",
        "Gyarados, Dragonairs, Aerodactyl, Dragonite, up to level 62: Ice for the dragons, Electric for Gyarados and Aerodactyl.", nullptr,
        [](const StoryState& s){ return s.halls_of_fame > 0 || s.happened(Event::BEAT_LANCE); },
    },
    {
        "The Champion",
        "The rival, six Pokemon up to level 65. After it Oak leads you into the Hall of Fame: let the texts and the credits run.", nullptr,
        [](const StoryState& s){ return s.halls_of_fame > 0; },
    },
};

const CartridgePlaces PLACES_RED_BLUE = {
    0x00, 0x01ae,   //  header pointers
    0x03, 0x423d,   //  header banks
    0x03, 0x47be,   //  tilesets
    0x03, 0x48f5, 0x4aea,   //  toggles
    0x03ff, 0x20af,
    0x3abe, 0xd09b,
};
const CartridgePlaces PLACES_YELLOW = {
    0x3f, 0x41f2,
    0x3f, 0x43e4,
    0x03, 0x4558,
    0x03, 0x469b, 0x4892,
    0x0242, 0x1e64,
    0x3aab, 0xd09a,
};

bool contains(const std::vector<uint8_t>& list, uint8_t value){
    return std::find(list.begin(), list.end(), value) != list.end();
}

Addresses make_addresses(Edition edition){
    Addresses ret;
    for (const AddressRow& row : ADDRESSES){
        ret.*row.field = edition == Edition::YELLOW ? row.yellow : row.red_blue;
    }
    return ret;
}

}


const Addresses& addresses(Edition edition){
    static const Addresses RED_BLUE = make_addresses(Edition::RED);
    static const Addresses YELLOW = make_addresses(Edition::YELLOW);
    return edition == Edition::YELLOW ? YELLOW : RED_BLUE;
}
std::vector<AddressName> address_names(Edition edition){
    std::vector<AddressName> ret;
    for (const AddressRow& row : ADDRESSES){
        ret.push_back({row.name, edition == Edition::YELLOW ? row.yellow : row.red_blue});
    }
    return ret;
}
const CartridgePlaces& cartridge_places(Edition edition){
    return edition == Edition::YELLOW ? PLACES_YELLOW : PLACES_RED_BLUE;
}


std::string map_name(uint8_t map){
    return map < std::size(MAP_NAMES) ? MAP_NAMES[map] : "";
}
int machine_move(uint8_t item){
    if (item >= Items::HM01 && item <= Items::HM05){
        return HM_MOVES[item - Items::HM01];
    }
    if (item >= Items::TM01 && item <= Items::TM50){
        return TM_MOVES[item - Items::TM01];
    }
    return 0;
}
bool is_machine(uint8_t item){
    return item >= Items::HM01 && item <= Items::TM50;
}
std::string item_name_in_game(uint8_t item){
    if (is_machine(item)){
        const bool hidden = item < Items::TM01;
        const int number = item - (hidden ? Items::HM01 : Items::TM01) + 1;
        return std::string(hidden ? "HM" : "TM") + (number < 10 ? "0" : "") + std::to_string(number);
    }
    return item < std::size(ITEM_NAMES) ? ITEM_NAMES[item] : "";
}
std::string item_name(uint8_t item){
    std::string ret = item_name_in_game(item);
    if (is_machine(item)){
        ret += " (" + BattleBrain::move_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, machine_move(item)).name + ")";
    }
    return ret;
}
bool is_key_item(uint8_t item){
    return std::find(std::begin(KEY_ITEMS), std::end(KEY_ITEMS), item) != std::end(KEY_ITEMS);
}
int dex_number(uint8_t species){
    return species >= 1 && species <= std::size(DEX_NUMBERS) ? DEX_NUMBERS[species - 1] : 0;
}
std::string person_name(Edition edition, uint8_t picture){
    if (edition == Edition::YELLOW){
        return picture < std::size(SPRITE_NAMES_YELLOW) ? SPRITE_NAMES_YELLOW[picture] : "somebody";
    }
    return picture < std::size(SPRITE_NAMES_RED) ? SPRITE_NAMES_RED[picture] : "somebody";
}
bool is_item_ball(Edition edition, uint8_t picture){
    return picture == (edition == Edition::YELLOW ? 0x47 : 0x3d);
}
bool is_boulder(Edition edition, uint8_t picture){
    return picture == (edition == Edition::YELLOW ? 0x49 : 0x3f);
}
bool is_snorlax(Edition edition, uint8_t picture){
    return picture == (edition == Edition::YELLOW ? 0x4d : 0x43);
}
std::string trainer_name(uint8_t trainer_class){
    return trainer_class < std::size(TRAINER_NAMES) ? TRAINER_NAMES[trainer_class] : "a trainer";
}
std::string badge_name(int badge){
    static const char* const NAMES[] = {"Boulder", "Cascade", "Thunder", "Rainbow", "Soul", "Marsh", "Volcano", "Earth"};
    return badge >= 0 && badge < (int)std::size(NAMES) ? NAMES[badge] : "";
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


const TilesetRow* tileset(uint8_t number){
    return number < std::size(TILESETS) ? &TILESETS[number] : nullptr;
}
bool is_water(uint8_t tileset, uint8_t tile){
    if (std::find(std::begin(WATER_TILESETS), std::end(WATER_TILESETS), tileset) == std::end(WATER_TILESETS)){
        return false;
    }
    return tile == 0x14 || (tileset != Tilesets::SHIP_PORT && (tile == 0x32 || tile == 0x48));
}
bool is_cut_tree(uint8_t tileset, uint8_t tile){
    return (tileset == Tilesets::OVERWORLD && tile == 0x3d) || (tileset == Tilesets::GYM && tile == 0x50);
}
bool is_ledge(uint8_t tileset, Step step, uint8_t standing, uint8_t ahead){
    if (tileset != Tilesets::OVERWORLD){
        return false;
    }
    for (const LedgeRow& row : LEDGES){
        if (row.step == step && row.standing == standing && row.ahead == ahead){
            return true;
        }
    }
    return false;
}
bool not_level(uint8_t tileset, uint8_t standing, uint8_t ahead, bool on_water){
    const auto matches = [&](const TilePairRow& row){
        return row.tileset == tileset && (
            (row.first == standing && row.second == ahead) || (row.second == standing && row.first == ahead)
        );
    };
    return on_water ?
        std::any_of(std::begin(PAIRS_ON_WATER), std::end(PAIRS_ON_WATER), matches) :
        std::any_of(std::begin(PAIRS_ON_LAND), std::end(PAIRS_ON_LAND), matches);
}
bool is_way_out(Step step, uint8_t ahead){
    for (const CarpetRow& row : CARPETS){
        if (row.step == step){
            return contains(row.tiles, ahead);
        }
    }
    return false;
}
bool carried_off(uint8_t map, Tile tile, Tile& end){
    for (const SpinnerRow& row : SPINNERS){
        if (row.map == map && row.x == tile.x && row.y == tile.y){
            end = Tile{row.end_x, row.end_y};
            return true;
        }
    }
    return false;
}
bool is_hole(uint8_t map, Tile tile){
    static const uint8_t HOLES[][3] = {
        {0xc0, 17, 6}, {0xc0, 24, 6},                           //  Seafoam Islands 1F
        {0x9f, 18, 6}, {0x9f, 23, 6},                           //  B1F
        {0xa0, 19, 6}, {0xa0, 22, 6},                           //  B2F
        {0xa1, 3, 16}, {0xa1, 6, 16},                           //  B3F
        {Maps::VICTORY_ROAD_3F, 23, 15},
        {0xd7, 16, 14}, {0xd7, 17, 14}, {0xd7, 19, 14},         //  Pokemon Mansion 3F
    };
    for (const uint8_t (&hole)[3] : HOLES){
        if (hole[0] == map && hole[1] == tile.x && hole[2] == tile.y){
            return true;
        }
    }
    return false;
}


uint16_t event_number(Edition edition, Event event){
    for (const EventRow& row : EVENTS){
        if (row.event == event){
            return edition == Edition::YELLOW ? row.yellow : row.red_blue;
        }
    }
    return 0;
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
