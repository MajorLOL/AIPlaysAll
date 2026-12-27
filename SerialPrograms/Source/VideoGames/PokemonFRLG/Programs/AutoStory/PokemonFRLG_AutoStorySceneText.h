/*  Pokemon FRLG AutoStory Scene Text
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll's own file.
 *
 *  What a scene says, put together from its pages. AI Plays gets through a
 *  conversation with story_cutscene(), and used to tell the AI only what the
 *  first text box said: where to go next is often on the third page.
 *
 *  The text box holds two lines, and the game moves it on in two ways: a new
 *  page empties it, or it scrolls up a line, and then the last line of the
 *  page before is the first of the next. The pages are read from the video,
 *  so a page can also be read twice, or while it is still printing, and a
 *  letter can be read wrong. This class makes one text of that: nothing twice
 *  and nothing left out. It knows only the text, so that it can be tested
 *  without a game.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStorySceneText_H
#define PokemonAutomation_PokemonFRLG_AutoStorySceneText_H

#include <stddef.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonFRLG{


class StorySceneText{
public:
    //  The longest text() (a scene of some fifteen pages). Of a longer one,
    //  the beginning and more of the end, where a scene says what is next.
    static constexpr size_t MOST_CHARACTERS = 2400;
    static constexpr size_t FROM_THE_BEGINNING = 800;

    //  What the text box said at a look (lower case, as it is read). The page
    //  of the look before may come again: that is seen here. False: nothing
    //  that can be read (and nothing is written down).
    bool page(const std::string& read);
    //  The same, with a YES/NO box beside it, and how it is answered.
    void question(const std::string& read, bool yes);

    bool empty() const{ return m_pages.empty(); }
    //  The last look said something that was not there yet (a new page, or more
    //  of the last one).
    bool was_new() const{ return m_was_new; }
    //  All of it, in one line.
    std::string text() const;

private:
    struct Page{
        std::string text;
        bool question = false;
        bool yes = false;
    };
    //  Whether "read" is the last page again. Then that one keeps the fuller
    //  reading.
    bool same_page(const std::string& read);

    std::vector<Page> m_pages;
    bool m_was_new = false;
};


//  Whether two readings are of one text: a letter in "one_in" may be read
//  differently.
bool story_same_text(const std::string& a, const std::string& b, size_t one_in = 5);

void add_tests_AutoStorySceneText(UnitTestDatabase& database);


}
}
}
#endif
