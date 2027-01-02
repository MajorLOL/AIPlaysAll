/*  LGPE Story Generator: the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Spec.h"

namespace PokemonAutomation{
namespace LGPEStoryGen{


//  Seconds of the recording that the README names. From 100000 on: 100000 and the
//  second of the other recording, for a place where the first one never goes.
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
    {"MtMoon_Entrance", {{1372.1, 1372.7}, {1381.7, 1382.5}}},
    {"MtMoon1F", {{1399.0, 1401.7}, {1438.4, 1441.3}, {1450.0, 1456.4, 4.4, 2.2}, {1464.1, 1464.7, -1.7, -4.0}, {1493.8, 1495.2}, {1677.4, 1680.4}, {1717.8, 1718.4}, {1731.6, 1733.0}}},
    {"MtMoon1F_Room", {{1731.6, 1737.0}}},
    {"MtMoon1F_ToLadder", {{1731.6, 1738.0}, {1800.2, 1802.8}}},
    {"MtMoonB1F", {{1805.0, 1808.0}, {1818.6, 1822.8, 3.6, -2.8}}},
    {"MtMoonB2F", {{1824.4, 1826.4}, {1827.4, 1828.5, 1.0, -1.3}, {1857.4, 1862.0}, {1866.4, 1881.1}, {1915.6, 1919.7}}},
    {"MtMoonB2F_Fossil", {{1970.4, 1971.3}}},
    {"MtMoonB2F_FromFossil", {{1976.2, 1978.1}}},
    {"MtMoonB2F_ToLadder", {{2043.6, 2046.9}}},
    {"MtMoonB1F_ToRoute4", {{2048.4, 2050.2}}},
    {"Route4East_ToGrass", {{2052.0, 2064.0}}},
    {"Route4East_Grass", {{2062.6, 2069.0}}},
    {"Route4East_ToCerulean", {{2062.6, 2071.3}, {2074.8, 2090.2, -0.7, -0.1}}},
    {"CeruleanCenter_ToTutor", {{2091.8, 2093.0}}},
    {"CeruleanCenter_FromTutor", {{2104.2, 2105.2}}},
    {"Cerulean_ToGym", {{2107.9, 2110.5}}},
    {"CeruleanGym_ToMisty", {{2125.6, 2130.2}, {2158.6, 2165.5}}},
    {"CeruleanGym_FromMisty", {{2232.8, 2238.0}}},
    {"Cerulean_GymToCenter", {{2110.1, 2107.9}}},
    {"Cerulean_CenterToRival", {{2107.9, 2108.1}, {2241.8, 2250.4}}},
    {"Cerulean_RivalToCenter", {{2250.4, 2241.8}, {2108.1, 2107.9}}},
    {"NuggetBridge", {{2107.9, 2108.1}, {2241.8, 2250.2}, {2330.8, 2333.0, 1.9, 4.0}, {2361.8, 2363.4, 0, 0.1}, {2392.2, 2393.8, 0, 0.1}, {2422.4, 2424.0, 0, 0.1}, {2457.2, 2458.8, 0, 0.1}, {2489.6, 2491.4, 0, 0.1}, {2546.6, 2548.4, 0, 0.1}}},
    {"Route24_ToBill", {{2548.0, 2566.4}, {2570.4, 2572.2}, {2613.8, 2617.0}}},
    {"BillHouse_ToPc", {{2654.0, 2655.6}}},
    {"BillHouse_ToDoor", {{2674.0, 2676.0}}},
    {"Route25_ToCerulean", {{2678.2, 2704.0}, {2249.4, 2241.8, -5.7, -1.5}, {2108.1, 2107.9}}},
    {"Cerulean_CenterToHouse", {{2107.9, 2108.1}, {2241.8, 2249.2}, {2717.0, 2717.4, 7.0, 0.0}}},
    {"Pier_ToShip", {{3071.4, 3077.8}}},
    {"Ship1F_ToBlue", {{3084.4, 3087.6}}},
    {"Ship1F_ToStairs", {{3108.6, 3113.8}}},
    {"Ship2F_ToRival", {{3116.0, 3125.4}}},
    {"Ship2F_ToCaptain", {{3236.8, 3239.2}}},
    {"Captain_ToHim", {{3241.0, 3243.2}}},
    {"Captain_ToDoor", {{3266.2, 3267.6}}},
    {"Ship2F_ToStairs", {{3269.8, 3280.0}}},
    {"Ship1F_ToExit", {{3282.4, 3288.0}}},
    {"UndergroundNorth_ToStairs", {{2818.0, 2820.4}}},
    {"UndergroundPath_ToSouth", {{3346.2, 3330.6}}},
    {"UndergroundSouth_ToDoor", {{2858.2, 2859.4}}},
    {"CeruleanHouse_ToHole", {{2742.4, 2744.4}}},
    {"Cerulean_HoleToRoute5", {{2747.0, 2765.8}}},
    {"Route5_ToUnderground", {{2814.4, 2815.8}}},
    {"Pier_ToSailor", {{3293.4, 3299.4}}},
    {"Route6_ToCenter", {{3325.2, 3316.2}, {110406.0, 110410.2}}},
    {"Vermilion_CenterToHarbor", {{110438.6, 110438.8}, {110410.0, 110407.0, 1.0, -0.6}, {3315.0, 3306.2, 0.2, -0.8}, {3060.0, 3063.2}}},
    {"Vermilion_HarborToCenter", {{3299.0, 3299.4}, {3304.0, 3315.0, -0.9, 0.2}, {110407.0, 110410.2, -0.2, 0.8}}},
    {"Route6_Grass", {{3325.2, 3324.8}, {2873.8, 2875.6}, {2946.0, 2951.0}}},
    {"Vermilion_CenterToTree", {{7111.1, 7114.8}}},
    {"Vermilion_ToTree", {{7114.4, 7114.7}, {7121.3, 7121.6, -0.9, -1.25}}},
    {"Vermilion_TreeToGym", {{7129.6, 7134.2}}},
    {"VermilionGym_ToFirstCan", {{7145.9, 7151.2}}},
    {"VermilionGym_ToSecondCan", {{7156.8, 7158.2}}},
    {"VermilionGym_ToSurge", {{7164.4, 7167.4}}},
    {"VermilionGym_ToDoor", {{113700.0, 113705.2}}},
    {"Vermilion_GymToTree", {{113711.9, 113713.5}}},
    {"Vermilion_TreeToMisty", {{113718.6, 113723.6}}},
    {"Route11_ToCenter", {{113758.0, 113758.2}, {114343.2, 114351.0}, {114356.8, 114361.0, -4.75, 2.5}}},
    {"Vermilion_CenterToGrass", {{110410.2, 110406.0}, {3316.2, 3325.2}}},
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
Step train(const std::string& place, const std::string& label, int count){
    return {.type = "TRAIN", .label = label, .walk = place, .count = count};
}
//  "next": the walk from where the player talks to the teacher. "degrees": the
//  way to the teacher.
Step lesson(const std::string& next, const std::string& label, int degrees){
    return {.type = "LESSON", .label = label, .walk = next, .degrees = degrees};
}
//  Against opponents that Double Kick works best on.
Step kicks(Step step){
    step.text = "fighting";
    return step;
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
            kicks(walk("PewterGym_ToBrock", "SCENE", "Past the trainers to Brock")),
            kicks(scene("PewterGym_FromBrock", "The battle with Brock")),
            walk("PewterGym_FromBrock", "DOOR", "Out of the gym", 180),
            scene("Pewter_ToRoute4", "Blue, before the gym"),
        }, "Boulder"},
    }},
    {"Route 3 and Mt. Moon", {
        {"02.01", "Route 3", "Pewter City, before the gym", {
            walk("Pewter_ToRoute4", "DOOR", "Through Pewter City and over Route 3 to the Pokemon Center at Mt. Moon", 0),
            heal("Route4_ToMtMoon", "The nurse heals the party"),
        }},
        {"02.02", "Into Mt. Moon", "Route 4, before the Pokemon Center", {
            walk("Route4_ToMtMoon", "DOOR", "Into the cave"),
            walk("MtMoon_Entrance", "SCENE", "To Team Rocket"),
            scene("MtMoon1F", "Team Rocket talks about fossils"),
            walk("MtMoon1F", "STAND", "Past the trainers of the first floor"),
        }},
        {"02.03", "Training in Mt. Moon", "the first floor, in the wide part with the wild Pokemon", {
            train("MtMoon1F_Room", "Catches up to six, for the experience", 6),
            walk("MtMoon1F_ToLadder", "DOOR", "To the ladder"),
            walk("MtMoonB1F", "DOOR", "Past Meowth to the next ladder"),
        }},
        {"02.04", "Team Rocket and Miguel", "the lowest floor, at the ladder", {
            walk("MtMoonB2F", "SCENE", "Past two of Team Rocket to Miguel"),
            scene("MtMoonB2F_Fossil", "The battle with Miguel"),
        }},
        {"02.05", "The fossil", "the lowest floor, before the two fossils", {
            walk("MtMoonB2F_Fossil", "TALK", "To the Helix Fossil"),
            scene("MtMoonB2F_FromFossil", "Takes it"),
            walk("MtMoonB2F_FromFossil", "SCENE", "On to the way out"),
            scene("MtMoonB2F_ToLadder", "The double battle with Jessie and James"),
            walk("MtMoonB2F_ToLadder", "DOOR", "To the ladder"),
            walk("MtMoonB1F_ToRoute4", "DOOR", "Out of the cave"),
        }},
    }},
    {"Cerulean City", {
        {"03.01", "To Cerulean City", "Route 4, at the east end of Mt. Moon", {
            walk("Route4East_ToGrass", "STAND", "Down to the tall grass"),
            train("Route4East_Grass", "Catches up to six, for the experience", 6),
            walk("Route4East_ToCerulean", "DOOR", "Into Cerulean City and its Pokemon Center", 0),
            walk("CeruleanCenter_ToTutor", "STAND", "To the man in the red jacket"),
            lesson("CeruleanCenter_FromTutor", "He teaches the partner Zippy Zap or Buzzy Buzz, for Misty", 70),
            walk("CeruleanCenter_FromTutor", "STAND", "Back to the door"),
            heal("Cerulean_ToGym", "The nurse heals the party"),
        }},
        {"03.02", "Misty", "Cerulean City, before the Pokemon Center", {
            walk("Cerulean_ToGym", "DOOR", "To the gym", 0),
            scene("CeruleanGym_ToMisty", "The check at the entrance: a Pokemon of level 15"),
            walk("CeruleanGym_ToMisty", "SCENE", "Past the trainer to Misty"),
            scene("CeruleanGym_FromMisty", "The battle with Misty"),
            walk("CeruleanGym_FromMisty", "DOOR", "Out of the gym", 180),
            scene("Cerulean_GymToCenter", "Back in the city"),
        }, "Cascade"},
    }},
    {"Nugget Bridge and Bill", {
        {"04.01", "The rival at the bridge", "Cerulean City, before the gym", {
            walk("Cerulean_GymToCenter", "DOOR", "To the Pokemon Center", 0),
            heal("Cerulean_CenterToRival", "The nurse heals the party"),
            walk("Cerulean_CenterToRival", "SCENE", "North through the city"),
            scene("Cerulean_RivalToCenter", "The battle with the rival"),
            walk("Cerulean_RivalToCenter", "DOOR", "Back to the Pokemon Center", 0),
            heal("NuggetBridge", "The nurse heals the party"),
        }},
        {"04.02", "Nugget Bridge", "Cerulean City, before the Pokemon Center", {
            walk("NuggetBridge", "STAND", "Past the five trainers of the bridge and the man of Team Rocket behind it"),
        }},
        {"04.03", "Bill", "Route 24, north of the bridge", {
            walk("Route24_ToBill", "DOOR", "Over Route 25 to the house of Bill", 0),
            scene("BillHouse_ToPc", "Bill, who looks like a Pokemon"),
            walk("BillHouse_ToPc", "TALK", "To his computer", 340),
            scene("BillHouse_ToDoor", "Starts it: he is himself again, and gives two tickets for the S.S. Anne"),
            walk("BillHouse_ToDoor", "DOOR", "Out of the house", 180),
        }},
        {"04.04", "Back to Cerulean City", "Route 25, before the house of Bill", {
            walk("Route25_ToCerulean", "DOOR", "Down the ledges along the water, and to the Pokemon Center", 0),
            heal("Cerulean_CenterToHouse", "The nurse heals the party"),
        }},
    }},
    {"Vermilion City and the S.S. Anne", {
        {"05.01", "The hole in the wall", "Cerulean City, before the Pokemon Center", {
            walk("Cerulean_CenterToHouse", "DOOR", "To the house where Team Rocket broke in", 0),
            scene("CeruleanHouse_ToHole", "The partner finds the way that the thief took"),
            walk("CeruleanHouse_ToHole", "DOOR", "Out through the hole in the wall", 75),
            walk("Cerulean_HoleToRoute5", "SCENE", "Out of the city and over Route 5"),
            scene("Route5_ToUnderground", "The rival and Blue, before the Underground Path"),
            walk("Route5_ToUnderground", "DOOR", "Into the building", 0),
            walk("UndergroundNorth_ToStairs", "DOOR", "Down the stairs"),
            walk("UndergroundPath_ToSouth", "DOOR", "Through the Underground Path", 180),
            walk("UndergroundSouth_ToDoor", "DOOR", "Out of the building", 180),
        }},
        {"05.02", "Vermilion City", "Route 6, before the Underground Path", {
            train("Route6_Grass", "Catches up to six, for the experience", 6),
            walk("Route6_ToCenter", "DOOR", "Over Route 6 and into the Pokemon Center of Vermilion City", 0),
            heal("Vermilion_CenterToHarbor", "The nurse heals the party"),
        }},
        {"05.03", "The rival on the S.S. Anne", "Vermilion City, before the Pokemon Center", {
            walk("Vermilion_CenterToHarbor", "SCENE", "To the harbor"),
            scene("Pier_ToShip", "The sailor looks at the ticket"),
            walk("Pier_ToShip", "SCENE", "Aboard"),
            scene("Ship1F_ToBlue", "The S.S. Anne"),
            walk("Ship1F_ToBlue", "SCENE", "Into the ship"),
            scene("Ship1F_ToStairs", "The rival, and Blue"),
            walk("Ship1F_ToStairs", "DOOR", "Up the stairs"),
            walk("Ship2F_ToRival", "SCENE", "To the other end of the second floor"),
            scene("Ship2F_ToCaptain", "The battle with the rival"),
        }},
        {"05.04", "The captain", "the S.S. Anne, before the stairs to the captain", {
            walk("Ship2F_ToCaptain", "DOOR", "Up the stairs"),
            walk("Captain_ToHim", "TALK", "To the captain", 10),
            scene("Captain_ToDoor", "He feels better, and the partner learns Chop Down"),
            walk("Captain_ToDoor", "DOOR", "Down the stairs"),
            walk("Ship2F_ToStairs", "DOOR", "Back to the other stairs"),
            walk("Ship1F_ToExit", "DOOR", "Off the ship", 0),
            walk("Pier_ToSailor", "SCENE", "Over the pier"),
            scene("Vermilion_HarborToCenter", "The S.S. Anne sails"),
            walk("Vermilion_HarborToCenter", "DOOR", "Back to the Pokemon Center", 0),
            heal("Vermilion_CenterToHarbor", "The nurse heals the party"),
        }},
    }},
    {"Lt. Surge", {
        {"06.01", "Training on Route 6", "Vermilion City, before the Pokemon Center", {
            walk("Vermilion_CenterToGrass", "STAND", "Back to the tall grass of Route 6"),
            train("Route6_Grass", "Catches up to twelve, for the experience", 12),
            walk("Route6_ToCenter", "DOOR", "Back to the Pokemon Center", 0),
            heal("Vermilion_CenterToTree", "The nurse heals the party"),
        }, "", true},
        {"06.02", "Lt. Surge", "Vermilion City, before the Pokemon Center", {
            walk("Vermilion_CenterToTree", "SCENE", "To the gym, which is behind a tree"),
            scene("Vermilion_ToTree", "The guide of the gym"),
            walk("Vermilion_ToTree", "TALK", "To the tree", 180),
            scene("Vermilion_TreeToGym", "The partner chops it down"),
            walk("Vermilion_TreeToGym", "DOOR", "Into the gym", 0),
            scene("VermilionGym_ToFirstCan", "The guide and the electric barriers"),
            walk("VermilionGym_ToFirstCan", "TALK", "Past the trainers, to the trash can with the first switch", 180),
            scene("VermilionGym_ToSecondCan", "The first barrier goes off"),
            walk("VermilionGym_ToSecondCan", "TALK", "To the trash can next to it", 180),
            scene("VermilionGym_ToSurge", "The second barrier goes off"),
            walk("VermilionGym_ToSurge", "SCENE", "To Lt. Surge"),
            kicks(scene("VermilionGym_ToDoor", "The battle with Lt. Surge, and the Thunder Badge")),
            walk("VermilionGym_ToDoor", "DOOR", "Out of the gym", 180),
        }, "Thunder"},
        {"06.03", "Diglett's Cave", "Vermilion City, before the gym", {
            walk("Vermilion_GymToTree", "TALK", "To the tree, which has grown again", 0),
            scene("Vermilion_TreeToMisty", "The partner chops it down"),
            walk("Vermilion_TreeToMisty", "SCENE", "To Misty, before the Poke Mart"),
            scene("Route11_ToCenter", "She takes the player along to Diglett's Cave"),
            walk("Route11_ToCenter", "DOOR", "Back over Route 11 and into the Pokemon Center", 0),
            heal("Vermilion_CenterToHarbor", "The nurse heals the party"),
        }},
    }},
};


}
}
