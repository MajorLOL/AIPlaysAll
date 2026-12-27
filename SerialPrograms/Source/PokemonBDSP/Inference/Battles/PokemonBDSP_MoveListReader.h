/*  Move List Reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The list of moves behind Battle: which moves have PP left, which one has the cursor, and what the game
 *  says below the name of a move ("Super effective") once the opponent is in the Pokedex.
 *  Ported from dayfine/GamePilot (MIT): how to tell the list and an empty PP number (battle_move_list.ml).
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_MoveListReader_H
#define PokemonAutomation_PokemonBDSP_MoveListReader_H

#include <array>
#include <optional>
#include <string>
#include "Common/Cpp/Color.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class Logger;
    class VideoOverlaySet;
namespace NintendoSwitch{
namespace PokemonBDSP{


const size_t MOVE_SLOTS = 4;


//  What the game says about a move against this opponent.
enum class MoveLabel{
    NONE,   //  Nothing: a status move, or an opponent that is new to the Pokedex. Or it could not be read.
    NO_EFFECT,
    NOT_VERY_EFFECTIVE,
    EFFECTIVE,
    SUPER_EFFECTIVE,
};
const char* to_string(MoveLabel label);

//  "text" is what was read from the whole button of a move, its name included.
MoveLabel parse_move_label(Language language, const std::string& text);


struct MoveSlot{
    bool present = false;
    bool out_of_pp = false;
    MoveLabel label = MoveLabel::NONE;
    std::string name;   //  Slug, only for the log. Empty if it was not read.
};

struct MoveList{
    std::array<MoveSlot, MOVE_SLOTS> moves;
    std::optional<int> cursor;  //  Nothing if it was not seen.

    std::string to_str() const;
};


bool is_move_list(const ImageViewRGB32& screen);

//  The row with the cursor, on a screen with the list.
std::optional<int> read_move_cursor(const ImageViewRGB32& screen);

//  "screen" has to show the list. With Language::None the names and the labels are left out.
MoveList read_move_list(Logger& logger, Language language, const ImageViewRGB32& screen);


void add_move_list_overlays(VideoOverlaySet& items, Color color);



}
}
}
#endif
