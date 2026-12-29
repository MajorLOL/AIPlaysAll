/*  Pokemon Legends: Arceus - AutoStory, what the story is
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Written for this program, after the missions as the walkthroughs of Serebii
 *  and Bulbapedia tell them and as recordings of the game show them. The places
 *  are measured on the maps of the five regions.
 *
 */

#include <algorithm>
#include <cctype>
#include "Common/Cpp/Exceptions.h"
#include "PokemonLA_AutoStoryData.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{
namespace AutoStoryData{


const char* area_name(Area area){
    switch (area){
    case Area::VILLAGE:     return "Jubilife Village";
    case Area::FIELDLANDS:  return "Obsidian Fieldlands";
    case Area::MIRELANDS:   return "Crimson Mirelands";
    case Area::COASTLANDS:  return "Cobalt Coastlands";
    case Area::HIGHLANDS:   return "Coronet Highlands";
    case Area::ICELANDS:    return "Alabaster Icelands";
    case Area::ELSEWHERE:   return "Hisui";
    }
    return "Hisui";
}


const std::vector<Place>& all_places(){
    static const std::vector<Place> PLACES = {
        //  The village: the mark of the mission leads there.
        {"VILLAGE",         "Jubilife Village",             Area::VILLAGE,      {},             "village-frontgate"},
        {"GALAXY_HALL",     "Galaxy Hall",                  Area::VILLAGE,      {},             "village-galaxyhall"},
        {"TRAINING",        "the training grounds",         Area::VILLAGE,      {},             "village-traininggrounds"},

        {"FIELDLANDS_CAMP", "Fieldlands Camp",              Area::FIELDLANDS,   {815, 176},     "fieldlands-fieldlands"},
        {"ASPIRATION_HILL", "Aspiration Hill",              Area::FIELDLANDS,   {830, 262},     nullptr},
        {"HORSESHOE",       "Horseshoe Plains",             Area::FIELDLANDS,   {965, 250},     nullptr},
        {"DEERTRACK_PATH",  "Deertrack Path",               Area::FIELDLANDS,   {935, 402},     nullptr},
        {"DEERTRACK",       "Deertrack Heights",            Area::FIELDLANDS,   {1010, 455},    nullptr},
        {"HEIGHTS_CAMP",    "Heights Camp",                 Area::FIELDLANDS,   {1045, 528},    "fieldlands-heights"},
        {"WORN_BRIDGE",     "the Worn Bridge",              Area::FIELDLANDS,   {1130, 350},    nullptr},
        {"PANTRY",          "Nature's Pantry",              Area::FIELDLANDS,   {1040, 640},    nullptr},
        {"DAM",             "Tidewater Dam",                Area::FIELDLANDS,   {1100, 740},    nullptr},
        {"HEARTWOOD",       "the Heartwood",                Area::FIELDLANDS,   {1230, 800},    nullptr},
        {"GRANDTREE",       "Grandtree Arena",              Area::FIELDLANDS,   {1300, 835},    "fieldlands-arena"},
        {"LAKE_VERITY",     "Lake Verity",                  Area::FIELDLANDS,   {625, 467},     nullptr},

        {"MIRELANDS_CAMP",  "Mirelands Camp",               Area::MIRELANDS,    {711, 452},     "mirelands-mirelands"},
        {"SOLACEON",        "the Solaceon Ruins",           Area::MIRELANDS,    {825, 437},     nullptr},
        {"GOLDEN_LOWLANDS", "the Golden Lowlands",          Area::MIRELANDS,    {690, 540},     nullptr},
        {"BOGBOUND_CAMP",   "Bogbound Camp",                Area::MIRELANDS,    {1068, 707},    "mirelands-bogboung"},
        {"SLUDGE_MOUND",    "Sludge Mound",                 Area::MIRELANDS,    {972, 782},     nullptr},
        {"SCARLET_BOG",     "the Scarlet Bog",              Area::MIRELANDS,    {912, 585},     nullptr},
        {"DIAMOND",         "the Diamond Settlement",       Area::MIRELANDS,    {1040, 370},    "mirelands-settlement"},
        {"BRAVA",           "Brava Arena",                  Area::MIRELANDS,    {822, 167},     "mirelands-arena"},
        {"SHROUDED_RUINS",  "the Shrouded Ruins",           Area::MIRELANDS,    {940, 212},     nullptr},
        {"LAKE_VALOR",      "Lake Valor",                   Area::MIRELANDS,    {1180, 322},    nullptr},

        {"BEACHSIDE_CAMP",  "Beachside Camp",               Area::COASTLANDS,   {557, 625},     "coastlands-beachside"},
        {"GINKGO",          "Ginkgo Landing",               Area::COASTLANDS,   {670, 670},     nullptr},
        {"AIPOM_HILL",      "Aipom Hill",                   Area::COASTLANDS,   {682, 802},     nullptr},
        {"VEILSTONE_CAPE",  "the end of the Veilstone Cape", Area::COASTLANDS,  {1160, 422},    nullptr},
        {"COASTLANDS_CAMP", "Coastlands Camp",              Area::COASTLANDS,   {1251, 770},    "coastlands-coastlands"},
        {"DEADWOOD",        "the Deadwood Haunt",           Area::COASTLANDS,   {1050, 827},    nullptr},
        {"FIRESPIT",        "Firespit Island",              Area::COASTLANDS,   {1190, 255},    nullptr},
        {"MOLTEN",          "Molten Arena",                 Area::COASTLANDS,   {1300, 158},    "coastlands-arena"},

        {"HIGHLANDS_CAMP",  "Highlands Camp",               Area::HIGHLANDS,    {1314, 881},    "highlands-highlands"},
        {"WAYWARD_CAVE",    "the Wayward Cave",             Area::HIGHLANDS,    {1175, 827},    nullptr},
        {"QUARRY",          "the Ancient Quarry",           Area::HIGHLANDS,    {907, 822},     nullptr},
        {"MOUNTAIN_CAMP",   "Mountain Camp",                Area::HIGHLANDS,    {1243, 672},    "highlands-mountain"},
        {"CLAMBERCLAW",     "the Clamberclaw Cliffs",       Area::HIGHLANDS,    {1112, 528},    nullptr},
        {"PRIMEVAL_GROTTO", "the Primeval Grotto",          Area::HIGHLANDS,    {850, 592},     nullptr},
        {"SUMMIT_CAMP",     "Summit Camp",                  Area::HIGHLANDS,    {672, 478},     "highlands-summit"},
        {"MOONVIEW",        "Moonview Arena",               Area::HIGHLANDS,    {640, 478},     "highlands-arena"},
        {"STONE_PORTAL",    "the Stone Portal",             Area::HIGHLANDS,    {835, 333},     nullptr},

        {"SNOWFIELDS_CAMP", "Snowfields Camp",              Area::ICELANDS,     {986, 870},     "icelands-icelands"},
        {"BONECHILL",       "the Bonechill Wastes",         Area::ICELANDS,     {940, 700},     nullptr},
        {"LEGACY",          "Avalugg's Legacy",             Area::ICELANDS,     {925, 485},     nullptr},
        {"ICEPEAK_CAMP",    "Icepeak Camp",                 Area::ICELANDS,     {896, 363},     "icelands-icepeak"},
        {"PEARL",           "the Pearl Settlement",         Area::ICELANDS,     {1123, 257},    "icelands-settlement"},
        {"SNOWPOINT",       "Snowpoint Temple",             Area::ICELANDS,     {1130, 100},    nullptr},
        {"ICEPEAK_ARENA",   "Icepeak Arena",                Area::ICELANDS,     {687, 553},     "icelands-arena"},
        {"LAKE_ACUITY",     "Lake Acuity",                  Area::ICELANDS,     {940, 167},     nullptr},

        {"RETREAT",         "the Ancient Retreat",          Area::ELSEWHERE,    {},             "retreat"},
    };
    return PLACES;
}
const Place& place_of(std::string_view id){
    for (const Place& place : all_places()){
        if (id == place.id){
            return place;
        }
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "No such place in the story: " + std::string(id));
}


const std::vector<Mission>& all_missions(){
    static const std::vector<Mission> MISSIONS = {
        {1,     "In an Unfamiliar Land"},
        {2,     "The Galaxy Team's Entry Trial"},
        {3,     "The Basics of Crafting"},
        {4,     "Getting to Work on Research Tasks"},
        {5,     "A Request from Mai"},
        {6,     "Summoned by Commander Kamado"},
        {7,     "The Frenzy of the Lord of the Woods"},
        {8,     "Arezu's Predicament"},
        {9,     "A New Mission"},
        {10,    "The Lordless Island"},
        {11,    "Scaling Perilous Heights"},
        {12,    "The Slumbering Lord of the Tundra"},
        {13,    "Disaster Looming"},
        {14,    "The Trial of Lake Verity"},
        {15,    "The Trial of Lake Valor"},
        {16,    "The Trial of Lake Acuity"},
        {17,    "Atop Mount Coronet"},
        {18,    "The Counterpart"},
    };
    return MISSIONS;
}


const std::vector<Segment>& all_segments(){
    using enum StepType;
    static const std::vector<Segment> SEGMENTS = {
        //
        //  1: In an Unfamiliar Land
        //
        {"M01_01_BEACH", "Prelude Beach", 1, {
            {FOLLOW,    "Professor Laventon on the beach",          "", "", 2, ""},
            {CATCH,     "The three runaway Pokemon on the beach",   "", "", 3, "catch+runaway|catch+three|catch+pokemon"},
            {FOLLOW,    "With the professor to Jubilife Village",   "VILLAGE", "", 3, "professor|laventon"},
        }},
        {"M01_02_VILLAGE", "Jubilife Village", 1, {
            {FOLLOW,    "To the Wallflower",                        "VILLAGE", "", 3, "wallflower|canteen"},
            {FOLLOW,    "To the quarters, and the first night",     "VILLAGE", "", 3, "quarters|futon|sleep"},
            {FOLLOW,    "To Captain Cyllene, about a trial",        "GALAXY_HALL", "", 2, "headquarters|trial+cyllene"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  2: The Galaxy Team's Entry Trial
        //
        {"M02_01_STARTER", "The first partner", 2, {
            {FOLLOW,    "To Captain Cyllene",                       "GALAXY_HALL", "", 2, "cyllene|captain"},
            {STARTER,   "Choose the starter from Professor Laventon", "GALAXY_HALL", "", 0, "choose+partner|first+partner"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M02_02_TRIAL", "The trial in the Obsidian Fieldlands", 2, {
            {FOLLOW,    "Volo at the front gate, and to the Fieldlands", "FIELDLANDS_CAMP", "", 2, "depart|front+gate"},
            {CATCH,     "Catch a Bidoof",                           "FIELDLANDS_CAMP", "Bidoof", 1, "bidoof"},
            {FOLLOW,    "Tell what was caught",                     "FIELDLANDS_CAMP", "", 1, ""},
            {CATCH,     "Catch a Starly",                           "FIELDLANDS_CAMP", "Starly", 1, "starly"},
            {FOLLOW,    "Tell what was caught",                     "FIELDLANDS_CAMP", "", 1, ""},
            {CATCH,     "Catch a Shinx",                            "FIELDLANDS_CAMP", "Shinx", 1, "shinx"},
            {FOLLOW,    "Tell what was caught",                     "FIELDLANDS_CAMP", "", 1, ""},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M02_03_SURVEY_CORPS", "Into the Survey Corps", 2, {
            {FOLLOW,    "Report to Captain Cyllene",                "GALAXY_HALL", "", 1, "report+cyllene"},
            {SPECIAL,   "Put on the uniform",                       "GALAXY_HALL", "MIRROR", 1, "mirror|uniform"},
            {FOLLOW,    "Commander Kamado on the third floor",      "GALAXY_HALL", "", 2, "kamado|third+floor"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  3: The Basics of Crafting
        //
        {"M03_01_CRAFTING", "The craftworks", 3, {
            {FOLLOW,    "To the craftworks",                        "VILLAGE", "", 2, "craftworks"},
            {SPECIAL,   "Craft Poke Balls",                         "VILLAGE", "CRAFT", 5, "workbench|make+ball|craft+ball"},
            {FOLLOW,    "The Pokedex",                              "VILLAGE", "", 2, ""},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  4: Getting to Work on Research Tasks
        //
        {"M04_01_TASKS", "Research tasks", 4, {
            {TRAVEL,    "To the Fieldlands",                        "FIELDLANDS_CAMP", "", 0, "fieldlands"},
            {FOLLOW,    "Research on Aspiration Hill",              "ASPIRATION_HILL", "", 2, "follow|tips"},
            {CATCH,     "Catch a Starly without being seen",        "ASPIRATION_HILL", "Starly", 1, "starly"},
            {FOLLOW,    "On to Horseshoe Plains",                   "HORSESHOE", "", 2, ""},
            {CATCH,     "Battle and catch a Buizel",                "HORSESHOE", "Buizel", 1, "buizel"},
            {FOLLOW,    "Tell what was caught",                     "HORSESHOE", "", 1, ""},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M04_02_FIRST_STAR", "The first star", 4, {
            {RANK,      "Research for the first star",              "FIELDLANDS_CAMP", "", 1, "points+!cyllene|research+!cyllene|report+laventon"},
            {FOLLOW,    "To Captain Cyllene for the star",           "GALAXY_HALL", "", 1, "enough+points|cyllene+rank"},
            {FOLLOW,    "Dinner at the Wallflower, and to bed",     "VILLAGE", "", 3, "wallflower|quarters|rest"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  5: A Request from Mai
        //
        {"M05_01_MAI", "Mai of the Diamond Clan", 5, {
            {FOLLOW,    "A battle at the training grounds",         "TRAINING", "", 1, "training+grounds"},
            {TRAIN,     "Train for Mai and the alpha Kricketune",   "FIELDLANDS_CAMP", "", 13, ""},
            {BALLS,     "Balls for the way",                        "", "", 30, ""},
            {FOLLOW,    "To Mai in the Fieldlands",                 "DEERTRACK_PATH", "", 2, "meet+mai|mai+diamond"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M05_02_WYRDEER", "Wyrdeer", 5, {
            {FOLLOW,    "The alpha Kricketune and Wyrdeer",         "DEERTRACK", "", 3, "kricketune|wyrdeer|deertrack"},
            {FOLLOW,    "Report",                                   "VILLAGE", "", 2, "report|return"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  6: Summoned by Commander Kamado
        //
        {"M06_01_SUMMONED", "Adaman and Irida", 6, {
            {FOLLOW,    "To Commander Kamado",                      "GALAXY_HALL", "", 3, "kamado|office"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  7: The Frenzy of the Lord of the Woods
        //
        {"M07_01_HEARTWOOD", "Through the Heartwood", 7, {
            {FOLLOW,    "To Captain Cyllene",                       "GALAXY_HALL", "", 1, "cyllene|captain"},
            {TRAIN,     "Train for Lian and Irida",                 "FIELDLANDS_CAMP", "", 19, ""},
            {TRAVEL,    "To Heights Camp",                          "HEIGHTS_CAMP", "", 0, ""},
            {FOLLOW,    "Over the dam to Lian at Grandtree Arena",  "GRANDTREE", "", 3, "lian+!irida|heartwood|grandtree+!irida"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M07_02_FLUTE", "The Celestica Flute", 7, {
            {FOLLOW,    "To Professor Laventon",                    "GALAXY_HALL", "", 2, "laventon|balms|teatime"},
            {TRAVEL,    "To Heights Camp",                          "HEIGHTS_CAMP", "", 0, ""},
            {FOLLOW,    "The flute, and the first ride on Wyrdeer", "HEIGHTS_CAMP", "", 2, "flute|wyrdeer|heights+camp"},
            {FOLLOW,    "Irida at Grandtree Arena",                 "GRANDTREE", "", 2, "irida|grandtree"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M07_03_KLEAVOR", "The noble Kleavor", 7, {
            {REST,      "Rest before the noble",                    "FIELDLANDS_CAMP", "", 0, ""},
            {BALLS,     "Balls for the battle",                     "", "", 15, ""},
            {SAVE,      "Save", "", "", 0, ""},
            {NOBLE,     "Kleavor",                                  "GRANDTREE", "Kleavor", 0, "quell|kleavor|lord"},
            {FOLLOW,    "Report to Commander Kamado",               "GALAXY_HALL", "", 2, "report|kamado"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  8: Arezu's Predicament
        //
        {"M08_01_SECOND_STAR", "The second star", 8, {
            {FOLLOW,    "Kamado, and the Crimson Mirelands",        "VILLAGE", "", 4, "kamado|wallflower"},
            {RANK,      "Research for the second star",             "FIELDLANDS_CAMP", "", 2, "rank+!enough|star+!enough|survey+corps+!enough"},
            {FOLLOW,    "To Captain Cyllene for the star",           "GALAXY_HALL", "", 1, "enough+points|cyllene+rank"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M08_02_CALABA", "Calaba and Coin", 8, {
            {FOLLOW,    "To Captain Cyllene",                       "GALAXY_HALL", "", 1, "cyllene|captain"},
            {TRAIN,     "Train in the Fieldlands",                  "HEIGHTS_CAMP", "", 24, ""},
            {TRAVEL,    "To the Mirelands",                         "MIRELANDS_CAMP", "", 0, "mirelands"},
            {FOLLOW,    "Calaba at the Solaceon Ruins",             "SOLACEON", "", 3, "calaba|solaceon"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M08_03_URSALUNA", "Ursaluna", 8, {
            {TRAIN,     "Train for Ursaluna",                       "MIRELANDS_CAMP", "", 28, ""},
            {FOLLOW,    "Ursaluna at Sludge Mound",                 "SLUDGE_MOUND", "", 3, "ursaluna|sludge"},
            {FOLLOW,    "Adaman in the village",                    "VILLAGE", "", 2, "adaman|return"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M08_04_AREZU", "The search for Arezu", 8, {
            {TRAVEL,    "To Bogbound Camp",                         "BOGBOUND_CAMP", "", 0, ""},
            {FOLLOW,    "On Ursaluna along the trail to Arezu",     "SCARLET_BOG", "", 3, "arezu|trail|scarlet"},
            {TRAIN,     "Train for Lilligant",                      "MIRELANDS_CAMP", "", 31, ""},
            {FOLLOW,    "To Brava Arena",                           "BRAVA", "", 2, "brava|lilligant"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M08_05_LILLIGANT", "The noble Lilligant", 8, {
            {REST,      "Rest before the noble",                    "MIRELANDS_CAMP", "", 0, ""},
            {SAVE,      "Save", "", "", 0, ""},
            {NOBLE,     "Lilligant",                                "BRAVA", "Lilligant", 0, "quell|lilligant|lady"},
            {FOLLOW,    "Report to Commander Kamado",               "GALAXY_HALL", "", 2, "report|kamado"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  9: A New Mission
        //
        {"M09_01_NEW_MISSION", "The Cobalt Coastlands", 9, {
            {FOLLOW,    "Prelude Beach, and Kamado's office",       "VILLAGE", "", 4, "beach|kamado"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  10: The Lordless Island
        //
        {"M10_01_THIRD_STAR", "The third star", 10, {
            {RANK,      "Research for the third star",              "MIRELANDS_CAMP", "", 3, "rank+!enough|star+!enough|survey+corps+!enough"},
            {FOLLOW,    "To Captain Cyllene for the star",           "GALAXY_HALL", "", 1, "enough+points|cyllene+rank"},
            {TRAIN,     "Train for Irida",                          "BOGBOUND_CAMP", "", 33, ""},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M10_02_PALINA", "Irida and Palina", 10, {
            {TRAVEL,    "To the Coastlands",                        "BEACHSIDE_CAMP", "", 0, "coastlands"},
            {FOLLOW,    "Irida's battle",                           "BEACHSIDE_CAMP", "", 1, "irida"},
            {FOLLOW,    "Palina on the Veilstone Cape",             "VEILSTONE_CAPE", "", 3, "palina|veilstone"},
            {FOLLOW,    "Iscan on Aipom Hill",                      "AIPOM_HILL", "", 2, "iscan|aipom"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M10_03_DUSCLOPS", "A Dusclops for Iscan", 10, {
            {REST,      "Until the evening",                        "COASTLANDS_CAMP", "NIGHT", 0, ""},
            {CATCH,     "Catch a Dusclops",                         "DEADWOOD", "Dusclops", 1, "dusclops"},
            {FOLLOW,    "Iscan, and Basculegion at Ginkgo Landing", "GINKGO", "", 3, "iscan|ginkgo|basculegion"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M10_04_FIRESPIT", "Firespit Island", 10, {
            {TRAIN,     "Train for the Miss Fortunes",              "COASTLANDS_CAMP", "", 38, ""},
            {FOLLOW,    "Over the sea to the Miss Fortunes",        "FIRESPIT", "", 3, "firespit|bandits|growlithe"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M10_05_ARCANINE", "The noble Arcanine", 10, {
            {REST,      "Rest before the noble",                    "BEACHSIDE_CAMP", "", 0, ""},
            {SAVE,      "Save", "", "", 0, ""},
            {NOBLE,     "Arcanine",                                 "MOLTEN", "Arcanine", 0, "quell|arcanine|lord"},
            {FOLLOW,    "Report to Commander Kamado",               "GALAXY_HALL", "", 2, "report|kamado"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  11: Scaling Perilous Heights
        //
        {"M11_01_FOURTH_STAR", "The fourth star", 11, {
            {FOLLOW,    "Adaman's battle, and Kamado's office",     "VILLAGE", "", 2, "adaman|kamado"},
            {RANK,      "Research for the fourth star",             "COASTLANDS_CAMP", "", 4, "rank+!enough|star+!enough|survey+corps+!enough"},
            {FOLLOW,    "To Captain Cyllene for the star",           "GALAXY_HALL", "", 1, "enough+points|cyllene+rank"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M11_02_WAYWARD_CAVE", "Ingo and the Wayward Cave", 11, {
            {FOLLOW,    "Ingo at the training grounds",             "TRAINING", "", 1, "ingo|training"},
            {TRAVEL,    "To the Highlands",                         "HIGHLANDS_CAMP", "", 0, "highlands"},
            {FOLLOW,    "Behind Ingo through the Wayward Cave",     "WAYWARD_CAVE", "", 3, "ingo|wayward|cave"},
            {FOLLOW,    "Melli at the Ancient Quarry",              "QUARRY", "", 3, "melli|quarry"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M11_03_SNEASLER", "Sneasler", 11, {
            {TRAIN,     "Train for Ingo and Melli",                 "HIGHLANDS_CAMP", "", 45, ""},
            {FOLLOW,    "Ingo on the Clamberclaw Cliffs",           "CLAMBERCLAW", "", 3, "ingo|clamberclaw|sneasler"},
            {FOLLOW,    "Up the cliffs to Melli at Moonview Arena", "MOONVIEW", "", 3, "melli|moonview"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M11_04_ELECTRODE", "The noble Electrode", 11, {
            {REST,      "Rest before the noble",                    "SUMMIT_CAMP", "", 0, ""},
            {SAVE,      "Save", "", "", 0, ""},
            {NOBLE,     "Electrode",                                "MOONVIEW", "Electrode", 0, "quell|electrode|lord"},
            {FOLLOW,    "Report to Commander Kamado",               "GALAXY_HALL", "", 2, "report|kamado"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  12: The Slumbering Lord of the Tundra
        //
        {"M12_01_FIFTH_STAR", "The fifth star", 12, {
            {RANK,      "Research for the fifth star",              "HIGHLANDS_CAMP", "", 5, "rank+!enough|star+!enough|survey+corps+!enough"},
            {FOLLOW,    "To Captain Cyllene for the star",           "GALAXY_HALL", "", 1, "enough+points|cyllene+rank"},
            {TRAIN,     "Train for Gaeric",                         "MOUNTAIN_CAMP", "", 51, ""},
            {FOLLOW,    "To Captain Cyllene",                       "GALAXY_HALL", "", 2, "cyllene|captain|kamado"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M12_02_GAERIC", "Gaeric and Sabi", 12, {
            {TRAVEL,    "To the Icelands",                          "SNOWFIELDS_CAMP", "", 0, "icelands"},
            {FOLLOW,    "Gaeric at Avalugg's Legacy",               "LEGACY", "", 3, "gaeric|legacy"},
            {FOLLOW,    "After Sabi to Snowpoint Temple",           "SNOWPOINT", "", 4, "sabi|snowpoint|temple"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M12_03_TEMPLE", "Snowpoint Temple", 12, {
            {SPECIAL,   "The three doors of the temple",            "SNOWPOINT", "TEMPLE", 3, "door|statue|temple"},
            {FOLLOW,    "Sabi's battle, and Braviary",              "SNOWPOINT", "", 2, "sabi|braviary"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M12_04_ETERNAL_ICE", "Eternal Ice", 12, {
            {SPECIAL,   "On Braviary to the top of Avalugg's Legacy", "LEGACY", "ETERNAL_ICE", 1, "eternal|ice+legacy"},
            {FOLLOW,    "Gaeric at Icepeak Arena",                  "ICEPEAK_ARENA", "", 2, "gaeric|icepeak"},
            {TRAIN,     "Train for Avalugg",                        "ICEPEAK_CAMP", "", 57, ""},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M12_05_AVALUGG", "The noble Avalugg", 12, {
            {REST,      "Rest before the noble",                    "ICEPEAK_CAMP", "", 0, ""},
            {SAVE,      "Save", "", "", 0, ""},
            {NOBLE,     "Avalugg",                                  "ICEPEAK_ARENA", "Avalugg", 0, "quell|avalugg|lord"},
            {FOLLOW,    "Report to Commander Kamado",               "GALAXY_HALL", "", 2, "report|kamado"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  13: Disaster Looming
        //
        {"M13_01_BANISHED", "Banished", 13, {
            {FOLLOW,    "Kamado, the Wallflower, and the red sky",  "VILLAGE", "", 5, "kamado|wallflower|quarters"},
            {FOLLOW,    "Out of the village",                       "FIELDLANDS_CAMP", "", 1, "leave"},
            {FOLLOW,    "Lian at Grandtree Arena",                  "GRANDTREE", "", 1, "lian|grandtree"},
            {FOLLOW,    "Mai at the Worn Bridge",                   "WORN_BRIDGE", "", 2, "mai|worn+bridge"},
            {FOLLOW,    "With Volo to the Ancient Retreat",         "RETREAT", "", 2, "volo|cogita|retreat"},
            {SPECIAL,   "Choose Adaman or Irida",                   "RETREAT", "CLAN", 1, "adaman+irida|choose"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  14, 15, 16: the lakes, in the order the player likes
        //
        {"M14_01_VERITY", "The trial of Lake Verity", 14, {
            {TRAIN,     "Train for the alphas of the lakes",        "ICEPEAK_CAMP", "", 60, ""},
            {TRAVEL,    "To the Fieldlands",                        "FIELDLANDS_CAMP", "", 0, "fieldlands"},
            {SPECIAL,   "Goodra, and the questions of Mesprit",     "LAKE_VERITY", "MESPRIT", 2, "verity|mesprit"},
            {FOLLOW,    "Back to Cogita",                           "RETREAT", "", 1, "cogita|retreat"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M15_01_VALOR", "The trial of Lake Valor", 15, {
            {TRAVEL,    "To the Mirelands",                         "DIAMOND", "", 0, "mirelands"},
            {SPECIAL,   "Overqwil, and the trial of Azelf",         "LAKE_VALOR", "AZELF", 2, "valor|azelf"},
            {FOLLOW,    "Back to Cogita",                           "RETREAT", "", 1, "cogita|retreat"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M16_01_ACUITY", "The trial of Lake Acuity", 16, {
            {TRAVEL,    "To the Icelands",                          "ICEPEAK_CAMP", "", 0, "icelands"},
            {SPECIAL,   "Zoroark, and the question of Uxie",        "LAKE_ACUITY", "UXIE", 2, "acuity|uxie"},
            {FOLLOW,    "Back to Cogita",                           "RETREAT", "", 1, "cogita|retreat"},
            {FOLLOW,    "The Red Chain at the Shrouded Ruins",      "SHROUDED_RUINS", "", 2, "shrouded|red+chain"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  17: Atop Mount Coronet
        //
        {"M17_01_CORONET", "Up Mount Coronet", 17, {
            {FOLLOW,    "Captain Cyllene in the village",           "VILLAGE", "", 2, "cyllene|village"},
            {TRAIN,     "Train for Beni and Kamado",                "ICEPEAK_CAMP", "", 64, ""},
            {BALLS,     "Balls for the end",                        "", "", 30, ""},
            {REST,      "Rest at Summit Camp",                      "SUMMIT_CAMP", "", 0, ""},
            {SAVE,      "Save", "", "", 0, ""},
            {FOLLOW,    "Beni at the Stone Portal",                 "STONE_PORTAL", "", 3, "coronet|temple|portal|beni"},
            {FOLLOW,    "Commander Kamado",                         "STONE_PORTAL", "", 2, "kamado"},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M17_02_FIRST_DRAGON", "At the Temple of Sinnoh", 17, {
            {FOLLOW,    "To the top",                               "STONE_PORTAL", "", 2, "temple|sinnoh"},
            {SPECIAL,   "Catch the first of Dialga and Palkia",     "", "DRAGON", 1, "catch|dialga|palkia"},
            {SAVE,      "Save", "", "", 0, ""},
        }},

        //
        //  18: The Counterpart
        //
        {"M18_01_ORIGIN_BALL", "The Origin Ball", 18, {
            {FOLLOW,    "Professor Laventon and the plates",        "VILLAGE", "", 2, "laventon|cyllene|plate"},
            {TRAVEL,    "To Mountain Camp",                         "MOUNTAIN_CAMP", "", 0, "highlands"},
            {FOLLOW,    "Charm at the Primeval Grotto",             "PRIMEVAL_GROTTO", "", 3, "grotto|primeval|mineral"},
            {FOLLOW,    "The Origin Ball",                          "VILLAGE", "", 2, "origin|craft"},
            {TRAIN,     "Train for the last battle",                "ICEPEAK_CAMP", "", 66, ""},
            {SAVE,      "Save", "", "", 0, ""},
        }},
        {"M18_02_COUNTERPART", "The other dragon, and the credits", 18, {
            {REST,      "Rest at Summit Camp",                      "SUMMIT_CAMP", "", 0, ""},
            {SAVE,      "Save", "", "", 0, ""},
            {FOLLOW,    "To the Temple of Sinnoh",                  "STONE_PORTAL", "", 2, "temple|sinnoh|coronet"},
            {NOBLE,     "The other dragon in its Origin Forme",     "", "Origin", 0, "quell|origin|dialga|palkia"},
            {SPECIAL,   "The Origin Ball, and the credits",         "", "CREDITS", 1, ""},
        }},
    };
    return SEGMENTS;
}



//
//  The words of the game.
//

namespace{

//  Small letters, with a space for all that is no letter.
std::string plain(const std::string& text){
    std::string ret;
    for (size_t c = 0; c < text.size(); c++){
        const unsigned char x = (unsigned char)text[c];
        if (std::isalpha(x) && x < 128){
            ret += (char)std::tolower(x);
        }else if (x == 0xc3 && c + 1 < text.size()){
            ret += 'e';     //  "Poke"
            c++;
        }else if (x == '\'' || x == 0xe2){
            //  "Kamado's", and the same with a curved mark.
            c += x == 0xe2 && c + 2 < text.size() ? 2 : 0;
        }else if (!ret.empty() && ret.back() != ' '){
            ret += ' ';
        }
    }
    while (!ret.empty() && ret.back() == ' '){
        ret.pop_back();
    }
    return ret;
}

//  How many letters have to change to make "a" from "b".
size_t letters_off(const std::string& a, const std::string& b){
    std::vector<size_t> row(b.size() + 1);
    for (size_t c = 0; c <= b.size(); c++){
        row[c] = c;
    }
    for (size_t r = 1; r <= a.size(); r++){
        size_t corner = row[0];
        row[0] = r;
        for (size_t c = 1; c <= b.size(); c++){
            const size_t change = corner + (a[r - 1] == b[c - 1] ? 0 : 1);
            corner = row[c];
            row[c] = std::min({change, row[c] + 1, row[c - 1] + 1});
        }
    }
    return row[b.size()];
}

std::vector<std::string> split(const std::string& text, char at){
    std::vector<std::string> parts;
    size_t start = 0;
    while (true){
        const size_t end = text.find(at, start);
        parts.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos){
            return parts;
        }
        start = end + 1;
    }
}

bool has_word(const std::vector<std::string>& words, const std::string& wanted){
    const size_t most = wanted.size() >= 8 ? 2 : wanted.size() >= 5 ? 1 : 0;
    for (const std::string& word : words){
        if (letters_off(word, wanted) <= most || word == wanted + "s"){
            return true;
        }
    }
    return false;
}

}


bool says_words(const std::string& read, const char* when){
    const std::string wanted = when;
    if (wanted.empty()){
        return false;
    }
    const std::vector<std::string> words = split(plain(read), ' ');
    for (const std::string& choice : split(wanted, '|')){
        bool all = true;
        for (const std::string& word : split(choice, '+')){
            all &= word[0] == '!' ? !has_word(words, word.substr(1)) : has_word(words, word);
        }
        if (all){
            return true;
        }
    }
    return false;
}

int mission_of(const std::string& title){
    const std::string read = plain(title);
    if (read.size() < 6){
        return 0;
    }
    int found = 0;
    size_t least = read.size();
    for (const Mission& mission : all_missions()){
        const std::string wanted = plain(mission.title);
        const size_t off = letters_off(read, wanted);
        if (off * 4 <= wanted.size() && off < least){
            least = off;
            found = mission.number;
        }
    }
    return found;
}

size_t segment_of_mission(int mission){
    const std::vector<Segment>& segments = all_segments();
    for (size_t c = 0; c < segments.size(); c++){
        if (segments[c].mission == mission){
            return c;
        }
    }
    return segments.size();
}

Position find_position(const Position& from, const std::string& title, const std::string& objective){
    const std::vector<Segment>& segments = all_segments();
    Position ret = from;
    const int mission = mission_of(title);
    if (mission == 0){
        return ret;
    }
    const bool same = from.segment < segments.size() && segments[from.segment].mission == mission;
    const size_t first = segment_of_mission(mission);

    //  From here on in this mission, and then what is before it.
    const auto look = [&](size_t segment, size_t step, bool before){
        for (; segment < segments.size() && segments[segment].mission == mission; segment++, step = 0){
            for (; step < segments[segment].steps.size(); step++){
                if (before && segment == from.segment && step >= from.step){
                    return false;
                }
                if (says_words(objective, segments[segment].steps[step].when)){
                    ret = Position{segment, step, true};
                    return true;
                }
            }
        }
        return false;
    };
    if (same){
        if (look(from.segment, from.step, false) || look(first, 0, true)){
            return ret;
        }
        //  The game says something the story does not know: where it was.
        ret.sure = false;
        return ret;
    }
    if (look(first, 0, false)){
        return ret;
    }
    return Position{first, 0, true};
}


}
}
}
}
