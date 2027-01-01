/*  AIPlaysAll: the story of a Game Boy Pokemon game, as data
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The types of the generated stories (GameBoyStory_RedBlueYellowData.h and
 *  GameBoyStory_GoldSilverCrystalData.h). The stories are written by hand in
 *  SerialPrograms/Tools/GBStoryGen/Source/Spec_*.cpp, by names; the generator
 *  looks the numbers up in the disassemblies (pret/pokered and the others),
 *  checks every place and every condition against their maps and scripts, and
 *  writes these tables.
 *
 *  As the stories of FireRed and Emerald they are chapters, segments and
 *  steps. What is different: the memory of these games can be read
 *  (GameBoyStory_Side.h). A step therefore says where to go and what to do
 *  there, and by which "conditions" the game shows that it is done, and the
 *  program finds the way itself, from wherever the player stands. A step whose
 *  conditions hold already is left out. So a story can go on from any save, and
 *  after a battle that was lost.
 *
 *  Flat constant arrays that refer to each other by index: the large generated
 *  files compile quickly and need nothing at run time.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_GameBoyStory_Script_H
#define PokemonAutomation_AIPlaysAll_GameBoyStory_Script_H

#include <stddef.h>
#include <stdint.h>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace GameBoyStory{


const uint16_t NO_MAP = 0xffff;


enum class What : uint8_t{
    EVENT,      //  The event flag number a is set.
    GONE,       //  Red, Blue, Yellow: the thing with the toggle a is not there (any more).
                //  Gold, Silver, Crystal: the same as EVENT.
    ITEM,       //  At least b of the item a are in the bag.
    BADGE,      //  The badge a is had (0 to 7; Kanto's in Gold, Silver, Crystal: 8 to 15).
    MAP,        //  The player is on the map a.
    SPECIES,    //  The species a (National Dex), or what it became, is in the team.
    MOVE,       //  Somebody in the team knows the move a.
    LEVEL,      //  The first Pokemon of the team is at level a or higher.
    TOWN,       //  FLY goes to the town with the number a (its bit): it was visited.
    MONEY,      //  At least a hundred times a.
    HALL,       //  The Hall of Fame was reached.
    TEAM,       //  At least a Pokemon are in the team.
};
struct Condition{
    What what;
    bool is_not;            //  It holds when this is not so.
    //  The conditions of one group have to hold together. One group is enough.
    uint8_t group;
    uint16_t a;
    uint16_t b;
};


enum class StepType : uint8_t{
    WALK,       //  To (x, y) on the map; x < 0: anywhere on it. What comes on the way or
                //  begins there (a text, a scene, a battle) is played through; "text": the
                //  answers to its questions, "YES|NO".
    TALK,       //  Up to the person number "person" of the map (as the game counts them,
                //  from 1), or without one to what is on (x, y): A, and the text is read;
                //  "text": the answers. An item ball is picked up this way, and who
                //  battles is battled.
    HEAL,       //  To the nearest Pokemon Center, and the team healed.
    BUY,        //  At the clerk "person" of the map: until b of the item a are in the bag,
                //  or the money is out (c: this much, in hundreds, is kept).
    SELL,       //  At the clerk "person" of the map: all of the item a.
    TEACH,      //  The TM or HM a to the first of the Pokemon "text" ("LEAD|PARAS|ODDISH",
                //  families; LEAD: the first one of the team) that is there and can learn it.
    USE,        //  The item a on a Pokemon ("text", as above) or, with a place (person, or x
                //  and y), in front of it.
    CATCH,      //  One of the species "text" ("ODDISH|BELLSPROUT", as they are named, no
                //  families), wild around (x, y) on the map: in its grass or cave. a: the
                //  balls there have to be, at least one.
    TRAIN,      //  The first of the team to level a, with the wild Pokemon around (x, y) on
                //  the map.
    FIELD,      //  "text" is a move that is used outside of battles. CUT, SURF, WHIRLPOOL,
                //  WATERFALL, ROCK SMASH, HEADBUTT: at what is on (x, y). FLASH: here. FLY:
                //  to the town with the map a. STRENGTH: pushes the boulder "person" of the
                //  map (that starts at x, y) to (a, b).
    ELEVATOR,   //  In the elevator that the map is: to the floor "text" ("B4F").
    LEAD,       //  The first of the Pokemon "text" that is there goes to the front.
    CHOOSE,     //  "text": words that are picked in menus, one after the other.
    SAVE,       //  In the game.
    PUZZLE,     //  a: a Puzzle.
};
enum class Puzzle : uint16_t{
    VERMILION_CANS = 1,     //  The two switches in the trash cans of Lt. Surge's gym.
    CINNABAR_QUIZ = 2,      //  The question machine at (x, y) of Blaine's gym: "b" is the answer (1: yes).
    GOLDENROD_SWITCHES = 3, //  The doors of the Goldenrod City underground.
    POKE_FLUTE_RADIO = 4,   //  On (x, y) the Pokegear's radio is tuned to the Poke Flute's station: Vermilion City's Snorlax.
};

//  StepType flags.
enum StepFlags : uint8_t{
    STEP_OPTIONAL = 1,      //  When it cannot be done, the story goes on without it.
    STEP_CATCH = 2,         //  The Pokemon that stands there is to be caught, not beaten.
    STEP_NO_CENTER = 4,     //  No way back to a Pokemon Center from here: items heal.
    STEP_FIGHT_WILD = 8,    //  Wild Pokemon on the way are fought, also strong ones.
    STEP_ONCE = 16,         //  Has no conditions that count later: only within its segment.
    STEP_STILL = 32,        //  Done only as long as its conditions hold: who loses has to beat the Elite Four again.
};

struct Step{
    StepType type;
    uint8_t starters;       //  For whom: bit 0 to 2, the order of StoryScript::starters.
    uint8_t editions;       //  For which: bit 0 to 2, the order of StoryScript::editions.
    uint8_t flags;          //  StepFlags
    uint16_t map;
    int16_t x;
    int16_t y;
    uint8_t person;
    uint16_t a;
    uint16_t b;
    uint16_t c;
    const char* text;
    //  For the log, the stream and the guide: "Brock", "the parcel at the mart".
    const char* label;
    //  It is done when these hold. None: when it was carried out.
    uint32_t first_condition;
    uint16_t condition_count;
};

struct Segment{
    const char* id;         //  "C1_03_BROCK"
    const char* title;      //  "Defeat Brock (Boulder Badge)"
    uint8_t chapter;
    uint32_t first_step;
    uint16_t step_count;
    //  The whole segment is done: it is left out.
    uint32_t first_condition;
    uint16_t condition_count;
    //  Where the team trains when a battle of this segment was lost: a place with
    //  wild Pokemon.
    uint16_t train_map;
    int16_t train_x;
    int16_t train_y;
};

struct StoryScript{
    const char* game;               //  "Pokemon Red and Blue"
    const char* source;             //  "pret/pokered fb444ff"
    const char* const* starters;    //  "BULBASAUR", ...
    size_t starter_count;
    const char* const* editions;    //  "Red", "Blue"
    size_t edition_count;
    const char* const* chapters;    //  By number
    size_t chapter_count;
    const char* const* badges;      //  In the order of the story: "Boulder", ...
    size_t badge_count;
    const Segment* segments;
    size_t segment_count;
    const Step* steps;
    size_t step_count;
    const Condition* conditions;
    size_t condition_count;
};


}
}
}
#endif
