/*  AIPlaysAll AI Plays: the types, moves and species for the best move
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The numbers of generation 3 (moves 1 to 354, species 1 to 386, the type
 *  chart) are in the program already, for the AutoStory
 *  (PokemonFRLG_AutoStoryDex.h). Here is what that table does not say (what
 *  a move does besides its damage), and what was different in generations 1
 *  and 2: a handful of moves, the "Special" of generation 1, two species and
 *  four places of the type chart. The rest never changed: every number was
 *  held against the data of Red, Crystal and FireRed.
 *
 */

#include <algorithm>
#include <cctype>
#include <iterator>
#include "AIPlaysAll/AIPlaysAll_FrlgMemory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "ClaudePlays_BattleBrain.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace BattleBrain{

namespace Dex = NintendoSwitch::PokemonFRLG::AutoStoryDex;


namespace{

const char* const TYPE_NAMES[] = {
    "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel",
    "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark",
    "none",
};
const int TYPES = (int)Type::NONE;

//  The Dex has the "???" of Curse in the middle.
Type type_of(Dex::Type type){
    if (type == Dex::Type::MYSTERY){
        return Type::NONE;
    }
    return type < Dex::Type::MYSTERY ? (Type)(int)type : (Type)((int)type - 1);
}
Dex::Type dex_type(Type type){
    return type < Type::FIRE ? (Dex::Type)(int)type : (Dex::Type)((int)type + 1);
}

bool same_letters(const std::string& name, const char* other){
    size_t index = 0;
    for (; index < name.size() && other[index] != 0; index++){
        if (std::tolower((unsigned char)name[index]) != std::tolower((unsigned char)other[index])){
            return false;
        }
    }
    return index == name.size() && other[index] == 0;
}

//  "SAND-ATTACK" -> "Sand-Attack", "FARFETCH'D" -> "Farfetch'd".
std::string as_a_name(const char* capitals){
    std::string name = capitals;
    bool begins = true;
    for (char& ch : name){
        if (!begins){
            ch = (char)std::tolower((unsigned char)ch);
        }
        begins = ch == ' ' || ch == '-';
    }
    return name;
}


//  ------------------------------------------------------------------ effects

struct EffectLine{
    int number;
    Effect effect;
    int chance = 100;
    Stat stat = Stat::NONE;
    Stat second_stat = Stat::NONE;
    int stages = 0;
};

//  What a move does besides its damage, in generation 3 and, as far as they
//  have the move, before. Not in the list: damage only (or something that does
//  not count for the choice, such as a flinch).
const EffectLine EFFECTS[] = {
    {  3, Effect::TWO_TO_FIVE_HITS},                                    //  Doubleslap
    {  4, Effect::TWO_TO_FIVE_HITS},                                    //  Comet Punch
    {  7, Effect::BURNS, 10},                                           //  Fire Punch
    {  8, Effect::FREEZES, 10},                                         //  Ice Punch
    {  9, Effect::PARALYZES, 10},                                       //  Thunderpunch
    { 12, Effect::ONE_HIT_KO},                                          //  Guillotine
    { 13, Effect::CHARGES},                                             //  Razor Wind
    { 14, Effect::RAISES_STATS, 100, Stat::ATTACK, Stat::NONE, 2},      //  Swords Dance
    { 18, Effect::USELESS},                                             //  Whirlwind
    { 19, Effect::CHARGES},                                             //  Fly
    { 20, Effect::TRAPS},                                               //  Bind
    { 24, Effect::TWO_HITS},                                            //  Double Kick
    { 28, Effect::LOWERS_STATS, 100, Stat::ACCURACY, Stat::NONE, 1},    //  Sand-Attack
    { 31, Effect::TWO_TO_FIVE_HITS},                                    //  Fury Attack
    { 32, Effect::ONE_HIT_KO},                                          //  Horn Drill
    { 34, Effect::PARALYZES, 30},                                       //  Body Slam
    { 35, Effect::TRAPS},                                               //  Wrap
    { 36, Effect::RECOIL},                                              //  Take Down
    { 38, Effect::RECOIL},                                              //  Double-Edge
    { 39, Effect::LOWERS_STATS, 100, Stat::DEFENSE, Stat::NONE, 1},     //  Tail Whip
    { 40, Effect::POISONS, 30},                                         //  Poison Sting
    { 41, Effect::TWO_HITS},                                            //  Twineedle
    { 42, Effect::TWO_TO_FIVE_HITS},                                    //  Pin Missile
    { 43, Effect::LOWERS_STATS, 100, Stat::DEFENSE, Stat::NONE, 1},     //  Leer
    { 45, Effect::LOWERS_STATS, 100, Stat::ATTACK, Stat::NONE, 1},      //  Growl
    { 46, Effect::USELESS},                                             //  Roar
    { 47, Effect::PUTS_TO_SLEEP},                                       //  Sing
    { 48, Effect::CONFUSES},                                            //  Supersonic
    { 49, Effect::FIXED_DAMAGE},                                        //  Sonicboom
    { 50, Effect::USELESS},                                             //  Disable
    { 51, Effect::LOWERS_STATS, 10, Stat::DEFENSE, Stat::NONE, 1},      //  Acid
    { 52, Effect::BURNS, 10},                                           //  Ember
    { 53, Effect::BURNS, 10},                                           //  Flamethrower
    { 54, Effect::USELESS},                                             //  Mist
    { 58, Effect::FREEZES, 10},                                         //  Ice Beam
    { 59, Effect::FREEZES, 10},                                         //  Blizzard
    { 60, Effect::CONFUSES, 10},                                        //  Psybeam
    { 61, Effect::LOWERS_STATS, 10, Stat::SPEED, Stat::NONE, 1},        //  Bubblebeam
    { 62, Effect::LOWERS_STATS, 10, Stat::ATTACK, Stat::NONE, 1},       //  Aurora Beam
    { 63, Effect::RECHARGES},                                           //  Hyper Beam
    { 66, Effect::RECOIL},                                              //  Submission
    { 68, Effect::USELESS},                                             //  Counter
    { 69, Effect::LEVEL_DAMAGE},                                        //  Seismic Toss
    { 71, Effect::DRAINS},                                              //  Absorb
    { 72, Effect::DRAINS},                                              //  Mega Drain
    { 73, Effect::LEECH_SEED},                                          //  Leech Seed
    { 74, Effect::RAISES_STATS, 100, Stat::SP_ATTACK, Stat::NONE, 1},   //  Growth
    { 76, Effect::CHARGES},                                             //  Solarbeam
    { 77, Effect::POISONS},                                             //  Poisonpowder
    { 78, Effect::PARALYZES},                                           //  Stun Spore
    { 79, Effect::PUTS_TO_SLEEP},                                       //  Sleep Powder
    { 81, Effect::LOWERS_STATS, 100, Stat::SPEED, Stat::NONE, 1},       //  String Shot
    { 82, Effect::FIXED_DAMAGE},                                        //  Dragon Rage
    { 83, Effect::TRAPS},                                               //  Fire Spin
    { 84, Effect::PARALYZES, 10},                                       //  Thundershock
    { 85, Effect::PARALYZES, 10},                                       //  Thunderbolt
    { 86, Effect::PARALYZES},                                           //  Thunder Wave
    { 87, Effect::PARALYZES, 30},                                       //  Thunder
    { 90, Effect::ONE_HIT_KO},                                          //  Fissure
    { 91, Effect::CHARGES},                                             //  Dig
    { 92, Effect::POISONS},                                             //  Toxic
    { 93, Effect::CONFUSES, 10},                                        //  Confusion
    { 94, Effect::LOWERS_STATS, 10, Stat::SP_DEFENSE, Stat::NONE, 1},   //  Psychic
    { 95, Effect::PUTS_TO_SLEEP},                                       //  Hypnosis
    { 96, Effect::RAISES_STATS, 100, Stat::ATTACK, Stat::NONE, 1},      //  Meditate
    { 97, Effect::RAISES_STATS, 100, Stat::SPEED, Stat::NONE, 2},       //  Agility
    {100, Effect::USELESS},                                             //  Teleport
    {101, Effect::LEVEL_DAMAGE},                                        //  Night Shade
    {102, Effect::USELESS},                                             //  Mimic
    {103, Effect::LOWERS_STATS, 100, Stat::DEFENSE, Stat::NONE, 2},     //  Screech
    {104, Effect::RAISES_STATS, 100, Stat::EVASION, Stat::NONE, 1},     //  Double Team
    {105, Effect::HEALS_USER},                                          //  Recover
    {106, Effect::RAISES_STATS, 100, Stat::DEFENSE, Stat::NONE, 1},     //  Harden
    {107, Effect::RAISES_STATS, 100, Stat::EVASION, Stat::NONE, 1},     //  Minimize
    {108, Effect::LOWERS_STATS, 100, Stat::ACCURACY, Stat::NONE, 1},    //  Smokescreen
    {109, Effect::CONFUSES},                                            //  Confuse Ray
    {110, Effect::RAISES_STATS, 100, Stat::DEFENSE, Stat::NONE, 1},     //  Withdraw
    {111, Effect::RAISES_STATS, 100, Stat::DEFENSE, Stat::NONE, 1},     //  Defense Curl
    {112, Effect::RAISES_STATS, 100, Stat::DEFENSE, Stat::NONE, 2},     //  Barrier
    {113, Effect::RAISES_STATS, 100, Stat::SP_DEFENSE, Stat::NONE, 2},  //  Light Screen
    {114, Effect::USELESS},                                             //  Haze
    {115, Effect::RAISES_STATS, 100, Stat::DEFENSE, Stat::NONE, 2},     //  Reflect
    {116, Effect::USELESS},                                             //  Focus Energy
    {117, Effect::USELESS},                                             //  Bide
    {118, Effect::USELESS},                                             //  Metronome
    {119, Effect::USELESS},                                             //  Mirror Move
    {120, Effect::EXPLODES},                                            //  Selfdestruct
    {122, Effect::PARALYZES, 30},                                       //  Lick
    {123, Effect::POISONS, 40},                                         //  Smog
    {124, Effect::POISONS, 30},                                         //  Sludge
    {126, Effect::BURNS, 10},                                           //  Fire Blast
    {128, Effect::TRAPS},                                               //  Clamp
    {130, Effect::CHARGES},                                             //  Skull Bash
    {131, Effect::TWO_TO_FIVE_HITS},                                    //  Spike Cannon
    {132, Effect::LOWERS_STATS, 10, Stat::SPEED, Stat::NONE, 1},        //  Constrict
    {133, Effect::RAISES_STATS, 100, Stat::SP_DEFENSE, Stat::NONE, 2},  //  Amnesia
    {134, Effect::LOWERS_STATS, 100, Stat::ACCURACY, Stat::NONE, 1},    //  Kinesis
    {135, Effect::HEALS_USER},                                          //  Softboiled
    {137, Effect::PARALYZES},                                           //  Glare
    {138, Effect::DREAM_EATER},                                         //  Dream Eater
    {139, Effect::POISONS},                                             //  Poison Gas
    {140, Effect::TWO_TO_FIVE_HITS},                                    //  Barrage
    {141, Effect::DRAINS},                                              //  Leech Life
    {142, Effect::PUTS_TO_SLEEP},                                       //  Lovely Kiss
    {143, Effect::CHARGES},                                             //  Sky Attack
    {144, Effect::USELESS},                                             //  Transform
    {145, Effect::LOWERS_STATS, 10, Stat::SPEED, Stat::NONE, 1},        //  Bubble
    {146, Effect::CONFUSES, 20},                                        //  Dizzy Punch
    {147, Effect::PUTS_TO_SLEEP},                                       //  Spore
    {148, Effect::LOWERS_STATS, 100, Stat::ACCURACY, Stat::NONE, 1},    //  Flash
    {149, Effect::LEVEL_DAMAGE},                                        //  Psywave
    {150, Effect::USELESS},                                             //  Splash
    {151, Effect::RAISES_STATS, 100, Stat::DEFENSE, Stat::NONE, 2},     //  Acid Armor
    {153, Effect::EXPLODES},                                            //  Explosion
    {154, Effect::TWO_TO_FIVE_HITS},                                    //  Fury Swipes
    {155, Effect::TWO_HITS},                                            //  Bonemerang
    {156, Effect::HEALS_USER},                                          //  Rest
    {159, Effect::RAISES_STATS, 100, Stat::ATTACK, Stat::NONE, 1},      //  Sharpen
    {160, Effect::USELESS},                                             //  Conversion
    {161, Effect::PARALYZES, 20},                                       //  Tri Attack
    {162, Effect::HALF_OF_HP},                                          //  Super Fang
    {164, Effect::USELESS},                                             //  Substitute
    {165, Effect::RECOIL},                                              //  Struggle
    {166, Effect::USELESS},                                             //  Sketch
    {169, Effect::USELESS},                                             //  Spider Web
    {170, Effect::USELESS},                                             //  Mind Reader
    {171, Effect::USELESS},                                             //  Nightmare
    {172, Effect::BURNS, 10},                                           //  Flame Wheel
    {174, Effect::RAISES_STATS, 100, Stat::ATTACK, Stat::DEFENSE, 1},   //  Curse
    {176, Effect::USELESS},                                             //  Conversion 2
    {178, Effect::LOWERS_STATS, 100, Stat::SPEED, Stat::NONE, 2},       //  Cotton Spore
    {180, Effect::USELESS},                                             //  Spite
    {181, Effect::FREEZES, 10},                                         //  Powder Snow
    {182, Effect::USELESS},                                             //  Protect
    {184, Effect::LOWERS_STATS, 100, Stat::SPEED, Stat::NONE, 2},       //  Scary Face
    {186, Effect::CONFUSES},                                            //  Sweet Kiss
    {187, Effect::RAISES_STATS, 100, Stat::ATTACK, Stat::NONE, 6},      //  Belly Drum
    {188, Effect::POISONS, 30},                                         //  Sludge Bomb
    {189, Effect::LOWERS_STATS, 100, Stat::ACCURACY, Stat::NONE, 1},    //  Mud-Slap
    {190, Effect::LOWERS_STATS, 50, Stat::ACCURACY, Stat::NONE, 1},     //  Octazooka
    {191, Effect::USELESS},                                             //  Spikes
    {192, Effect::PARALYZES},                                           //  Zap Cannon
    {193, Effect::USELESS},                                             //  Foresight
    {194, Effect::USELESS},                                             //  Destiny Bond
    {195, Effect::USELESS},                                             //  Perish Song
    {196, Effect::LOWERS_STATS, 100, Stat::SPEED, Stat::NONE, 1},       //  Icy Wind
    {197, Effect::USELESS},                                             //  Detect
    {198, Effect::TWO_TO_FIVE_HITS},                                    //  Bone Rush
    {199, Effect::USELESS},                                             //  Lock-On
    {201, Effect::USELESS},                                             //  Sandstorm
    {202, Effect::DRAINS},                                              //  Giga Drain
    {203, Effect::USELESS},                                             //  Endure
    {204, Effect::LOWERS_STATS, 100, Stat::ATTACK, Stat::NONE, 2},      //  Charm
    {207, Effect::CONFUSES},                                            //  Swagger
    {208, Effect::HEALS_USER},                                          //  Milk Drink
    {209, Effect::PARALYZES, 30},                                       //  Spark
    {211, Effect::RAISES_STATS, 10, Stat::DEFENSE, Stat::NONE, 1},      //  Steel Wing
    {212, Effect::USELESS},                                             //  Mean Look
    {213, Effect::USELESS},                                             //  Attract
    {214, Effect::USELESS},                                             //  Sleep Talk
    {215, Effect::USELESS},                                             //  Heal Bell
    {219, Effect::USELESS},                                             //  Safeguard
    {220, Effect::USELESS},                                             //  Pain Split
    {221, Effect::BURNS, 50},                                           //  Sacred Fire
    {223, Effect::CONFUSES},                                            //  Dynamicpunch
    {225, Effect::PARALYZES, 30},                                       //  Dragonbreath
    {226, Effect::USELESS},                                             //  Baton Pass
    {227, Effect::USELESS},                                             //  Encore
    {230, Effect::LOWERS_STATS, 100, Stat::EVASION, Stat::NONE, 1},     //  Sweet Scent
    {231, Effect::LOWERS_STATS, 30, Stat::DEFENSE, Stat::NONE, 1},      //  Iron Tail
    {232, Effect::RAISES_STATS, 10, Stat::ATTACK, Stat::NONE, 1},       //  Metal Claw
    {234, Effect::HEALS_USER},                                          //  Morning Sun
    {235, Effect::HEALS_USER},                                          //  Synthesis
    {236, Effect::HEALS_USER},                                          //  Moonlight
    {240, Effect::USELESS},                                             //  Rain Dance
    {241, Effect::USELESS},                                             //  Sunny Day
    {242, Effect::LOWERS_STATS, 20, Stat::SP_DEFENSE, Stat::NONE, 1},   //  Crunch
    {243, Effect::USELESS},                                             //  Mirror Coat
    {244, Effect::USELESS},                                             //  Psych Up
    {247, Effect::LOWERS_STATS, 20, Stat::SP_DEFENSE, Stat::NONE, 1},   //  Shadow Ball
    {248, Effect::CHARGES},                                             //  Future Sight
    {249, Effect::LOWERS_STATS, 50, Stat::DEFENSE, Stat::NONE, 1},      //  Rock Smash
    {250, Effect::TRAPS},                                               //  Whirlpool
    {254, Effect::USELESS},                                             //  Stockpile
    {255, Effect::USELESS},                                             //  Spit Up
    {256, Effect::USELESS},                                             //  Swallow
    {257, Effect::BURNS, 10},                                           //  Heat Wave
    {258, Effect::USELESS},                                             //  Hail
    {259, Effect::USELESS},                                             //  Torment
    {260, Effect::CONFUSES},                                            //  Flatter
    {261, Effect::BURNS},                                               //  Will-O-Wisp
    {262, Effect::USELESS},                                             //  Memento
    {266, Effect::USELESS},                                             //  Follow Me
    {267, Effect::USELESS},                                             //  Nature Power
    {268, Effect::USELESS},                                             //  Charge
    {269, Effect::USELESS},                                             //  Taunt
    {270, Effect::USELESS},                                             //  Helping Hand
    {271, Effect::USELESS},                                             //  Trick
    {272, Effect::USELESS},                                             //  Role Play
    {273, Effect::HEALS_USER},                                          //  Wish
    {274, Effect::USELESS},                                             //  Assist
    {275, Effect::USELESS},                                             //  Ingrain
    {277, Effect::USELESS},                                             //  Magic Coat
    {278, Effect::USELESS},                                             //  Recycle
    {281, Effect::PUTS_TO_SLEEP},                                       //  Yawn
    {285, Effect::USELESS},                                             //  Skill Swap
    {286, Effect::USELESS},                                             //  Imprison
    {287, Effect::USELESS},                                             //  Refresh
    {288, Effect::USELESS},                                             //  Grudge
    {289, Effect::USELESS},                                             //  Snatch
    {291, Effect::CHARGES},                                             //  Dive
    {292, Effect::TWO_TO_FIVE_HITS},                                    //  Arm Thrust
    {293, Effect::USELESS},                                             //  Camouflage
    {294, Effect::RAISES_STATS, 100, Stat::SP_ATTACK, Stat::NONE, 2},   //  Tail Glow
    {295, Effect::LOWERS_STATS, 50, Stat::SP_DEFENSE, Stat::NONE, 1},   //  Luster Purge
    {296, Effect::LOWERS_STATS, 50, Stat::SP_ATTACK, Stat::NONE, 1},    //  Mist Ball
    {297, Effect::LOWERS_STATS, 100, Stat::ATTACK, Stat::NONE, 2},      //  Featherdance
    {298, Effect::CONFUSES},                                            //  Teeter Dance
    {299, Effect::BURNS, 10},                                           //  Blaze Kick
    {300, Effect::USELESS},                                             //  Mud Sport
    {303, Effect::HEALS_USER},                                          //  Slack Off
    {305, Effect::POISONS, 30},                                         //  Poison Fang
    {306, Effect::LOWERS_STATS, 50, Stat::DEFENSE, Stat::NONE, 1},      //  Crush Claw
    {307, Effect::RECHARGES},                                           //  Blast Burn
    {308, Effect::RECHARGES},                                           //  Hydro Cannon
    {309, Effect::RAISES_STATS, 20, Stat::ATTACK, Stat::NONE, 1},       //  Meteor Mash
    {312, Effect::USELESS},                                             //  Aromatherapy
    {313, Effect::LOWERS_STATS, 100, Stat::SP_DEFENSE, Stat::NONE, 2},  //  Fake Tears
    {316, Effect::USELESS},                                             //  Odor Sleuth
    {317, Effect::LOWERS_STATS, 100, Stat::SPEED, Stat::NONE, 1},       //  Rock Tomb
    {319, Effect::LOWERS_STATS, 100, Stat::SP_DEFENSE, Stat::NONE, 2},  //  Metal Sound
    {320, Effect::PUTS_TO_SLEEP},                                       //  Grasswhistle
    {321, Effect::LOWERS_STATS, 100, Stat::ATTACK, Stat::DEFENSE, 1},   //  Tickle
    {322, Effect::RAISES_STATS, 100, Stat::DEFENSE, Stat::SP_DEFENSE, 1},//  Cosmic Power
    {324, Effect::CONFUSES, 10},                                        //  Signal Beam
    {328, Effect::TRAPS},                                               //  Sand Tomb
    {329, Effect::ONE_HIT_KO},                                          //  Sheer Cold
    {330, Effect::LOWERS_STATS, 30, Stat::ACCURACY, Stat::NONE, 1},     //  Muddy Water
    {331, Effect::TWO_TO_FIVE_HITS},                                    //  Bullet Seed
    {333, Effect::TWO_TO_FIVE_HITS},                                    //  Icicle Spear
    {334, Effect::RAISES_STATS, 100, Stat::DEFENSE, Stat::NONE, 2},     //  Iron Defense
    {335, Effect::USELESS},                                             //  Block
    {336, Effect::RAISES_STATS, 100, Stat::ATTACK, Stat::NONE, 1},      //  Howl
    {338, Effect::RECHARGES},                                           //  Frenzy Plant
    {339, Effect::RAISES_STATS, 100, Stat::ATTACK, Stat::DEFENSE, 1},   //  Bulk Up
    {340, Effect::CHARGES},                                             //  Bounce
    {341, Effect::LOWERS_STATS, 100, Stat::SPEED, Stat::NONE, 1},       //  Mud Shot
    {342, Effect::POISONS, 10},                                         //  Poison Tail
    {344, Effect::RECOIL},                                              //  Volt Tackle
    {346, Effect::USELESS},                                             //  Water Sport
    {347, Effect::RAISES_STATS, 100, Stat::SP_ATTACK, Stat::SP_DEFENSE, 1},//  Calm Mind
    {349, Effect::RAISES_STATS, 100, Stat::ATTACK, Stat::SPEED, 1},     //  Dragon Dance
    {350, Effect::TWO_TO_FIVE_HITS},                                    //  Rock Blast
    {352, Effect::CONFUSES, 20},                                        //  Water Pulse
    {353, Effect::CHARGES},                                             //  Doom Desire
};

//  What was different in generation 1.
const EffectLine EFFECTS_1[] = {
    { 40, Effect::POISONS, 20},                                         //  Poison Sting
    { 51, Effect::LOWERS_STATS, 33, Stat::DEFENSE, Stat::NONE, 1},      //  Acid
    { 61, Effect::LOWERS_STATS, 33, Stat::SPEED, Stat::NONE, 1},        //  Bubblebeam
    { 62, Effect::LOWERS_STATS, 33, Stat::ATTACK, Stat::NONE, 1},       //  Aurora Beam
    { 74, Effect::RAISES_STATS, 100, Stat::SP_ATTACK, Stat::SP_DEFENSE, 1},//  Growth
    { 87, Effect::PARALYZES, 10},                                       //  Thunder
    { 94, Effect::LOWERS_STATS, 33, Stat::SP_ATTACK, Stat::SP_DEFENSE, 1},//  Psychic
    {124, Effect::POISONS, 40},                                         //  Sludge
    {126, Effect::BURNS, 30},                                           //  Fire Blast
    {132, Effect::LOWERS_STATS, 33, Stat::SPEED, Stat::NONE, 1},        //  Constrict
    {133, Effect::RAISES_STATS, 100, Stat::SP_ATTACK, Stat::SP_DEFENSE, 2},//  Amnesia
    {145, Effect::LOWERS_STATS, 33, Stat::SPEED, Stat::NONE, 1},        //  Bubble
    {146, Effect::NONE},                                                //  Dizzy Punch
    {161, Effect::NONE},                                                //  Tri Attack
};

const EffectLine* effect_line(Generation generation, int number){
    if (generation == Generation::RED_BLUE_YELLOW){
        for (const EffectLine& line : EFFECTS_1){
            if (line.number == number){
                return &line;
            }
        }
    }
    const EffectLine* const found = std::lower_bound(
        std::begin(EFFECTS), std::end(EFFECTS), number,
        [](const EffectLine& line, int wanted){ return line.number < wanted; }
    );
    return found != std::end(EFFECTS) && found->number == number ? found : nullptr;
}


//  ------------------------------------------------------------------- values

//  What was different in generation 2 and before it (all of it), and in
//  generation 1 only.
struct ValueLine{
    int number;
    Type type;
    int power;
    int accuracy;
    int pp;
};
const ValueLine VALUES_2[] = {
    { 13, Type::NORMAL,    80,  75, 10},    //  Razor Wind
    { 67, Type::FIGHTING,  50,  90, 20},    //  Low Kick
};
const ValueLine VALUES_1[] = {
    {  2, Type::NORMAL,    50, 100, 25},    //  Karate Chop
    { 16, Type::NORMAL,    40, 100, 35},    //  Gust
    { 17, Type::FLYING,    35, 100, 35},    //  Wing Attack
    { 18, Type::NORMAL,     0,  85, 20},    //  Whirlwind
    { 28, Type::NORMAL,     0, 100, 15},    //  Sand-Attack
    { 38, Type::NORMAL,   100, 100, 15},    //  Double-Edge
    { 44, Type::NORMAL,    60, 100, 25},    //  Bite
    { 59, Type::ICE,      120,  90,  5},    //  Blizzard
    { 88, Type::ROCK,      50,  65, 15},    //  Rock Throw
    { 91, Type::GROUND,   100, 100, 10},    //  Dig
    {120, Type::NORMAL,   130, 100,  5},    //  Selfdestruct
    {153, Type::NORMAL,   170, 100,  5},    //  Explosion
    {165, Type::NORMAL,    50, 100, 10},    //  Struggle
};

//  Moves whose power differs every time: what they usually have. (Flail,
//  Reversal, Eruption and Water Spout are worked out from the HP.)
struct NumberLine{
    int number;
    int value;
};
const NumberLine USUAL_POWER[] = {
    { 67, 60},      //  Low Kick (by weight, since generation 3)
    {175, 40},      //  Flail
    {179, 40},      //  Reversal
    {216, 70},      //  Return
    {217, 50},      //  Present
    {218, 40},      //  Frustration
    {222, 70},      //  Magnitude
    {237, 50},      //  Hidden Power
};

//  Who goes first whatever the speed. The others: 0.
const NumberLine PRIORITY_1[] = {
    { 68, -1},      //  Counter
    { 98,  1},      //  Quick Attack
};
const NumberLine PRIORITY_2[] = {
    { 18, -1}, { 46, -1},               //  Whirlwind, Roar
    { 68, -1}, {243, -1},               //  Counter, Mirror Coat
    { 98,  1}, {183,  1}, {245,  1},    //  Quick Attack, Mach Punch, Extremespeed
    {182,  2}, {197,  2}, {203,  2},    //  Protect, Detect, Endure
    {233, -1},                          //  Vital Throw
};
const NumberLine PRIORITY_3[] = {
    { 18, -6}, { 46, -6},
    { 68, -5}, {243, -5},
    { 98,  1}, {183,  1}, {245,  1},
    {182,  3}, {197,  3}, {203,  3},
    {233, -1},
    {252,  1},                          //  Fake Out
    {264, -3}, {279, -4},               //  Focus Punch, Revenge
    {266,  3}, {270,  5},               //  Follow Me, Helping Hand
    {277,  4}, {289,  4},               //  Magic Coat, Snatch
};

//  Often a critical hit.
const int OFTEN_CRITICAL_1[] = {
    2, 75, 152, 163,                    //  Karate Chop, Razor Leaf, Crabhammer, Slash
};
const int OFTEN_CRITICAL_2[] = {
    2, 13, 75, 152, 163, 177, 238,      //  And Razor Wind, Aeroblast, Cross Chop
};
const int OFTEN_CRITICAL_3[] = {
    2, 13, 75, 152, 163, 177, 238,
    143, 299, 314, 342, 348,            //  Sky Attack, Blaze Kick, Air Cutter, Poison Tail, Leaf Blade
};

template <size_t SIZE>
const ValueLine* value_line(const ValueLine (&lines)[SIZE], int number){
    for (const ValueLine& line : lines){
        if (line.number == number){
            return &line;
        }
    }
    return nullptr;
}
template <size_t SIZE>
int number_of(const NumberLine (&lines)[SIZE], int number, int otherwise){
    for (const NumberLine& line : lines){
        if (line.number == number){
            return line.value;
        }
    }
    return otherwise;
}
template <size_t SIZE>
bool is_in(const int (&numbers)[SIZE], int number){
    return std::find(std::begin(numbers), std::end(numbers), number) != std::end(numbers);
}


//  ------------------------------------------------------------------ species

//  Generation 1: attack, defense and speed are what they are now, and this is
//  the one "Special" of numbers 1 to 151.
const int SPECIAL_1[] = {
     65,  80, 100,  50,  65,  85,  50,  65,  85,  20,   //  1 to 10
     25,  80,  20,  25,  45,  35,  50,  70,  25,  50,   //  11 to 20
     31,  61,  40,  65,  50,  90,  30,  55,  40,  55,   //  21 to 30
     75,  40,  55,  75,  60,  85,  65, 100,  25,  50,   //  31 to 40
     40,  75,  75,  85, 100,  55,  80,  40,  90,  45,   //  41 to 50
     70,  40,  65,  50,  80,  35,  60,  50,  80,  40,   //  51 to 60
     50,  70, 105, 120, 135,  35,  50,  65,  70,  85,   //  61 to 70
    100, 100, 120,  30,  45,  55,  65,  80,  40,  80,   //  71 to 80
     95, 120,  58,  35,  60,  70,  95,  40,  65,  45,   //  81 to 90
     85, 100, 115, 130,  30,  90, 115,  25,  50,  55,   //  91 to 100
     80,  60, 125,  40,  50,  35,  35,  60,  60,  85,   //  101 to 110
     30,  45, 105, 100,  40,  70,  95,  50,  80,  70,   //  111 to 120
    100, 100,  55,  95,  85,  85,  55,  70,  20, 100,   //  121 to 130
     95,  48,  65, 110, 110, 110,  75,  90, 115,  45,   //  131 to 140
     70,  60,  65, 125, 125, 125,  50,  70, 100, 154,   //  141 to 150
    100,                                                //  151 to 151
};
static_assert(std::size(SPECIAL_1) == 151);

//  Where a species is in the Dex: 1 to 251 in the order of the National Dex,
//  then Hoenn's in the order of the game.
const Dex::SpeciesInfo* species_info(int national_dex){
    const std::vector<Dex::SpeciesInfo>& all = Dex::species();
    if (national_dex >= 1 && national_dex <= 251){
        return (size_t)national_dex <= all.size() ? &all[(size_t)national_dex - 1] : nullptr;
    }
    for (int number = 277; number <= 411; number++){
        if (FrlgMemory::national_dex((uint16_t)number) == national_dex){
            const size_t index = (size_t)(number - 277 + 251);
            return index < all.size() ? &all[index] : nullptr;
        }
    }
    return nullptr;
}

}



