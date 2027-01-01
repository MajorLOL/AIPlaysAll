/*  LGPE Story Generator: the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Spec.h"

namespace PokemonAutomation{
namespace LGPEStoryGen{


//  Seconds of the recording that the README names.
const std::vector<WalkSource> WALK_SOURCES = {
    {"Bedroom_ToRival", {{150.0, 152.0}, {156.0, 158.15}}},
    {"Bedroom_ToStairs", {{173.25, 174.4}}},
    {"House_ToDoor", {{176.0, 178.4}}},
    {"Pallet_HouseToRoute1", {{191.4, 195.0}}},
    {"Lab_ToTable", {{283.9, 286.1}}},
    {"Lab_FromTable", {{307.3, 309.1}}},
    {"Lab_ToDoor", {{338.4, 340.0}}},
    {"Pallet_LabToViridianMart", {{359.1, 375.45}, {376.6, 386.3}}},
    {"Lab_ToOak", {{396.2, 398.3}}},
    {"Lab_FromOakToDoor", {{487.4, 488.7}}},
    {"Pallet_LabToGirl", {{490.9, 494.7}}},
    {"Route1_ToForestGate", {{510.6, 522.2}, {562.0, 565.2}, {574.6, 594.4}}},
    {"ForestGateSouth", {{596.4, 598.8}}},
    {"ViridianForest", {{600.8, 603.6}, {637.0, 663.1}, {691.0, 703.3}, {711.1, 713.9}, {828.0, 831.5}, {866.2, 869.8}}},
    {"ForestGateNorth", {{871.4, 873.9}}},
    {"Route2_Grass", {{876.1, 880.6}}},
    {"Route2_ToPewter", {{876.1, 880.6}, {922.2, 926.0}, {999.9, 1005.3}, {1005.5, 1006.0}, {1008.9, 1011.5}}},
    {"Pewter_ToGym", {{1024.9, 1035.9}}},
    {"PewterGym_ToBrock", {{1055.3, 1061.2}}},
    {"PewterGym_FromBrock", {{1133.2, 1138.6}}},
    {"Pewter_ToRoute4", {{1160.2, 1162.6}, {1034.3, 1030.5}, {1165.5, 1168.3}, {1197.8, 1207.9}, {1211.0, 1219.9}, {1256.0, 1257.9}, {1261.8, 1262.4}, {1332.7, 1346.7}}},
    {"Route4_ToMtMoon", {{1367.8, 1370.3}}},
};

namespace{

Step new_game(const std::string& bedroom){
    return {.type = "NEW_GAME", .label = "The new game: language, look and names", .walk = bedroom};
}
Step options(){
    return {.type = "OPTIONS", .label = "Fast text, no battle effects, battle style Set", .walk = ""};
}
Step walk(const std::string& name, const std::string& end, const std::string& label, int degrees = -1){
    return {.type = "WALK", .label = label, .walk = name, .end = end, .degrees = degrees};
}
//  "next": the walk that starts where the scene leaves the player.
Step scene(const std::string& next, const std::string& label){
    return {.type = "SCENE", .label = label, .walk = next};
}
Step scene_catch(const std::string& next, const std::string& label){
    return {.type = "SCENE_CATCH", .label = label, .walk = next};
}
//  "outside": the walk that starts before the door.
Step heal(const std::string& outside, const std::string& label){
    return {.type = "HEAL", .label = label, .walk = outside};
}
Step catch_wild(const std::string& grass, const std::string& label, const std::string& names, int count){
    return {.type = "CATCH", .label = label, .walk = grass, .text = names, .count = count};
}

}


const std::vector<Chapter> STORY = {
    {"Pallet Town and the Pokedex", {
        {"00.01", "A new game", "the HOME screen, with the game on the first tile and a user without a save of it", {
            new_game("Bedroom_ToRival"),
            options(),
            walk("Bedroom_ToRival", "SCENE", "To the stairs"),
            scene("Bedroom_ToStairs", "The rival comes up"),
            walk("Bedroom_ToStairs", "DOOR", "Down the stairs", 90),
            walk("House_ToDoor", "DOOR", "Out of the house", 180),
            scene("Pallet_HouseToRoute1", "A look at Pallet Town"),
        }},
        {"00.02", "The partner", "Pallet Town, before the house of the player", {
            walk("Pallet_HouseToRoute1", "SCENE", "To Route 1"),
            scene_catch("Lab_ToTable", "Professor Oak, and the first throw: Pikachu or Eevee"),
            walk("Lab_ToTable", "SCENE", "To the table with the balls"),
            scene("Lab_FromTable", "Pikachu or Eevee becomes the partner"),
            walk("Lab_FromTable", "SCENE", "To the door of the lab"),
            scene("Lab_ToDoor", "The Pokedex"),
            walk("Lab_ToDoor", "DOOR", "Out of the lab", 180),
            scene("Pallet_LabToViridianMart", "The rival at the door"),
        }},
    }},
    {"Viridian City and the forest", {
        {"01.01", "Oak's Parcel", "Pallet Town, before the lab", {
            walk("Pallet_LabToViridianMart", "SCENE", "Over Route 1 to the Poke Mart of Viridian City"),
            scene("Lab_ToOak", "The parcel, and back to the lab"),
            walk("Lab_ToOak", "SCENE", "To Professor Oak"),
            scene("Lab_FromOakToDoor", "The parcel for Oak, and the first battle with the rival"),
            walk("Lab_FromOakToDoor", "DOOR", "Out of the lab", 180),
        }},
        {"01.02", "Back to Viridian City", "Pallet Town, before the lab", {
            walk("Pallet_LabToGirl", "SCENE", "Through Pallet Town"),
            scene("Route1_ToForestGate", "Clothes for the partner"),
            walk("Route1_ToForestGate", "DOOR", "Over Route 1, through Viridian City and Route 2 to the forest", 0),
            walk("ForestGateSouth", "DOOR", "Through the gate", 0),
        }},
        {"01.03", "Viridian Forest", "the south end of Viridian Forest", {
            walk("ViridianForest", "DOOR", "Through the forest and its trainers", 0),
            walk("ForestGateNorth", "DOOR", "Through the gate", 0),
        }},
    }},
    {"Pewter City", {
        {"01.04", "A Pokemon for the gym", "Route 2, north of the forest", {
            catch_wild("Route2_Grass", "Catches an Oddish (Let's Go, Pikachu!) or a Bellsprout (Let's Go, Eevee!): "
                "the gym only lets in who has a Grass or Water type", "oddish|bellsprout", 1),
            catch_wild("Route2_Grass", "Catches two more, for the experience", "", 2),
        }},
        {"01.05", "To Pewter City", "Route 2, in the grass north of the forest", {
            walk("Route2_ToPewter", "SCENE", "Into Pewter City"),
            scene("Pewter_ToGym", "The rival at the Pokemon Center"),
        }},
        {"01.06", "Brock", "Pewter City, near the Pokemon Center", {
            walk("Pewter_ToGym", "DOOR", "To the gym", 0),
            scene("PewterGym_ToBrock", "The check at the entrance"),
            walk("PewterGym_ToBrock", "SCENE", "Past the trainers to Brock"),
            scene("PewterGym_FromBrock", "The battle with Brock"),
            walk("PewterGym_FromBrock", "DOOR", "Out of the gym", 180),
            scene("Pewter_ToRoute4", "Blue, before the gym"),
        }, "Boulder"},
    }},
    {"Route 3 and Mt. Moon", {
        {"02.01", "Route 3", "Pewter City, before the gym", {
            walk("Pewter_ToRoute4", "DOOR", "Through Pewter City and over Route 3 to the Pokemon Center at Mt. Moon", 0),
            heal("Route4_ToMtMoon", "The nurse heals the party"),
        }},
    }},
};


}
}
