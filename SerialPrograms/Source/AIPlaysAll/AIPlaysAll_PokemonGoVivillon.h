/*  AIPlaysAll Pokemon GO Vivillon (friends from the part of the world that gives a pattern of Vivillon, and their postcards)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Which of its 18 patterns a Vivillon has depends on where the postcard was picked up that the player pinned to the Postcard Book: three postcards of
 *  one pattern give the first Scatterbug of it, nine more the second and fifteen more each one after that.  A postcard comes with a gift of a friend,
 *  and can only be pinned before the gift is opened.  So a player who wants the Ocean pattern needs friends on islands in the ocean.  This does the
 *  three things that takes:
 *
 *  - read_codes(), chosen(): the friend codes in a text that the person pasted, with the country next to each of them (its name in English, in its
 *    own language or in one of the languages of AIPlaysAll, or its flag), and which of them can give the pattern.  The program does not look for codes
 *    of other people itself: the person takes them from where players offer them;
 *  - ask_friends(): the friend list, ADD FRIEND, the code, SEND, and what the game says to it;
 *  - Pins::gift(): called by a visit to a friend (AIPlaysAll_PokemonGoGifts.h) when a gift is in front and OPEN is tapped next.  It reads the place on
 *    the postcard, and pins it when that place gives the pattern.
 *
 *  Which country gives which pattern: the game does not say it, and players found it out.  Where the borders are inside a country is known roughly, so
 *  a place has a set of patterns that it can give, and Fit says how sure it is.
 *
 *  Experimental: no picture of the Add Friend screen and of a gift before OPEN came from a real phone yet.  The places on them are read, not fixed, and
 *  at a screen that it does not know the program stops and keeps a picture of it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoVivillon_H
#define PokemonAutomation_AIPlaysAll_PokemonGoVivillon_H

#include <cstdint>
#include <map>
#include <optional>
#include <vector>
#include <opencv2/core.hpp>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoGifts.h"
#include "AIPlaysAll_PokemonGoNav.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Vivillon{

using Loop::Point;


//  ---- the patterns and the places (AIPlaysAll_PokemonGoVivillonPlaces.cpp)

struct Pattern{
    const char* key;
    const char* name;
};
//  The 18 patterns that a place can give, by name.
const std::vector<Pattern>& patterns();
std::optional<size_t> pattern_index(const QString& key);

//  A set of patterns: bit i is patterns()[i].
typedef uint32_t Set;
Set bit(size_t pattern);
//  "Ocean, Sun"
QString names(Set set);

struct Place{
    QString country;                        //  its English name; empty: no country was recognised
    QString region;                         //  the part of the country that was recognised; empty: none
    Set usual = 0;                          //  what that part gives, or most of the country when no part was recognised (0: not known)
    Set all = 0;                            //  what any part of the country gives
};
//  The country in a text that a person wrote.  When there are more, the one that the most in the text speaks for, and then the first.
Place place_in_text(const QString& text);
//  The country on a postcard ('Aalst, Vlaanderen, België'): the last one, and it can be misread a little.
Place place_on_card(const QString& text);
//  The patterns that a text names.
Set patterns_in_text(const QString& text);

enum class Fit{
    YES,                                    //  this place gives the pattern
    MAYBE,                                  //  it gives this pattern or a few others
    UNKNOWN,                                //  no place, or one of which the pattern is not known
    PART,                                   //  only another part of the country gives it
    NO,
};
Fit fit(const Place& place, size_t pattern);


//  ---- the friend codes

struct Code{
    QString digits;                         //  the twelve digits
    Place place;
    Set named = 0;                          //  the patterns that are named next to it
};
struct Codes{
    std::vector<Code> codes;                //  each code once, in the order of the text
    int odd = 0;                            //  so many long numbers are no friend code
};
Codes read_codes(const QString& text);
Fit fit(const Code& code, size_t pattern);
//  The codes that can give the pattern, the surest first.  `unknown`: also those without a country.
std::vector<Code> chosen(const std::vector<Code>& codes, size_t pattern, bool unknown);
//  A code for the log: only its last four digits.
QString shown(const QString& digits);


//  ---- what is remembered of each Pokémon GO app: whom it asked, and what each friend sends

struct Memory{
    std::map<QString, QString> asked;       //  the code -> what came of it ("sent", "already", "refused")
    std::map<QString, Set> friends;         //  the name of a friend -> the patterns of the postcards that came from there
    std::map<QString, int> pinned;          //  the key of a pattern -> the postcards that were pinned for it
};
QJsonObject to_json(const Memory& memory);
Memory from_json(const QJsonObject& json);
QString memory_file(Gifts::Host& host);
Memory load_memory(Gifts::Host& host);
void save_memory(Gifts::Host& host, const Memory& memory);


//  ---- the Add Friend screen

//  What a screen says on the way of one friend code.
enum class Shown{
    LIST,                                   //  the friend list
    PAGE,                                   //  the Add Friend screen
    SEND,                                   //  a button that sends the request, at `at`
    CONFIRM,                                //  a button that agrees to a question, at `at`
    SENT,                                   //  'Friend Request sent'
    ALREADY,                                //  it was sent before, or they are friends
    REFUSED,                                //  the game does not take this code
    TROUBLE,                                //  it did not work now: 'Try again'
    LIMIT,                                  //  no more requests or friends
    OTHER,
};
struct Screen{
    Shown what = Shown::OTHER;
    Point at{0, 0};
};
Screen read_screen(const Nav::Lines& lines);
//  ADD FRIEND on the friend list.
std::optional<Point> add_friend_button(const Nav::Lines& lines);
//  The field for the code: between the text about it and OR or SCAN QR CODE below it.  Nothing: not (all) in view.
std::optional<Point> code_field(const Nav::Lines& lines, int height);

inline constexpr int CODE_DIGITS = 12;
inline constexpr int CODE_LOOKS = 9;                    //  after a code: this many looks at the most for what came of it
inline constexpr int PAGE_SCROLLS = 4;                  //  the Add Friend screen is scrolled this many times at the most to find the field

struct Asked{
    int sent = 0;
    int already = 0;
    int refused = 0;
    bool limit = false;                     //  the game takes no more
    QString stopped;                        //  why it did not get through the codes (empty: it did)
};
//  From the map to the friend list, one request for each of the codes (`most` at the most; those that were asked before are passed over), and back.
Asked ask_friends(Gifts::Host& host, const std::vector<Code>& codes, int most);


//  ---- the postcards

struct Wish{
    size_t pattern = 0;
    bool keep = true;                       //  the postcard stays in the Postcard Book (else it is taken out again right after)
    bool only = false;                      //  a gift with a postcard of another pattern is not opened
};

//  The text of the postcard: the lines under 'Greetings from' down to the name of the friend, without the name of the PokéStop when that can be told.
QString card_text(const Nav::Lines& lines, const QString& name);
//  A postcard stands on the screen at a slant: the picture turned back, so that its lines are level.
cv::Mat straight(const cv::Mat& img);
//  The round button right of OPEN.
std::optional<Point> pin_button(const cv::Mat& img, const Gifts::Button& open);
//  Its pin is yellow: the postcard is in the Postcard Book.
bool is_pinned(const cv::Mat& img, const Point& pin);

class Pins{
public:
    explicit Pins(const Wish& wish) : m_wish(wish){}
    //  A gift of `name` is on the screen, and `open` is its OPEN.
    Gifts::Card gift(Gifts::Host& host, const cv::Mat& img, const QString& name, const Gifts::Button& open);
    int pinned() const{ return m_pinned; }

private:
    //  Pins it.  False: the gift is not on the screen any more.
    bool pin(Gifts::Host& host, const cv::Mat& img, const QString& name, const Gifts::Button& open);

    Wish m_wish;
    int m_pinned = 0;
    bool m_full = false;                    //  the Postcard Book is full
};

//  What came of it so far, for the log.
QStringList summary(const Memory& memory, size_t pattern);


int run_vivillon_checks(QStringList& report);


}
}
}
}
#endif
