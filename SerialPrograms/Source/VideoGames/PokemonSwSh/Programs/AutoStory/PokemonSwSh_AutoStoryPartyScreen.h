/*  PokemonSwSh AutoStory: the party screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The party behind the X menu, one row for each Pokemon. The levels are
 *  numbers, so they can be read in every language.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryPartyScreen_H
#define PokemonAutomation_PokemonSwSh_AutoStoryPartyScreen_H

#include <stddef.h>
#include <optional>
#include <string>
#include <vector>
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class Logger;
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSwSh{


struct StoryPartyMember{
    //  None: it could not be read.
    std::optional<size_t> level = std::nullopt;
    //  Its species, by its English name in small letters ("mr-mime"). "": it was
    //  not read, or it has a name of its own.
    std::string species = {};

    bool operator==(const StoryPartyMember&) const = default;
};

struct StoryParty{
    bool shows = false;
    //  From the top to the bottom.
    std::vector<StoryPartyMember> members = {};
    //  The row that the cursor is on.
    std::optional<size_t> cursor = std::nullopt;

    //  How many levels were read.
    size_t levels() const;
};

//  The level in a row, from 0. The digits are the same in every language. Slow
//  (OCR). None: there is no row, or it cannot be read.
std::optional<size_t> read_story_party_level(Logger& logger, const ImageViewRGB32& frame, size_t row);
//  Of the first one.
std::optional<size_t> read_story_lead_level(const ImageViewRGB32& frame);

//  "language": of the names. None: only the rows and the cursor, without the
//  levels and the names. Those are slow (OCR).
StoryParty read_story_party(Logger& logger, const ImageViewRGB32& frame, std::optional<Language> language);



}
}
}
#endif
