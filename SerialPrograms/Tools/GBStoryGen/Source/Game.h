/*  Game Boy Story Generator: a game, as its disassembly has it
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What Check.cpp and Write.cpp need of a game: the numbers behind the names,
 *  the maps with what stands on them, and what a map's scripts do. Read from a
 *  checkout of pret/pokered, pret/pokeyellow (Game_Gen1.cpp), pret/pokegold or
 *  pret/pokecrystal (Game_Gen2.cpp). Only facts are taken; no text or code of
 *  theirs goes into what is written.
 *
 *  A name that is not there throws std::runtime_error with the name in it.
 *
 */

#ifndef GBStoryGen_Game_H
#define GBStoryGen_Game_H

#include <memory>
#include <string>
#include <vector>
#include "Spec.h"

namespace GBStoryGen{


struct Object{
    int number = 0;             //  As the game counts them: 1 = the first
    int x = 0;
    int y = 0;
    std::string name;           //  Its constant (PEWTERGYM_BROCK)
    std::string script;         //  Its label or text constant
    bool trainer = false;
    std::string item;           //  A ball with this item
    std::string flag;           //  Gen 1: its toggle; Gen 2: its event flag
    bool hidden = false;        //  Gen 1: not there in a new game
};
struct Warp{
    int x = 0;
    int y = 0;
    std::string to;             //  "": back to where one came from
    int to_x = 0;
    int to_y = 0;
};
struct Map{
    std::string name;
    int number = 0;
    int width = 0;              //  In steps, not blocks
    int height = 0;
    std::vector<Object> objects;
    std::vector<Warp> warps;
    std::vector<std::string> neighbours;    //  Connected without a door
};

class Game{
public:
    virtual ~Game() = default;

    virtual std::string source() const = 0;         //  "pret/pokered fb444ff"
    virtual int generation() const = 0;

    virtual const Map& map(const std::string& name) const = 0;
    virtual std::vector<std::string> map_names() const = 0;
    //  "PEWTERGYM_BROCK", its end "BROCK", or the label of its script. More than one: throws.
    virtual const Object& object(const std::string& map, const std::string& name) const = 0;

    virtual int event(const std::string& name) const = 0;
    virtual int toggle(const std::string& name) const = 0;
    virtual int item(const std::string& name) const = 0;
    virtual int badge(const std::string& name) const = 0;
    virtual int species(const std::string& name) const = 0;     //  National Dex
    virtual int move(const std::string& name) const = 0;
    virtual int town(const std::string& name) const = 0;        //  The bit of the towns that were visited

    //  One can stand there: on land, or on the water (needs SURF).
    enum class Floor{ WALL, LAND, WATER, WILD };                //  WILD: grass, or the floor of a cave
    virtual Floor floor(const std::string& map, int x, int y) const = 0;
    //  Whether the map (its scripts, its objects, what is hidden there) can make this true. A
    //  condition that no script sets is a mistake in the story.
    virtual bool can_set(const std::string& map, const Cond& condition) const = 0;
    //  Every map whose scripts can.
    virtual std::vector<std::string> who_sets(const Cond& condition) const = 0;
    //  A mart's clerk sells it there.
    virtual bool sells(const std::string& map, const std::string& item) const = 0;
    //  A TM or HM that the species can learn.
    virtual bool learns(const std::string& species, const std::string& machine) const = 0;
    //  Wild ones of the map, with their levels, in this edition ("Red", "Crystal").
    struct Wild{ std::string species; int lowest = 0; int highest = 0; int percent = 0; };
    virtual std::vector<Wild> wild(const std::string& map, const std::string& edition) const = 0;

    //  --- What Check.cpp and the commands of the tool ask besides
    //  "Red", "Blue"
    virtual std::vector<std::string> editions() const = 0;
    //  Every map to which one comes from this one: a door, the edge, a hole, a
    //  scene that takes the player along, an elevator.
    virtual std::vector<std::string> ways_out(const std::string& map) const = 0;
    //  Of these the ones to which a scene, a battle or a text takes the player.
    virtual std::vector<std::string> leads_to(const std::string& map) const = 0;
    //  A small tree that CUT takes away.
    virtual bool tree(const std::string& map, int x, int y) const = 0;
    //  A counter: one talks over it.
    virtual bool counter(const std::string& map, int x, int y) const = 0;
    //  A sign, a machine or a hidden thing is there.
    virtual bool thing(const std::string& map, int x, int y) const = 0;
    //  This very clerk sells it.
    virtual bool clerk_sells(const std::string& map, const Object& clerk, const std::string& item) const = 0;
    //  One is the other, or comes from it.
    virtual bool same_family(const std::string& species, const std::string& other) const = 0;
    virtual std::vector<std::string> family(const std::string& species) const = 0;
    //  A Pokemon that stands there, or is given: in the map's scripts or objects.
    virtual bool gives_pokemon(const std::string& map, const std::string& species) const = 0;
    //  Where exactly the map makes it true: "scripts/PewterGym.asm:52, PewterGymScriptReceiveTM34".
    virtual std::vector<std::string> where_set(const std::string& map, const Cond& condition) const = 0;
    //  What is hidden there: "(3, 12) TM_..", for the drawing of a map.
    virtual std::vector<std::string> hidden(const std::string& map) const = 0;
};

//  "edition": "Red", "Blue", "Gold", "Silver" where a checkout has two games.
std::unique_ptr<Game> read_gen1(const std::string& checkout);
std::unique_ptr<Game> read_gen2(const std::string& checkout);


}
#endif
