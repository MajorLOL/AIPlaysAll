/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: menus and the move guard
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Of the menus of a battle it was measured where the mark is
 *  (OrreView::chosen()). Of the others (the bag, the party, the list of moves of
 *  a Pokemon that learns one) nobody has a picture yet. OrreMenu finds the mark
 *  without knowing what it looks like: after a press of the pad exactly two
 *  lines of the menu look different, the one that it left and the one that it
 *  came to, and the press after that tells which of the two is which. A menu
 *  where that is not clear is left alone.
 *
 *  OrreMoveGuard decides what happens when a Pokemon wants to learn a move and
 *  has four already: by default the answer is no. When new moves are allowed,
 *  it names the move that may go, and never one that has to stay or that it
 *  could not read.
 *
 *  Neither has a controller or a video, so a test can use them
 *  (add_tests_PokemonOrreMenu()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreMenu_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreMenu_H

#include <initializer_list>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "AIPlaysAll_PokemonOrreScreen.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace AIPlaysAll{

struct DqWords;


//  A line of text on the screen, and where it is (parts of the picture).
struct OrreLine{
    std::string text;
    ImageFloatBox box;
};

//  "words" is in this line. (Not only nearly: a short name in a menu.)
bool orre_line_has(const OrreLine& line, const std::string& words);
//  Two readings of the same words, a wrong letter now and then aside.
bool orre_same_words(const std::string& x, const std::string& y);
//  One of these is a word of the text, a wrong letter in a long one aside. (Not as
//  orre_says() does it: that finds "another" in "NO There".)
bool orre_has_word(const std::string& text, std::initializer_list<const char*> words);
//  It asks something.
bool orre_is_question(const std::string& text);
//  It asks about the save, or about something that would be gone: never a yes that
//  nobody asked for.
bool orre_never_yes(const std::string& text);
//  Another text stands in this box, or none: other letters than in the picture from
//  before.
bool orre_text_changed(const ImageViewRGB32& before, const ImageViewRGB32& now, const ImageFloatBox& box);


class OrreMenu{
public:
    //  Everything that was read. Lines without a word (numbers, "Lv. 10") are
    //  left out: they belong to the line next to them.
    explicit OrreMenu(const std::vector<OrreLine>& lines);

    //  After this press of the pad: the picture from before it, the one of now,
    //  and what was read in that.
    void pressed(
        OrrePress button, const ImageViewRGB32& before, const ImageViewRGB32& now,
        const std::vector<OrreLine>& lines
    );

    const std::vector<OrreLine>& lines() const{ return m_lines; }
    //  The line with the mark. -1: not known (yet).
    int chosen() const;
    //  The press that brings the mark closer to this line, or that shows where
    //  it is.
    OrrePress towards(size_t line);

private:
    static std::vector<OrreLine> with_words(const std::vector<OrreLine>& lines);

    std::vector<OrreLine> m_lines;
    std::optional<ImageFloatBox> m_chosen;
    //  The two lines that the last press changed.
    std::vector<ImageFloatBox> m_changed;
    //  A list of two: both change every time. The mark stayed when it was sent
    //  up once more, and when it was sent down once more.
    OrrePress m_last_button = OrrePress::NOTHING;
    bool m_last_changed = false;
    bool m_stays_up = false;
    bool m_stays_down = false;
    size_t m_searches = 0;
};


//  The name of a move in this line, as the game writes it. Empty: it is not one.
std::string orre_move_in(const std::string& text);
//  The lines of a list of at least four moves. Empty: there is none.
std::vector<size_t> orre_move_list(const std::vector<OrreLine>& lines);


class OrreMoveGuard{
public:
    //  "learn": new moves may replace moves that are not in "keep".
    OrreMoveGuard(bool learn, std::vector<DqWords> keep);
    ~OrreMoveGuard();

    //  The move that the question is about, as the game writes it.
    static std::string new_move(const std::string& question);

    //  This move has to stay.
    bool keeps(const std::string& move) const;

    //  On "Delete a move to make room for ...?": say yes. (Not again for a move
    //  that did not work out before.)
    bool wants(const std::string& question) const;
    //  What is in "keep" and is not the name of a move: a typing mistake would
    //  let the move go.
    std::string not_a_move() const;
    void did_not_work(const std::string& question);

    //  In the list of the moves, and with the new one at the end or not: the
    //  line of the one to forget. -1: none, or a line could not be read.
    int expendable(const std::vector<OrreLine>& lines, const std::string& question) const;

    //  What a question after the choice says ("Is it OK to forget ...?"): it
    //  names a move that has to stay. (The new one aside.)
    bool names_a_kept_move(const std::string& text, const std::string& question) const;

private:
    bool m_learn;
    std::vector<DqWords> m_keep;
    std::vector<std::string> m_refused;
};


void add_tests_PokemonOrreMenu(UnitTestDatabase& database);



}
}
#endif
