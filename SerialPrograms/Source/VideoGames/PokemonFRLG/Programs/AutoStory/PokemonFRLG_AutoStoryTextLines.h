/*  Pokemon FRLG Autostory Text Lines
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Finds the lines of a text in one of the game's text boxes, so that each
 *  is read on its own.
 *
 *  The text reading (PaddleOCR) reads one line at a time. In a picture with
 *  more of them it first looks for the pieces of text with a second model.
 *  That step takes 30 to 70 times as long as the reading of a line, on every
 *  core, and it loses pieces of the game's letters: of the descriptions of
 *  the 56 KEY ITEMS, in the game's own letters, it lost words in 43. The
 *  GOOD ROD's "A new, good-quality fishing rod." became 'i new "quality
 *  fishing rod.', so that the rod was never found in the bag (all 4
 *  searches from 20 to 23 December 2026). Line by line it reads right.
 *
 *  A text box of the game is easy to cut into lines: its letters have one
 *  color, a line is at most 13 game pixels high (from the accent of an "E"
 *  to the tail of a "g"), the next one starts 14 or more below it, and
 *  between two lines there is a row without ink. Anything that does not look
 *  like that (a menu with its frame, the map) is not cut: it is read as
 *  before.
 *
 *  This part has no dependencies on the rest of the program so it can be
 *  tested on its own.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryTextLines_H
#define PokemonAutomation_PokemonFRLG_AutoStoryTextLines_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{
namespace AutoStoryTextLines{


//  Part of the picture, "max" not included, with some room around the ink.
struct Line{
    size_t min_x = 0;
    size_t min_y = 0;
    size_t max_x = 0;
    size_t max_y = 0;
};

struct Lines{
    //  The picture is a text in the game's letters, or it is empty (no
    //  lines). false: something else, not to be cut.
    bool is_text = false;
    std::vector<Line> lines;        //  top to bottom
};

//  "pixels": 0xAARRGGBB, "width" by "height", its rows "bytes_per_row"
//  apart; the ink is black, all else white (to_blackwhite_rgb32_range()).
//  "game_pixel": how many pixels of the picture one pixel of the game is
//  high (6.5 for a 1080p capture).
Lines find_lines(
    const uint32_t* pixels, size_t width, size_t height, size_t bytes_per_row,
    double game_pixel
);

//  Checks find_lines() on boxes drawn for it, at the size of a 1080p and of
//  a 720p capture. Returns how many went wrong; "checks" is how many there
//  were, "failures" gets a line for each wrong one.
int check_lines(int& checks, std::string& failures);


}
}
}
}
#endif