const char* type_name(Type type){
    const int index = (int)type;
    return TYPE_NAMES[index >= 0 && index < TYPES ? index : TYPES];
}

Type type_by_name(const std::string& name){
    for (int index = 0; index < TYPES; index++){
        if (same_letters(name, TYPE_NAMES[index])){
            return (Type)index;
        }
    }
    //  As the games of generation 3 shorten them.
    if (same_letters(name, "FIGHT")){
        return Type::FIGHTING;
    }
    if (same_letters(name, "ELECTR")){
        return Type::ELECTRIC;
    }
    if (same_letters(name, "PSYCHC")){
        return Type::PSYCHIC;
    }
    return Type::NONE;
}

static double effect_on_one(Generation generation, Type attack, Type defender){
    if (attack == Type::NONE || defender == Type::NONE){
        return 1;
    }
    if (generation == Generation::RED_BLUE_YELLOW){
        //  No Steel and no Dark yet, and four places that changed.
        if (attack == Type::STEEL || attack == Type::DARK || defender == Type::STEEL || defender == Type::DARK){
            return 1;
        }
        if (attack == Type::GHOST && defender == Type::PSYCHIC){
            return 0;
        }
        if (attack == Type::BUG && defender == Type::POISON){
            return 2;
        }
        if (attack == Type::POISON && defender == Type::BUG){
            return 2;
        }
        if (attack == Type::ICE && defender == Type::FIRE){
            return 1;
        }
    }
    return Dex::type_multiplier_x10(dex_type(attack), dex_type(defender)) / 10.0;
}

