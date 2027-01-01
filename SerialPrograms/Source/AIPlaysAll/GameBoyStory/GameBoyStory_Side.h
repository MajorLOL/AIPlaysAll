/*  AIPlaysAll: a Game Boy Pokemon game, as a story sees it
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the engine (GameBoyStory_Engine.h) asks of the game and does in it.
 *  Both come from the program's knowledge of these games for AI Plays
 *  (ClaudePlays/GameBoy/): the readers of the memory, the maps of the
 *  cartridge, and the routines that walk, talk, fight, shop and heal. A routine
 *  comes back after a minute of the game at most, wherever it is; the engine
 *  then looks at how things stand and calls it again.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_GameBoyStory_Side_H
#define PokemonAutomation_AIPlaysAll_GameBoyStory_Side_H

#include <stdint.h>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "GameBoyStory_Console.h"
#include "GameBoyStory_Script.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace GameBoyStory{


struct MateMove{
    int number = 0;
    std::string name;
    int pp = 0;
    int full_pp = 0;
};
struct Mate{
    int dex = 0;
    std::string species;        //  "CHARMELEON"
    std::string nickname;
    int level = 0;
    int hp = 0;
    int max_hp = 0;
    bool ill = false;           //  Asleep, poisoned, ...
    bool egg = false;
    std::vector<MateMove> moves;
};

struct Place{
    uint16_t map = NO_MAP;
    int x = -1;
    int y = -1;
    std::string words;          //  "Viridian City (12, 5)"
    bool operator==(const Place& other) const{ return map == other.map && x == other.x && y == other.y; }
};

//  What came of a routine. The engine looks at the game for what matters; the
//  words are for the log.
struct Did{
    bool ok = false;
    std::string text;
};

//  A choice that waits on the screen.
struct Question{
    std::vector<std::string> entries;   //  Empty: none waits.
    bool naming = false;                //  Letters, to write a name with.
    bool party = false;                 //  The list of the team.
    std::string asked;                  //  The text before it, in small letters without spaces.

    explicit operator bool() const{ return !entries.empty() || naming || party; }
    //  -1: not there.
    int find(const std::string& word) const;
};

//  An argument of a routine: a word, or a number in digits.
using Input = std::vector<std::pair<std::string, std::string>>;


class GameSide{
public:
    virtual ~GameSide() = default;

    //  "Pokemon Red"
    virtual std::string name() const = 0;
    //  Which of StoryScript::editions (0 to 2) of its family.
    virtual int edition() const = 0;
    //  1: Red, Blue and Yellow; 2: Gold, Silver and Crystal.
    virtual int generation() const = 0;

    //  Everything below is read anew from here on.
    virtual void look() = 0;
    //  A game is on, not the title screen.
    virtual bool in_game() = 0;
    virtual bool free_to_walk() = 0;
    virtual Place place() = 0;
    //  0: none, 1: with a wild Pokemon, 2: with a trainer
    virtual int battle() = 0;
    //  The species and the level of the one in front, in a battle.
    virtual std::pair<int, int> foe() = 0;
    //  Who fights: the place in the team.
    virtual int fighter() = 0;
    virtual Question question() = 0;
    virtual std::vector<Mate> team() = 0;
    virtual int money() = 0;
    virtual int count_of(uint16_t item) = 0;
    //  Things to heal with in the bag, the weakest first: {item, HP it brings (0: none, only an illness)}.
    virtual std::vector<std::pair<uint16_t, int>> medicine() = 0;
    virtual int balls() = 0;
    virtual bool holds(const Condition& condition) = 0;
    //  Another number whenever something of the story, the team, the bag or the
    //  money changed.
    virtual uint64_t mark() = 0;

    virtual std::string item_name(uint16_t item) const = 0;
    virtual std::string map_name(uint16_t map) const = 0;
    //  The number of a species in the National Dex by its name; 0: none.
    virtual int species(const std::string& name) const = 0;
    //  The whole family of a species has the same number here.
    virtual int family(int dex) const = 0;
    //  A move that cannot be forgotten and is needed on the way.
    virtual bool is_field_move(int move) const = 0;
    //  The number of the move that a TM or HM teaches.
    virtual int move_of_machine(uint16_t item) const = 0;
    virtual int move_by_name(const std::string& name) const = 0;

    //  How much a move is worth to a Pokemon that has these ones too, against
    //  what the story brings: to choose which one goes.
    virtual double worth(int dex, int move, const std::vector<int>& others) const = 0;

    //  One of the routines, by the name of its tool ("walk_to", "talk", ...; the
    //  tools of AI Plays, with places by number: "map_number", "person_number").
    virtual Did run(const std::string& tool, const Input& input) = 0;
    //  The same for "choose": the words, in order.
    virtual Did choose(const std::vector<std::string>& words) = 0;

    //  A person that can be talked to stands there (the number in the map).
    virtual bool is_there(uint16_t map, int person) = 0;
    //  Where that person or boulder stands now (from the player's own map; of
    //  another map: as the cartridge has it). False: not known, or gone.
    virtual bool where_is(uint16_t map, int person, int& x, int& y) = 0;
    //  A place beside (x, y) where wild Pokemon come too, for walking to and
    //  fro. False: none.
    virtual bool beside(uint16_t map, int x, int y, int& other_x, int& other_y) = 0;
    //  Somebody stands on (x, y): the nearest place of the same grass, cave or
    //  water where nobody does.
    virtual void free_ground(uint16_t map, int& x, int& y) = 0;
    //  Where the switch is of Lt. Surge's cans that is not found yet; false:
    //  both are.
    virtual bool switch_can(int& x, int& y) = 0;

    //  From the title screen (after a reset) through all the questions, until
    //  the player can walk.
    virtual Did new_game() = 0;
    virtual Did load_save() = 0;
    //  START, SAVE, and looks whether the game says so.
    virtual Did save() = 0;
    //  Text as fast as it goes, no pictures of the moves, and no question
    //  whether to change after each Pokemon.
    virtual Did set_options() = 0;
};


std::unique_ptr<GameSide> make_red_blue_yellow_side(StoryConsole& console, ClaudePlays::GameBus& bus, std::string& problem);
std::unique_ptr<GameSide> make_gold_silver_crystal_side(StoryConsole& console, ClaudePlays::GameBus& bus, std::string& problem);


}
}
}
#endif
