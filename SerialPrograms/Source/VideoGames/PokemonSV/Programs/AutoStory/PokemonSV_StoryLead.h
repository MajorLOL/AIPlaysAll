/*  Story Lead
 *
 *  AIPlaysAll's own.
 *
 *  The first Pokemon of the party in the Auto Story: which level it has, and the Exp. Candy of
 *  the bag for it.
 *
 *  Experimental: the levels and the names in the bag were read in pictures of the real game.
 *  Giving a candy was tried in a made-up game only, not on a console.
 *
 */

#ifndef PokemonAutomation_PokemonSV_StoryLead_H
#define PokemonAutomation_PokemonSV_StoryLead_H

#include <stddef.h>
#include <stdint.h>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
    class Logger;
    class ImageViewRGB32;
    struct ProgramInfo;
namespace NintendoSwitch{
namespace PokemonSV{


//  The levels of the 6 places of the party on the main menu, from top to bottom. -1 for an empty
//  place, an egg, or a level that cannot be read. It does not need the language of the game.
//  It does not check that the main menu is open.
std::vector<int> read_party_levels(Logger& logger, const ImageViewRGB32& screen);

//  The level of the first Pokemon. Starts and ends in the overworld. Nothing if it cannot be read
//  in two pictures in a row.
std::optional<int> lead_level(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);

//  How many Pokemon are in the party, without eggs. Starts and ends in the overworld. Nothing if three
//  pictures in a row do not say the same.
std::optional<size_t> party_size(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);


//  The Pokemon on the 6 places of the party on the main menu, such as "flamigo". Empty for an empty
//  place, a nickname, or a name that cannot be read. Two names that look the same are both given.
std::vector<std::set<std::string>> read_party_names(Logger& logger, Language language, const ImageViewRGB32& screen);

struct StoryParty{
    size_t size = 0;
    std::set<std::string> names;    //  Of all that can be read.
    bool has(const std::string& slug) const{ return names.find(slug) != names.end(); }
};
//  Both from one look at the main menu. Starts and ends in the overworld. Nothing if the size cannot
//  be read.
std::optional<StoryParty> read_party(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context, Language language
);


//  One picture of the list in the bag.
struct BagList{
    //  Of the pockets at the top, from the left: the one that is open and how many there are.
    int pocket = -1;
    int pockets = 0;
    //  Which of the 10 lines has the cursor. -1 if the cursor is not in the list.
    int cursor = -1;
    //  How much lower the lines are than usual, in heights of the screen.
    double shift = 0;
    //  How far the list is scrolled, 0 to 1. -1 if there is no scroll bar.
    double scrolled = -1;
};
BagList read_bag_list(const ImageViewRGB32& screen);

//  The item on each of the 10 lines, such as "exp-candy-xs" or "rare-candy". Empty if it is not in
//  the lists of names that the program has. All candies are in them, in every language.
std::vector<std::string> read_bag_items(
    Logger& logger, Language language, const ImageViewRGB32& screen, const BagList& list
);
//  How many of them there are, on this line. -1 if it cannot be read.
int read_bag_amount(Logger& logger, const ImageViewRGB32& screen, const BagList& list, int line);


struct CandyChoice{
    std::string candy;
    int amount = 0;
};
//  Which candy to give next, and how many of it: the biggest one that does not go past the goal,
//  else one of the smallest. `amounts`: how many there are of each.
//  Counts with the experience of the starters (Medium Slow, also Flamigo).
CandyChoice choose_candy(const std::map<std::string, int>& amounts, int level, int until_level, bool rare_candies);


//  Gives the first Pokemon the Exp. Candy of the bag until it has this level, or until there are
//  none left. Rare Candy only with `rare_candies`. Starts and ends in the overworld.
//  Returns how many candies it gave. That can be a few too many if the game missed a press.
//  If it does not see what it expects, it stops, goes back to the overworld, and logs why.
size_t feed_candies_to_lead(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    Language language, int until_level, bool rare_candies = false
);


void add_tests_StoryLead(UnitTestDatabase& database);


}
}
}
#endif