double effectiveness(Generation generation, Type attack, Type first, Type second){
    return effect_on_one(generation, attack, first) *
        (second == first ? 1 : effect_on_one(generation, attack, second));
}

int moves_in(Generation generation){
    return
        generation == Generation::RED_BLUE_YELLOW ? 165 :
        generation == Generation::GOLD_SILVER_CRYSTAL ? 251 :
        354;
}
int species_in(Generation generation){
    return
        generation == Generation::RED_BLUE_YELLOW ? 151 :
        generation == Generation::GOLD_SILVER_CRYSTAL ? 251 :
        386;
}

Move move_by_number(Generation generation, int number){
    Move move;
    const std::vector<Dex::MoveInfo>& all = Dex::moves();
    if (number < 1 || number > moves_in(generation) || (size_t)number > all.size()){
        return move;
    }
    const Dex::MoveInfo& info = all[(size_t)number - 1];
    move.number = number;
    move.name = as_a_name(info.name);
    move.type = type_of(info.type);
    move.power = number_of(USUAL_POWER, number, info.power);
    move.accuracy = info.accuracy;
    move.pp = info.pp;

    const ValueLine* line = nullptr;
    if (generation == Generation::RED_BLUE_YELLOW){
        line = value_line(VALUES_1, number);
    }
    if (line == nullptr && generation != Generation::RUBY_TO_EMERALD){
        line = value_line(VALUES_2, number);
    }
    if (line != nullptr){
        move.type = line->type;
        move.power = line->power;
        move.accuracy = line->accuracy;
        move.pp = line->pp;
    }

    if (const EffectLine* effect = effect_line(generation, number)){
        move.effect = effect->effect;
        move.effect_chance = effect->chance;
        move.stat = effect->stat;
        move.second_stat = effect->second_stat;
        move.stages = effect->stages;
    }
    switch (move.effect){
    case Effect::FIXED_DAMAGE:
        move.fixed = number == 49 ? 20 : 40;    //  Sonicboom, Dragon Rage
        move.power = 0;
        break;
    case Effect::LEVEL_DAMAGE:
    case Effect::HALF_OF_HP:
    case Effect::ONE_HIT_KO:
    case Effect::USELESS:
        //  (The table has a 1 there, for the game's own use.)
        move.power = 0;
        break;
    default:
        break;
    }
    if (move.power <= 1){
        move.power = 0;
    }

    switch (generation){
    case Generation::RED_BLUE_YELLOW:
        move.priority = number_of(PRIORITY_1, number, 0);
        move.often_critical = is_in(OFTEN_CRITICAL_1, number);
        break;
    case Generation::GOLD_SILVER_CRYSTAL:
        move.priority = number_of(PRIORITY_2, number, 0);
        move.often_critical = is_in(OFTEN_CRITICAL_2, number);
        break;
    default:
        move.priority = number_of(PRIORITY_3, number, 0);
        move.often_critical = is_in(OFTEN_CRITICAL_3, number);
        break;
    }
    return move;
}

Species species_by_number(Generation generation, int national_dex){
    Species species;
    if (national_dex < 1 || national_dex > species_in(generation)){
        return species;
    }
    const Dex::SpeciesInfo* const info = species_info(national_dex);
    if (info == nullptr){
        return species;
    }
    species.name =
        national_dex == 29 ? "Nidoran F" :
        national_dex == 32 ? "Nidoran M" :
        as_a_name(info->name);
    species.first = type_of(info->type1);
    species.second = info->type2 == info->type1 ? Type::NONE : type_of(info->type2);
    species.hp = info->hp;
    species.attack = info->attack;
    species.defense = info->defense;
    species.speed = info->speed;
    species.sp_attack = info->sp_attack;
    species.sp_defense = info->sp_defense;
    if (generation == Generation::RED_BLUE_YELLOW){
        species.sp_attack = species.sp_defense = SPECIAL_1[national_dex - 1];
        if (species.second == Type::STEEL){
            species.second = Type::NONE;    //  Magnemite and Magneton
        }
    }
    return species;
}


}
}
}
}
