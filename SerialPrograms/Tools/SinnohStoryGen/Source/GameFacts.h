/*  Sinnoh Story Generator: what a game on the DS needs beside maps and scripts
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The story of a real cartridge has a party that learns moves, wild Pokemon to
 *  catch, shops and money. Platinum (Decomp_Platinum.h) and Diamond and Pearl
 *  (Decomp_Diamond.h) keep those facts in files of another form, and give the
 *  same here. Brilliant Diamond and Shining Pearl have none of this.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_GameFacts_H
#define PokemonAutomation_SinnohStoryGen_GameFacts_H

#include <map>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  An item that lies hidden: what its script number stands for.
struct HiddenItem{
    int item = 0;
    int count = 0;
};

class GameFacts{
public:
    virtual ~GameFacts() = default;

    //  "platinum", "diamond" or "pearl", as the story file has it.
    virtual std::string game() const = 0;
    //  "pret/pokeplatinum"
    virtual std::string repository() const = 0;
    //  What GetGameVersion gives.
    virtual int version() const = 0;
    //  The badges (0 to 7) that Surf and Defog ask for. The other moves ask for the
    //  same one in every game.
    virtual int surf_badge() const = 0;
    virtual int defog_badge() const = 0;

    virtual int constant(const std::string& name) const = 0;
    //  How many of a hundred wild battles in the grass of a map are with this
    //  species, by day and by night, and its levels there.
    struct Wild{
        int chance = 0;
        int low = 0, high = 0;
    };
    virtual Wild wild(int map, const std::string& species) const = 0;
    //  "BIDOOF" and "HM06"
    virtual bool can_learn(const std::string& species, const std::string& machine) const = 0;
    //  The move of a TM or an HM.
    virtual int move_of(int item) const = 0;
    //  What it has become at this level, if it evolves by level.
    virtual std::string grown(std::string species, int level) const = 0;
    //  Balls, medicine and so on: used up on the way.
    virtual bool is_used_up(int item) const = 0;
    //  What the prize money of a class is multiplied with ("YOUNGSTER": 4).
    virtual int prize_factor(const std::string& trainer_class) const = 0;
    virtual int price(int item) const = 0;
    //  What the usual clerk sells with so many badges.
    virtual std::vector<int> shop(int badges) const = 0;
    //  And what one of the other clerks sells, by the number in his script.
    virtual const std::vector<int>& special_shop(int number) const = 0;
    //  By the script number, counted from 8000.
    virtual const std::map<int, HiddenItem>& hidden_items() const = 0;
};


}
}
#endif
