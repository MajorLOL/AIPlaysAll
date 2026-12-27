/*  Link Trade: words on the screen
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The menus of a trade are known by their words, in English: a menu that is
 *  only at the right place, or has the right colors, can be another one.
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_LinkTradeWords_H
#define PokemonAutomation_NintendoSwitch_LinkTradeWords_H

#include <initializer_list>
#include <string>
#include <vector>

namespace PokemonAutomation{
    class ImageViewRGB32;
    struct ImageFloatBox;
namespace NintendoSwitch{


//  Only the letters and digits, in lower case.
std::string plain_words(const std::string& text);

//  "Offer up" and "Trade it", and nothing else.
bool is_trade_line(const std::string& text);

bool is_yes(const std::string& text);

//  The number of a title "Box 12". 0 for every other title.
int box_number(const std::string& title);

//  One line of text.
std::string read_words(const ImageViewRGB32& screen, const ImageFloatBox& box);

//  The line that an arrow to the right points at.
std::string read_words_after_arrow(const ImageViewRGB32& screen, const ImageFloatBox& arrow, double width);

//  Every text in the box, from top to bottom, as `plain_words()`.
std::vector<std::string> read_all_words(const ImageViewRGB32& screen, const ImageFloatBox& box);

//  Whether each of the words is in one of the lines.
bool has_words(const std::vector<std::string>& lines, std::initializer_list<const char*> words);

//  Of the words of a question: whether Yes to it gives nothing away. That is to
//  see the Pokemon that the partner offers, or to save.
bool is_free_question(const std::vector<std::string>& lines);

std::string joined(const std::vector<std::string>& lines);



}
}
#endif
