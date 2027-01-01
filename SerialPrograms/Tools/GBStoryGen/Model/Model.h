/*  Game Boy Story Generator: a model of a whole game, to play a story on
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  An imitation of Pokemon Red, Blue, Yellow (Model_Gen1*.cpp) or Gold, Silver,
 *  Crystal (Model_Gen2*.cpp), written after the disassemblies: it takes the
 *  buttons that the program presses and shows what the program reads, the
 *  memory of the game and the tiles on the screen. Its maps, people, trainers,
 *  wild Pokemon, shops and scripts are read from a checkout of pret/... when it
 *  starts. There is no game in it, and none is needed: it draws no picture and
 *  has no sound.
 *
 *  It knows nothing of the stories (Source/Spec_*.cpp): when a story passes
 *  here, two people read the same scripts and came to the same thing.
 *
 */

#ifndef GBStoryGen_Model_H
#define GBStoryGen_Model_H

#include <stdint.h>
#include <iosfwd>
#include <memory>
#include <string>
#include "../../../Source/AIPlaysAll/GameBoyStory/GameBoyStory_Console.h"

namespace GBStoryGen{


class Model
    : public PokemonAutomation::AIPlaysAll::GameBoyStory::StoryConsole
    , public PokemonAutomation::AIPlaysAll::ClaudePlays::GameBus
{
public:
    virtual ~Model() = default;

    //  Where things stand, in a few lines: the map and the place, the team, the
    //  bag, the badges, what runs (a text, a menu, a battle).
    virtual std::string describe() = 0;
    //  What happens, line by line: a map that is entered, a text that begins, an
    //  event that is set, a battle and how it ended, an item. Null: nothing.
    virtual void trace(std::ostream* stream) = 0;

    //  The whole state (RAM, cartridge RAM, what the model itself keeps), to go
    //  on from there later. Not between two versions of the model.
    virtual std::string keep() const = 0;
    virtual bool go_on_from(const std::string& state) = 0;

    //  For trying out one part. Names of the disassemblies; false: no such name.
    virtual bool set_event(const std::string& name, bool on) = 0;
    virtual bool set_badge(int number, bool on) = 0;
    virtual bool give_item(const std::string& name, int count) = 0;
    virtual bool give_pokemon(const std::string& species, int level) = 0;
    virtual void give_money(int amount) = 0;
    virtual bool put_player(const std::string& map, int x, int y) = 0;
    virtual void heal_team() = 0;
};


//  "checkout": the folder of pret/pokered or pret/pokeyellow. "edition": "Red",
//  "Blue" or "Yellow". It begins at the title screen, without a saved game.
std::unique_ptr<Model> make_gen1_model(const std::string& checkout, const std::string& edition, uint32_t seed);
//  pret/pokegold ("Gold", "Silver") or pret/pokecrystal ("Crystal").
std::unique_ptr<Model> make_gen2_model(const std::string& checkout, const std::string& edition, uint32_t seed);


}
#endif
