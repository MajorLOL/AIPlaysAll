/*  AIPlaysAll Auto Story of the DS games: the story file
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The story as a generator wrote it (SerialPrograms/Tools/SinnohStoryGen,
 *  format "aiplaysall-ds-story/1"): checkpoints, the steps of each, and tile by
 *  tile what the player does and what has to come of it. This reads the file
 *  and checks it, so that nobody who uses it has to. Ids of maps, people,
 *  scripts, trainers, items, moves, species, flags and vars are the game's own
 *  numbers. Qt-free.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_StoryFile_H
#define PokemonAutomation_AIPlaysAll_DsStory_StoryFile_H

#include <stddef.h>
#include <stdint.h>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "DsStory_Memory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


//
//  Places
//

struct StorySpot{
    uint16_t map = 0;
    int x = 0;
    int z = 0;
    //  In half tiles, as the game keeps it for people. Only where floors lie
    //  above each other: the Distortion World.
    std::optional<int> level;

    Place place() const{ return Place{map, x, z}; }
    bool operator==(const StorySpot&) const = default;
};
std::string to_string(const StorySpot& spot);

//  Which side of the world the player's feet are on. Everywhere but in the
//  Distortion World that is the floor.
enum class WorldSide : uint8_t{ FLOOR, WEST_WALL, EAST_WALL, CEILING };

//  So many tiles one way. The direction is the one on the D-pad.
struct StoryRun{
    Facing direction = Facing::UP;
    int tiles = 0;

    bool operator==(const StoryRun&) const = default;
};
//  One press of the D-pad leads so much further on that side of the world.
void add_step(StorySpot& spot, WorldSide side, Facing direction, int tiles = 1);


//
//  A path
//

enum class PathKind : uint8_t{
    //  What the player does.
    WALK,               //  "runs", "side"
    JUMP,               //  one press over a ledge: "runs"
    SLIDE,              //  one press on ice or mud: "runs"; with "told" it ends at "spot"
    PUSH,               //  one press against a boulder: "direction"; "spot" the player after it
    PRESS_A,            //  "direction", "spot" the tile looked at, "script", "object", "move"
    WARP,               //  "number", "spot", "enters"
    BICYCLE,            //  "on"
    CHOOSE_STARTER,
    SHOP,
    HOP,                //  onto another side: "direction", "spot", "side"
    CASCADE,            //  into the falling water: "direction", "spot"
    //  What comes of it.
    CARRIED,            //  "runs"
    LIFT,               //  "direction", "spot"
    RIDE,               //  "spot"
    ELEVATOR,           //  "spot"
    MAP,                //  "spot"
    TRIGGER,            //  "number", "spot"
    SCENE,              //  "number"
    MESSAGES,           //  "number"
    QUESTION,           //  "question"
    BATTLE,             //  "battle"
    ITEM,               //  "item"
    HEAL,
    BADGE,              //  "number"
    EGG,                //  "number": species
    FALLS,              //  "number": the boulder
    SHOW,
    HALL_OF_FAME,
};

struct StoryQuestion{
    uint16_t bank = 0;
    uint16_t message = 0;
    bool yes_no = true;
    int line = 0;               //  which one to choose, from 0
    int answer = 0;             //  what the script gets

    bool operator==(const StoryQuestion&) const = default;
};

struct StoryBattle{
    //  FIRST: the wild one of Diamond and Pearl, before the player has a bag. It
    //  may be lost.
    enum class Kind : uint8_t{ TRAINER, DOUBLE, TAG, LEGENDARY, FIRST };
    Kind kind = Kind::TRAINER;
    std::vector<uint16_t> trainers;
    uint16_t partner = 0;
    bool seen_by = false;       //  they see the player on the way
    bool perhaps = false;       //  and may miss him
    bool hard = false;          //  has to be won with all that the bag has
    bool save_pp = false;       //  the PP have to last for the next one too
    uint16_t species = 0;       //  LEGENDARY, FIRST
    uint8_t level = 0;

    bool operator==(const StoryBattle&) const = default;
};

struct PathEntry{
    PathKind kind = PathKind::WALK;
    std::vector<StoryRun> runs;
    WorldSide side = WorldSide::FLOOR;
    Facing direction = Facing::UP;
    bool on = false;            //  BICYCLE
    bool by_step = false;       //  WARP: the last tile of the walk was it
    bool told = false;          //  SLIDE: "spot" is known
    StorySpot spot;
    int number = 0;
    uint16_t script = 0;        //  PRESS_A
    int object = -1;            //  PRESS_A: local id of the person, -1 none
    uint16_t move = 0;          //  PRESS_A: the field move that it asks for, 0 none
    StoryQuestion question;
    StoryBattle battle;
    ItemStack item;

    bool operator==(const PathEntry&) const = default;
};
using StoryPath = std::vector<PathEntry>;

//  The player does it. Everything else comes by itself.
bool is_done_by_player(PathKind kind);

//  Where the player is while a path is followed on paper.
struct PathCursor{
    StorySpot spot;
    WorldSide side = WorldSide::FLOOR;
};
void advance(PathCursor& cursor, const PathEntry& entry);


//
//  Steps and checkpoints
//

enum class StepKind : uint8_t{
    NEW_GAME, OPTIONS, GO, WARP, WALK, TALK, CHECK, TRIGGER, PRESS, PUSH,
    HEAL, MEND, ITEM, BUY, CATCH, TEACH, TRAIN, BICYCLE, DOORS, USE_ITEM,
};
const char* to_string(StepKind kind);

struct StoryDoor{
    int door = 0;
    StoryPath path;
};
struct StoryRival{              //  a trainer beside the way
    int object = -1;
    uint16_t trainer = 0;
};
struct StoryPurchase{
    ItemStack item;
    uint32_t price = 0;
};

struct StoryStep{
    StepKind kind = StepKind::GO;
    std::string text;
    StorySpot from;
    StorySpot to;
    Facing to_facing = Facing::DOWN;
    StoryPath path;
    //  The player is on the Bicycle when the step starts.
    bool bicycle = false;
    //  The generator could not play it: a person has to.
    bool manual = false;

    std::vector<StoryRival> beat;           //  TALK: who must be beaten at its end
    std::vector<StoryPurchase> list;        //  BUY
    std::vector<StorySpot> grass;           //  CATCH, TRAIN
    uint16_t species = 0;                   //  CATCH
    uint16_t ball = 0;                      //  CATCH
    int balls = 0;                          //  CATCH: that are there for sure
    int level = 0;                          //  TRAIN
    std::string fight;                      //  TRAIN: what it is for
    StoryPath heal;                         //  TRAIN: to the nurse
    StoryPath back;                         //  TRAIN: and back
    uint16_t item = 0;                      //  TEACH, USE_ITEM
    int count = 0;                          //  USE_ITEM
    uint16_t move = 0;                      //  TEACH
    bool who_fighter = false;               //  TEACH: the starter
    std::vector<uint16_t> only;             //  TEACH: not for the other starters. Empty: for all
    uint16_t who_species = 0;               //  TEACH
    int who_slot = 0;                       //  TEACH
    std::vector<StoryDoor> doors;           //  DOORS
};

struct StoryMember{
    bool fighter = false;
    bool egg = false;
    uint16_t species = 0;
    std::vector<uint16_t> taught;
};

//  What the game's save must hold.
struct StoryState{
    std::map<uint16_t, uint16_t> vars;
    std::map<uint16_t, bool> flags;
    std::set<uint16_t> beaten;              //  trainers
    int badges = 0;
};

struct StoryCheckpoint{
    std::string id;
    std::string title;
    StorySpot start;
    StorySpot end;
    Facing end_facing = Facing::DOWN;
    int badges = 0;                         //  these five at its end
    uint32_t money = 0;
    std::vector<StoryMember> party;
    //  What it changes, and everything since the start of the story.
    StoryState change;
    StoryState state;
    std::set<uint16_t> perhaps;             //  trainers who may be beaten or not
    std::vector<StoryStep> steps;
};


struct StoryFile{
    std::string game;
    uint16_t starter = 0;
    bool complete = false;                  //  to the Hall of Fame
    std::map<uint16_t, std::string> maps;
    //  Per bank the texts that stand for each other at another hour.
    std::map<uint16_t, std::set<uint16_t>> same_questions;
    std::vector<StoryCheckpoint> checkpoints;

    std::string map_name(uint16_t map) const;
    //  -1: there is none.
    int index_of(const std::string& id) const;
};

//  Reads the story of this starter. Throws a std::runtime_error that says in
//  plain English what is wrong with the file, and where.
//
//  "base" is for the other version of a game: then "json" has only the
//  checkpoints that are not the same there, and "base" is the whole story of the
//  game that its "like" names.
StoryFile read_story(const std::string& json, uint16_t starter, const std::string& base = std::string());


}
}
}
#endif
