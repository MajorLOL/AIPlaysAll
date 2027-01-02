/*  PokemonSwSh AutoStory: the trainers of the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <map>
#include "PokemonSwSh_AutoStoryTrainers.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


const std::vector<StoryBattle>& story_battles(){
    static const std::vector<StoryBattle> BATTLES{
        {
            .id = "route_6_grunt_1", .title = "Team Yell Grunt",
            .healed = true,
            .foes = {
                {"Stunky", 29, {"Bite", "Feint", "Poison Gas"}},
                {"Linoone-Galar", 30, {"Hone Claws", "Take Down", "Night Slash", "Baby-Doll Eyes"}},
            },
        },
        {
            .id = "route_6_grunt_2", .title = "Team Yell Grunt",
            .foes = {
                {"Liepard", 30, {"Fake Out", "Fury Swipes", "Assurance", "Sand Attack"}},
            },
        },
        {
            .id = "route_6_anita", .title = "Beauty Anita",
            .foes = {
                {"Clefairy", 29, {"Metronome"}},
                {"Clefable", 30, {"Metronome"}},
            },
        },
        {
            .id = "route_6_duncan", .title = "Artist Duncan",
            .foes = {
                {"Koffing", 29, {"Self-Destruct", "Haze", "Smokescreen", "Clear Smog"}},
                {"Sudowoodo", 31, {"Slam", "Rock Slide", "Sucker Punch"}},
            },
        },
        {
            .id = "route_7_hop", .title = "Hop",
            .healed = true, .restores = 1,
            .foes = {
                {"Trevenant", 34, {"Horn Leech", "Shadow Claw", "Confuse Ray"}},
                {"Heatmor", 34, {"Fire Lash", "Bug Bite", "Slash", "Lick"}},
                {"Snorlax", 35, {"Body Slam", "Stockpile", "Heavy Slam"}},
                {"Boltund", 35, {"Spark", "Crunch", "Roar", "Nuzzle"}},
                {"Cinderace", 37, {"Pyro Ball", "Headbutt", "Acrobatics", "Agility"}},
            },
        },
        {
            .id = "route_8_joanna", .title = "Doctor Joanna",
            .healed = true,
            .foes = {
                {"Roselia", 36, {"Leech Seed", "Magical Leaf", "Poison Sting"}},
                {"Hattrem", 36, {"Dazzling Gleam", "Psybeam", "Brutal Swing", "Calm Mind"}},
            },
        },
        {
            .id = "circhester_abigail", .title = "Gym Trainer Abigail",
            .version = StoryVersion::SWORD, .healed = true,
            .foes = {
                {"Boldore", 38, {"Smack Down", "Rock Blast", "Mud-Slap"}},
            },
        },
        {
            .id = "circhester_kiera", .title = "Gym Trainer Kiera",
            .version = StoryVersion::SWORD,
            .foes = {
                {"Crustle", 38, {"Stealth Rock", "Rock Slide", "X-Scissor"}},
            },
        },
        {
            .id = "circhester_oliver", .title = "Gym Trainer Oliver",
            .version = StoryVersion::SWORD,
            .foes = {
                {"Carkol", 39, {"Stealth Rock", "Flame Charge", "Ancient Power"}},
            },
        },
        {
            .id = "circhester_wendy", .title = "Gym Trainer Wendy",
            .version = StoryVersion::SWORD,
            .foes = {
                {"Sudowoodo", 39, {"Block", "Rock Slide", "Wood Hammer", "Sucker Punch"}},
            },
        },
        {
            .id = "circhester_gordie", .title = "Gym Leader Gordie",
            .version = StoryVersion::SWORD, .dynamax = true,
            .foes = {
                {"Barbaracle", 40, {"Shell Smash", "Rock Tomb", "Razor Shell"}},
                {"Shuckle", 40, {"Power Split", "Stone Edge", "Struggle Bug", "Rock Tomb"}},
                {"Stonjourner", 41, {"Stealth Rock", "Rock Tomb", "Body Slam", "Wonder Room"}},
                {"Coalossal", 42, {"Tar Shot", "Stealth Rock", "Heat Crash", "Rock Tomb"}, StoryMax::GIGANTAMAX},
            },
        },
        {
            .id = "circhester_lewis", .title = "Gym Trainer Lewis",
            .version = StoryVersion::SHIELD, .healed = true,
            .foes = {
                {"Snom", 38, {"Powder Snow", "Struggle Bug"}},
            },
        },
        {
            .id = "circhester_liana", .title = "Gym Trainer Liana",
            .version = StoryVersion::SHIELD,
            .foes = {
                {"Cloyster", 38, {"Icicle Spear", "Shell Smash", "Razor Shell"}},
            },
        },
        {
            .id = "circhester_alexander", .title = "Gym Trainer Alexander",
            .version = StoryVersion::SHIELD,
            .foes = {
                {"Beartic", 39, {"Swagger", "Blizzard", "Icicle Crash", "Thrash"}},
            },
        },
        {
            .id = "circhester_micah", .title = "Gym Trainer Micah",
            .version = StoryVersion::SHIELD,
            .foes = {
                {"Avalugg", 39, {"Ice Fang", "Rapid Spin", "Body Slam", "Crunch"}},
            },
        },
        {
            .id = "circhester_melony", .title = "Gym Leader Melony",
            .version = StoryVersion::SHIELD, .dynamax = true,
            .foes = {
                {"Frosmoth", 40, {"Icy Wind", "Feather Dance", "Bug Buzz", "Hail"}},
                {"Darmanitan-Galar", 40, {"Icicle Crash", "Headbutt", "Taunt", "Fire Fang"}},
                {"Eiscue", 41, {"Amnesia", "Freeze-Dry", "Hail", "Icy Wind"}},
                {"Lapras", 42, {"Icy Wind", "Ice Beam", "Surf", "Sing"}, StoryMax::GIGANTAMAX},
            },
        },
        {
            .id = "heros_bath_hop", .title = "Hop",
            .healed = true,
            .foes = {
                {"Dubwool", 40, {"Double Kick", "Take Down", "Growl", "Defense Curl"}},
                {"Corviknight", 40, {"Drill Peck", "Scary Face", "Pluck", "Fury Attack"}},
                {"Pincurchin", 39, {"Spark", "Bubble Beam", "Curse"}},
                {"Snorlax", 39, {"Heavy Slam", "Body Slam", "Crunch"}},
                {"Cinderace", 41, {"Pyro Ball", "Counter", "Mega Kick", "Double Kick"}},
            },
        },
        {
            .id = "route_9_grunt", .title = "Team Yell Grunt",
            .healed = true,
            .foes = {
                {"Linoone-Galar", 39, {"Hone Claws", "Night Slash", "Counter"}},
                {"Pangoro", 40, {"Crunch", "Bullet Punch", "Taunt"}},
            },
        },
        {
            .id = "outer_spikemuth_marnie", .title = "Marnie",
            .foes = {
                {"Liepard", 42, {"Fake Out", "Torment", "Nasty Plot", "Sucker Punch"}},
                {"Toxicroak", 43, {"Venoshock", "Sucker Punch", "Swagger", "Poison Jab"}},
                {"Scrafty", 43, {"Brick Break", "Scary Face", "Crunch", "Swagger"}},
                {"Morpeko", 44, {"Quick Attack", "Torment", "Spark", "Bite"}},
            },
        },
        {
            .id = "spikemuth_grunt_1", .title = "Team Yell Grunt",
            .healed = true,
            .foes = {
                {"Linoone-Galar", 42, {"Counter", "Take Down", "Night Slash", "Fury Swipes"}},
            },
        },
        {
            .id = "spikemuth_grunt_2", .title = "Team Yell Grunt",
            .foes = {
                {"Thievul", 42, {"Foul Play", "Sucker Punch", "Tail Slap", "Night Slash"}},
            },
        },
        {
            .id = "spikemuth_grunt_3", .title = "Team Yell Grunt",
            .foes = {
                {"Scrafty", 42, {"Swagger", "Brick Break", "Scary Face", "Payback"}},
            },
        },
        {
            .id = "spikemuth_grunt_4", .title = "Team Yell Grunt",
            .foes = {
                {"Weavile", 43, {"Hone Claws", "Slash", "Ice Shard", "Metal Claw"}},
            },
        },
        {
            .id = "spikemuth_double", .title = "Team Yell Grunt and Gym Trainer Joshua",
            .kind = StoryBattleKind::DOUBLE,
            .foes = {
                {"Liepard", 43, {"Hone Claws", "Slash", "Taunt", "Assurance"}},
                {"Drapion", 43, {"Poison Fang", "Venoshock", "Toxic Spikes", "Bug Bite"}},
            },
        },
        {
            .id = "spikemuth_piers", .title = "Gym Leader Piers",
            .foes = {
                {"Scrafty", 44, {"Fake Out", "Sand Attack", "Brick Break", "Payback"}},
                {"Malamar", 45, {"Night Slash", "Foul Play", "Psycho Cut", "Payback"}},
                {"Skuntank", 45, {"Sucker Punch", "Screech", "Toxic", "Snarl"}},
                {"Obstagoon", 46, {"Obstruct", "Throat Chop", "Counter", "Shadow Claw"}},
            },
        },
        {
            .id = "hammerlocke_sebastian", .title = "Gym Trainer Sebastian",
            .kind = StoryBattleKind::DOUBLE, .healed = true,
            .foes = {
                {"Pelipper", 45, {"Tailwind", "Water Pulse", "Supersonic", "Air Slash"}, StoryMax::NO, "Drizzle"},
                {"Sliggoo", 45, {"Water Pulse", "Dragon Pulse", "Acid Spray", "Dragon Breath"}},
            },
        },
        {
            .id = "hammerlocke_camilla", .title = "Gym Trainer Camilla",
            .kind = StoryBattleKind::DOUBLE,
            .foes = {
                {"Ninetales", 45, {"Will-O-Wisp", "Flamethrower", "Disable", "Extrasensory"}, StoryMax::NO, "Drought"},
                {"Turtonator", 45, {"Flamethrower", "Dragon Pulse", "Shell Trap", "Rock Tomb"}},
            },
        },
        {
            .id = "hammerlocke_aria", .title = "Gym Trainer Aria",
            .kind = StoryBattleKind::DOUBLE,
            .foes = {
                {"Abomasnow", 45, {"Icy Wind", "Razor Leaf", "Ingrain", "Aurora Veil"}, StoryMax::NO, "Snow Warning"},
                {"Hakamo-o", 45, {"Dragon Claw", "Shadow Claw", "Brick Break", "Noble Roar"}},
            },
        },
        {
            .id = "hammerlocke_raihan", .title = "Gym Leader Raihan",
            .kind = StoryBattleKind::DOUBLE, .dynamax = true,
            .foes = {
                {"Gigalith", 46, {"Stealth Rock", "Sand Tomb", "Rock Blast", "Body Press"}, StoryMax::NO, "Sand Stream"},
                {"Flygon", 47, {"Thunder Punch", "Breaking Swipe", "Crunch", "Steel Wing"}},
                {"Sandaconda", 46, {"Protect", "Glare", "Fire Fang", "Earth Power"}},
                {"Duraludon", 48, {"Breaking Swipe", "Body Press", "Stone Edge", "Iron Head"}, StoryMax::GIGANTAMAX},
            },
        },
        {
            .id = "route_10_graham", .title = "Doctor Graham",
            .healed = true,
            .foes = {
                {"Gardevoir", 45, {"Dazzling Gleam", "Draining Kiss", "Calm Mind"}},
            },
        },
        {
            .id = "route_10_harper", .title = "Postman Harper",
            .foes = {
                {"Pelipper", 46, {"Tailwind", "Roost", "Water Pulse", "Air Slash"}},
                {"Noctowl", 46, {"Hypnosis", "Moonblast", "Roost", "Air Slash"}},
            },
        },
        {
            .id = "route_10_geoffrey", .title = "Cabbie Geoffrey",
            .instead = true,
            .foes = {
                {"Corviknight", 45, {"Swagger", "Drill Peck", "Steel Wing"}},
                {"Flygon", 46, {"Earthquake", "Dragon Tail", "Earth Power"}},
            },
        },
        {
            .id = "route_10_donald", .title = "Hiker Donald",
            .foes = {
                {"Gigalith", 46, {"Iron Defense", "Rock Slide", "Rock Blast", "Stealth Rock"}},
                {"Rhydon", 46, {"Take Down", "Bulldoze", "Horn Drill", "Stone Edge"}},
            },
        },
        {
            .id = "route_10_glenn", .title = "Gentleman Glenn",
            .foes = {
                {"Darmanitan-Galar", 46, {"Icicle Crash", "Headbutt", "Taunt", "Uproar"}},
                {"Falinks", 46, {"No Retreat", "First Impression", "Close Combat", "Headbutt"}},
                {"Grapploct", 46, {"Superpower", "Octolock", "Reversal", "Bulk Up"}},
            },
        },
        {
            .id = "route_10_interviewers", .title = "Interviewers Gillian and Cam",
            .kind = StoryBattleKind::DOUBLE,
            .foes = {
                {"Heliolisk", 46, {"Parabolic Charge", "Thunder", "Mud-Slap", "Eerie Impulse"}},
                {"Klinklang", 46, {"Shift Gear", "Gear Grind", "Zap Cannon", "Screech"}},
                {"Noivern", 47, {"Hurricane", "Tailwind", "Dragon Pulse", "Super Fang"}},
                {"Togedemaru", 47, {"Nuzzle", "Fell Stinger", "Pin Missile", "Zing Zap"}},
            },
        },
        {
            .id = "semifinal_marnie", .title = "Marnie",
            .healed = true, .dynamax = true,
            .foes = {
                {"Liepard", 47, {"Fake Out", "Torment", "Nasty Plot", "Snarl"}},
                {"Toxicroak", 47, {"Venoshock", "Sucker Punch", "Swagger", "Toxic"}},
                {"Scrafty", 47, {"Swagger", "Scary Face", "Brick Break", "Crunch"}},
                {"Morpeko", 48, {"Bullet Seed", "Torment", "Spark", "Bite"}},
                {"Grimmsnarl", 49, {"Spirit Break", "Darkest Lariat", "Bulk Up", "Torment"}, StoryMax::GIGANTAMAX},
            },
        },
        {
            .id = "semifinal_hop", .title = "Hop",
            .healed = true, .dynamax = true,
            .foes = {
                {"Dubwool", 48, {"Cotton Guard", "Reversal", "Body Slam", "Zen Headbutt"}},
                {"Corviknight", 48, {"Steel Wing", "Drill Peck", "Scary Face", "Swagger"}},
                {"Pincurchin", 47, {"Thunderbolt", "Poison Jab", "Curse"}},
                {"Snorlax", 47, {"Heavy Slam", "High Horsepower", "Hammer Arm"}},
                {"Cinderace", 49, {"Pyro Ball", "Counter", "Gunk Shot", "Bounce"}, StoryMax::DYNAMAX},
            },
        },
        {
            .id = "wyndon_eric_1", .title = "League Staff Eric",
            .healed = true,
            .foes = {
                {"Meowth-Galar", 47, {"Slash", "Assurance", "Play Rough"}},
                {"Durant", 47, {"Iron Head", "Crunch", "X-Scissor"}},
            },
        },
        {
            .id = "wyndon_eric_2", .title = "League Staff Eric",
            .foes = {
                {"Mawile", 47, {"Iron Head", "Crunch"}},
                {"Excadrill", 47, {"Metal Claw", "Crush Claw", "Rock Slide"}},
            },
        },
        {
            .id = "wyndon_eric_3", .title = "League Staff Eric",
            .foes = {
                {"Ferroseed", 47, {"Iron Head", "Flash Cannon", "Pin Missile"}},
                {"Steelix", 47, {"Slam", "Dragon Breath", "Rock Slide", "Crunch"}},
            },
        },
        {
            .id = "rose_tower_elijah", .title = "Macro Cosmos Elijah",
            .foes = {
                {"Durant", 48, {"Iron Head", "Metal Sound", "Agility", "Crunch"}},
            },
        },
        {
            .id = "rose_tower_lift_1", .title = "Macro Cosmos Jane and Mateo",
            .kind = StoryBattleKind::WITH_HOP,
            .foes = {
                {"Cufant", 48, {"Iron Head", "Play Rough", "Strength", "Dig"}},
                {"Bronzong", 48, {"Extrasensory", "Safeguard", "Iron Defense", "Metal Sound"}},
            },
        },
        {
            .id = "rose_tower_lift_2", .title = "Macro Cosmos Kevin and Carla",
            .kind = StoryBattleKind::WITH_HOP, .healed = true,
            .foes = {
                {"Klang", 48, {"Shift Gear", "Lock-On", "Gear Grind", "Screech"}},
                {"Mawile", 48, {"Iron Head", "Fake Tears", "Crunch", "Astonish"}},
            },
        },
        {
            .id = "rose_tower_lift_3", .title = "Macro Cosmos Adalyn and Justin",
            .kind = StoryBattleKind::WITH_HOP, .healed = true,
            .foes = {
                {"Steelix", 49, {"Slam", "Screech", "Rock Slide", "Curse"}},
                {"Stunfisk-Galar", 49, {"Snap Trap", "Muddy Water", "Metal Sound", "Bounce"}},
            },
        },
        {
            .id = "rose_tower_oleana", .title = "Oleana",
            .healed = true, .dynamax = true,
            .foes = {
                {"Froslass", 50, {"Hex", "Icy Wind", "Will-O-Wisp", "Double Team"}},
                {"Tsareena", 50, {"Trop Kick", "Stomp", "Attract", "Acrobatics"}},
                {"Salazzle", 50, {"Venoshock", "Incinerate", "Poison Gas", "Dragon Pulse"}},
                {"Milotic", 51, {"Surf", "Safeguard", "Aqua Ring", "Recover"}},
                {"Garbodor", 52, {"Gunk Shot", "Stomping Tantrum", "Rock Blast", "Toxic Spikes"}, StoryMax::GIGANTAMAX},
            },
        },
        {
            .id = "final_bede", .title = "Bede",
            .healed = true, .dynamax = true,
            .foes = {
                {"Mawile", 51, {"Play Rough", "Iron Head", "Crunch"}},
                {"Gardevoir", 51, {"Dazzling Gleam", "Psychic", "Calm Mind", "Wish"}},
                {"Rapidash-Galar", 52, {"Psycho Cut", "Take Down", "Dazzling Gleam", "Quick Attack"}},
                {"Hatterene", 53, {"Psychic", "Dazzling Gleam", "Calm Mind", "Mystical Fire"}, StoryMax::GIGANTAMAX},
            },
        },
        {
            .id = "final_nessa", .title = "Gym Leader Nessa",
            .healed = true, .dynamax = true,
            .foes = {
                {"Golisopod", 51, {"First Impression", "Liquidation", "Swords Dance", "Shadow Claw"}},
                {"Pelipper", 51, {"Roost", "Air Slash", "Water Pulse", "Tailwind"}, StoryMax::NO, "Drizzle"},
                {"Barraskewda", 52, {"Liquidation", "Throat Chop", "Ice Fang", "Drill Run"}},
                {"Seaking", 52, {"Smart Strike", "Megahorn", "Aqua Ring", "Waterfall"}},
                {"Drednaw", 53, {"Liquidation", "Jaw Lock", "Rock Tomb", "Crunch"}, StoryMax::GIGANTAMAX},
            },
        },
        {
            .id = "final_bea", .title = "Gym Leader Bea",
            .version = StoryVersion::SWORD, .healed = true, .dynamax = true,
            .foes = {
                {"Hawlucha", 52, {"Flying Press", "High Jump Kick", "Bounce"}},
                {"Grapploct", 52, {"Octolock", "Submission", "Bind", "Mega Punch"}},
                {"Sirfetch'd", 53, {"Leaf Blade", "Slam", "Brick Break", "Brutal Swing"}},
                {"Falinks", 53, {"No Retreat", "Bulk Up", "Close Combat", "Rock Tomb"}},
                {"Machamp", 54, {"Cross Chop", "Revenge", "Fire Punch", "Strength"}, StoryMax::GIGANTAMAX},
            },
        },
        {
            .id = "final_allister", .title = "Gym Leader Allister",
            .version = StoryVersion::SHIELD, .healed = true, .dynamax = true,
            .foes = {
                {"Dusknoir", 52, {"Shadow Punch", "Thunder Punch", "Rock Tomb", "Disable"}},
                {"Chandelure", 52, {"Shadow Ball", "Mystical Fire", "Will-O-Wisp"}},
                {"Cursola", 53, {"Hex", "Strength Sap", "Ancient Power", "Amnesia"}},
                {"Polteageist", 53, {"Shadow Ball", "Protect", "Nasty Plot", "Giga Drain"}},
                {"Gengar", 54, {"Shadow Ball", "Sludge Bomb", "Dark Pulse", "Hypnosis"}, StoryMax::GIGANTAMAX},
            },
        },
        {
            .id = "final_raihan", .title = "Gym Leader Raihan",
            .healed = true, .dynamax = true,
            .foes = {
                {"Torkoal", 53, {"Lava Plume", "Body Press", "Solar Beam", "Yawn"}, StoryMax::NO, "Drought"},
                {"Goodra", 54, {"Rain Dance", "Surf", "Thunder", "Muddy Water"}},
                {"Turtonator", 54, {"Sunny Day", "Dragon Pulse", "Shell Trap", "Fire Blast"}},
                {"Flygon", 54, {"Sandstorm", "Dragon Claw", "Earthquake", "Crunch"}},
                {"Duraludon", 55, {"Dragon Claw", "Body Press", "Stone Edge", "Iron Head"}, StoryMax::GIGANTAMAX},
            },
        },
        {
            .id = "energy_plant_rose", .title = "Chairman Rose",
            .healed = true, .dynamax = true,
            .foes = {
                {"Escavalier", 55, {"Drill Run", "Iron Head", "Megahorn", "Swords Dance"}},
                {"Ferrothorn", 55, {"Gyro Ball", "Power Whip", "Body Press", "Curse"}},
                {"Perrserker", 55, {"Iron Head", "Screech", "Shadow Claw", "Throat Chop"}},
                {"Klinklang", 56, {"Gear Grind", "Shift Gear", "Wild Charge", "Assurance"}},
                {"Copperajah", 57, {"Heavy Slam", "Iron Head", "High Horsepower", "Zen Headbutt"}, StoryMax::GIGANTAMAX},
            },
        },
        {
            .id = "tower_summit_eternatus", .title = "Eternatus",
            .foes = {
                {"Eternatus", 60, {"Cross Poison", "Dynamax Cannon", "Flamethrower", "Dragon Pulse"}},
            },
        },
        {
            .id = "champion_leon", .title = "Champion Leon",
            .healed = true, .dynamax = true, .restores = 2,
            .foes = {
                {"Aegislash", 62, {"King's Shield", "Shadow Ball", "Sacred Sword", "Flash Cannon"}},
                {"Dragapult", 62, {"Shadow Ball", "Flamethrower", "Thunderbolt", "Dragon Breath"}},
                {"Haxorus", 63, {"Poison Jab", "Iron Tail", "Outrage", "Earthquake"}},
                {"Rhyperior", 64, {"Earthquake", "Stone Edge", "Megahorn", "Heat Crash"}},
                {"Rillaboom", 64, {"Drum Beating", "Knock Off", "High Horsepower", "Endeavor"}},
                {"Charizard", 65, {"Fire Blast", "Air Slash", "Solar Beam", "Ancient Power"}, StoryMax::GIGANTAMAX},
            },
        },
    };
    return BATTLES;
}

const std::vector<StoryFoe>& story_partner(){
    static const std::vector<StoryFoe> HOP{
        {"Dubwool", 49, {"Zen Headbutt", "Reversal", "Body Slam"}},
        {"Corviknight", 49, {"Steel Wing", "Drill Peck", "Scary Face", "Swagger"}},
        {"Cinderace", 50, {"Pyro Ball", "Counter", "Gunk Shot", "Bounce"}},
    };
    return HOP;
}

int story_base_experience(const std::string& species){
    //  From PokeAPI (CREDITS.md).
    static const std::map<std::string, int> EXPERIENCE{
        {"Abomasnow", 173},
        {"Aegislash", 234},
        {"Avalugg", 180},
        {"Barbaracle", 175},
        {"Barraskewda", 172},
        {"Beartic", 177},
        {"Boldore", 137},
        {"Boltund", 172},
        {"Bronzong", 175},
        {"Carkol", 144},
        {"Chandelure", 234},
        {"Charizard", 240},
        {"Cinderace", 265},
        {"Clefable", 217},
        {"Clefairy", 113},
        {"Cloyster", 184},
        {"Coalossal", 255},
        {"Copperajah", 175},
        {"Corviknight", 248},
        {"Crustle", 170},
        {"Cufant", 66},
        {"Cursola", 179},
        {"Darmanitan-Galar", 168},
        {"Dragapult", 300},
        {"Drapion", 175},
        {"Drednaw", 170},
        {"Dubwool", 172},
        {"Duraludon", 187},
        {"Durant", 169},
        {"Dusknoir", 236},
        {"Eiscue", 165},
        {"Escavalier", 173},
        {"Eternatus", 345},
        {"Excadrill", 178},
        {"Falinks", 165},
        {"Ferroseed", 61},
        {"Ferrothorn", 171},
        {"Flygon", 234},
        {"Froslass", 168},
        {"Frosmoth", 166},
        {"Garbodor", 166},
        {"Gardevoir", 233},
        {"Gengar", 225},
        {"Gigalith", 232},
        {"Golisopod", 186},
        {"Goodra", 270},
        {"Grapploct", 168},
        {"Grimmsnarl", 255},
        {"Hakamo-o", 147},
        {"Hatterene", 255},
        {"Hattrem", 130},
        {"Hawlucha", 175},
        {"Haxorus", 243},
        {"Heatmor", 169},
        {"Heliolisk", 168},
        {"Klang", 154},
        {"Klinklang", 234},
        {"Koffing", 68},
        {"Lapras", 187},
        {"Liepard", 156},
        {"Linoone-Galar", 147},
        {"Machamp", 227},
        {"Malamar", 169},
        {"Mawile", 133},
        {"Meowth-Galar", 58},
        {"Milotic", 189},
        {"Morpeko", 153},
        {"Ninetales", 177},
        {"Noctowl", 158},
        {"Noivern", 187},
        {"Obstagoon", 260},
        {"Pangoro", 173},
        {"Pelipper", 154},
        {"Perrserker", 154},
        {"Pincurchin", 152},
        {"Polteageist", 178},
        {"Rapidash-Galar", 175},
        {"Rhydon", 170},
        {"Rhyperior", 241},
        {"Rillaboom", 265},
        {"Roselia", 140},
        {"Salazzle", 168},
        {"Sandaconda", 179},
        {"Scrafty", 171},
        {"Seaking", 158},
        {"Shuckle", 177},
        {"Sirfetch'd", 177},
        {"Skuntank", 168},
        {"Sliggoo", 158},
        {"Snom", 37},
        {"Snorlax", 189},
        {"Steelix", 179},
        {"Stonjourner", 165},
        {"Stunfisk-Galar", 165},
        {"Stunky", 66},
        {"Sudowoodo", 144},
        {"Thievul", 159},
        {"Togedemaru", 152},
        {"Torkoal", 165},
        {"Toxicroak", 172},
        {"Trevenant", 166},
        {"Tsareena", 230},
        {"Turtonator", 170},
        {"Weavile", 179},
    };
    const auto it = EXPERIENCE.find(species);
    return it == EXPERIENCE.end() ? 0 : it->second;
}



}
}
}
