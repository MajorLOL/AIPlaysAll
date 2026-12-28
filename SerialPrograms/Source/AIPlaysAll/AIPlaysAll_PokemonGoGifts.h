/*  AIPlaysAll Pokemon GO Gifts (the gifts of the friends in the Pokémon GO bot: open the ones that wait and send one to every friend)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A port of what Mobile/gamebot.py does with the gifts of the friends (issue #31):
 *
 *  - parse_friends(): the rows of the friend list from the lines of the text reader (a name next to 'Today', 'Yesterday', '2+ days ago', ...; or a
 *    name with 'caught ...!' or 'sent you a Gift!' under it), with for every friend whether a gift waits (the words 'sent you a Gift!' in the row, or
 *    the pink bow in its icon column: gift_icon()) and whether a gift of you is already on its way (the grey circle with the white arrow at the
 *    bottom right of the avatar: sent_arrow());
 *  - is_friend_list(), is_gift_screen(), find_pill_button(), send_button(), has_sticker_button(), any_text(): the readers of the screens (the green
 *    pill buttons OPEN and SEND are found by their colour and shape; ADD STICKER is read, because the SEND label below it is not);
 *  - load_gift_state(), save_gift_state(): the memory of the day (who was sent a gift, whose gift was opened, with whom it went wrong, whether opening or
 *    sending is over for today) and the place in the list where the next round starts, one file for each Pokémon GO app on the phone;
 *  - visit_friend(): tap the friend, open the gift that waits (and skip the overview of what it holds, if it is still there), scroll the profile in
 *    small slow steps until the SEND GIFT or TRADE label is in view (never starting the scroll on the row FRIENDSHIP LEVEL: profile_swipe_y(); a
 *    friendship level that opened anyway is closed: is_friendship_screen()), look at the colour of the gift icon above it (pink: a gift can be sent,
 *    grey: not today), choose the first gift of the list and press SEND, with a look at every step whether the screen did what it should;
 *  - gifts_round(): from the map through the avatar and the FRIENDS tab to the friend list, scroll it page by page, visit every friend that is
 *    wanted once and go back to the map; a list that is longer than one round goes on in the next one (new here: until 23 December 2026 every round
 *    started at the top, and in a list of 214 friends none of the rounds of two weeks got past the letter P);
 *  - rounds() (new here): when the bag got full in a round, that round ends there, the bag is cleaned up and another round opens and sends the rest.  It
 *    says whether the last round came off: one that did not is played again later in the daily run (AIPlaysAll_PokemonGoMap.cpp).
 *
 *  Like the rest it knows nothing of the phone: it is given a Host, which adds to that of the map what the gifts need (a touch that lasts, the file of
 *  the memory of the day, the day and the package of the game).  run_gifts_checks() holds all of it, in every build, to
 *  tests/fixtures/gifts_golden.json.qz that Mobile/tools/make_gifts_golden.py made with the Python code: the same pictures and readings in, and the
 *  same taps, swipes, log lines, sleeps, saved pictures and writes of the memory out, in the same order and at the same moments of a fake clock, with
 *  the same things remembered afterwards.
 *
 *  Where it differs from the Python code (the stories leave these out):
 *  - a memory of the day that is no JSON object, or that has other keys than those of the code, is taken as damaged and a new day is begun (Python
 *    stops with an AttributeError or a KeyError, and the bot goes on with the next thing); the keys that the code does not know are not written back.
 *  - a picture that has no rows left where the code looks (smaller than 150 rows, or find_pill_button() from a row past the end) is read as 'nothing
 *    found' (Python stops with a cv2.error).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoGifts_H
#define PokemonAutomation_AIPlaysAll_PokemonGoGifts_H

#include <functional>
#include <optional>
#include <vector>
#include <opencv2/core.hpp>
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoMap.h"
#include "AIPlaysAll_PokemonGoNav.h"
#include "AIPlaysAll_PokemonGoStart.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Gifts{

using Loop::Point;


//  ---- the numbers of the gifts (canvas of 1768 x 2208)

inline constexpr int CANVAS_H = 2208;                   //  S.REF_H: the height of the canvas that all the places are written for
inline constexpr Point AVATAR{150, 1990};               //  the avatar of the trainer, bottom left on the map
inline constexpr Point FRIENDS_TAB{884, 230};           //  the FRIENDS tab at the top of the profile
inline constexpr Point SEND_BTN{860, 1812};             //  SEND, right below ADD STICKER
inline constexpr Point OPEN_BTN{860, 1815};             //  OPEN on the screen of a gift that was received
inline constexpr int FRIEND_LAST_Y = 1750;              //  a name lower than this lies next to the floating buttons (X, A-Z): the row is tapped ...
inline constexpr int FRIEND_AVATAR_X = 220;             //  ... on its avatar at the left instead (far from them)
inline constexpr int FRIEND_AVATAR_DY = 40;
inline constexpr Point CENTER{884, 1104};               //  S.CENTER: the middle of the screen
inline constexpr Point GIFT_SPOTS[3] = {{340, 900}, {370, 640}, {340, 1150}};     //  the first gift of 'Which Gift do you want to send?': postcard, bow, place name
inline constexpr int GIFT_PRESS_MS = 200;               //  the touch on a gift lasts this long
inline constexpr int GIFT_LOOKS = 2;                    //  after a touch on a gift: this many looks for SEND before the next touch ...
inline constexpr double GIFT_LOOK_AGAIN = 2.5;          //  s: ... the second one this long after the first (also for a gift that is slow to open)
inline constexpr int PROFILE_LOOKS = 10;                //  the profile is scrolled this many times to find the label
inline constexpr int ROUND_LOOKS = 60;                  //  the friend list is looked at this many times at the most (the next round goes on there)
inline constexpr double SCROLL_ON = 0.8;                //  s: between two scrolls on the way to that place
inline constexpr int SCROLLS_MAX = 300;                 //  (no list is longer than this many scrolls)
inline constexpr int NO_NAME_LOOKS = 8;                 //  a list that moves, but this many looks in a row give no new name: enough
inline constexpr double SAME_LIST = 0.006;              //  the list did not move when less than this part of its texts is other (measured: see same_list())
inline constexpr int CLEANED_ROUNDS = 2;                //  this many times at the most: the bag got full, so it is cleaned up and another round follows
inline constexpr int FRIENDSHIP_ROW_ABOVE = 150;        //  the row FRIENDSHIP LEVEL of the profile reaches this far above its label ...
inline constexpr int FRIENDSHIP_ROW_BELOW = 250;        //  ... and this far below it (the hearts)
inline constexpr int FRIENDSHIP_ROW_GAP = 200;          //  a scroll of the profile starts this far from that row
inline constexpr int FRIENDSHIP_SWIPE_MIN_Y = 700;      //  (not higher: the name and the buttons at the top of the profile)
inline constexpr int FRIENDSHIP_TRADE_X = 750;          //  TRADE left of this: the page of the friendship level (605), not the label of the profile (883)
inline constexpr int FRIENDSHIP_LEVEL_X = 1000;         //  LEVEL right of this: the second word of FRIENDSHIP LEVEL on the profile (1193), not 'Level 40' (227)
inline constexpr int OVERVIEW_TAPS = 2;                 //  after OPEN: this many taps at the most to skip the overview of what the gift held


//  ---- the friends

struct Friend{
    QString name;
    int x = 0;                                          //  where the name is (what is tapped to open the friend)
    int y = 0;
    bool gift = false;                                  //  a gift waits
    bool arrow = false;                                 //  a gift of you is on its way
};

//  A button that was found: where to tap, and how many pixels the pill had (nothing: it is a place that is known and not found).
struct Button{
    int x = 0;
    int y = 0;
    std::optional<int> area;
};

//  gamebot.gift_state: what was done today.
struct State{
    QString day;                                        //  'yyyy-MM-dd'
    QStringList sent;
    QStringList opened;
    QStringList failed;                                 //  (new here) the friends whose gift did not open, or who closed the list: not visited any more today
    bool open_blocked = false;                          //  the limit of gifts: no opening any more today
    bool bag_full_round = false;                        //  gamebot.gift_round['bag_full']: a full bag, no more opening in this round (not kept)
    bool send_blocked = false;                          //  no gifts left to send today
    int scrolled = 0;                                   //  (new here) how far down the list the next round starts, in scrolls; kept from day to day
};
QJsonObject state_json(const State& state);

//  How a round went.
struct Round{
    bool bag_full = false;                              //  the bag got full in it: gifts are left, and the next round starts there
    bool failed = false;                                //  the friend list did not open, was lost on the way, or no friend was read on it
};


//  (new here) What to do with a gift that is on the screen, just before OPEN is tapped: see Host::gift_card().
enum class Card{
    OPEN,
    LEAVE,                                              //  close it, the gift stays for another day
    LOST,                                               //  the gift is not on the screen any more
};


//  ---- the phone, the person and the files

//  (virtual: the real host of the bot is also a Catch::Host and so on, and all of them are one Map::Host.)
class Host : public virtual Map::Host{
public:
    //  S.tap(x, y, ms): a touch that lasts ms milliseconds (tap() is the short one).
    virtual void tap_press(int x, int y, int ms) = 0;
    //  S.PACKAGE: the package of the game on the phone.
    virtual QString package() = 0;
    //  time.strftime("%Y-%m-%d"): today.
    virtual QString today() = 0;
    //  What is in the file of the memory of the day (its name only: it is in the home folder); nothing when there is no such file.
    virtual std::optional<QByteArray> gift_state_read(const QString& file) = 0;
    //  Writes that file.
    virtual void gift_state_write(const QString& file, const QByteArray& json) = 0;
    //  (new here) A gift of `name` is on the screen, and `open` is its OPEN, which is tapped next: the only moment at which its postcard can be pinned
    //  (AIPlaysAll_PokemonGoVivillon.h).  Nothing is done with it by default.
    virtual Card gift_card(const cv::Mat& img, const QString& name, const Button& open){ (void)img; (void)name; (void)open; return Card::OPEN; }
};


//  ---- the readers

//  The grey circle with the arrow at the bottom right of the avatar of the friend whose name is at y.
bool sent_arrow(const cv::Mat& img, int y);
//  The pink bow of a gift in the icon column of the rows y0 to y1.
bool gift_icon(const cv::Mat& img, int y0, int y1);
//  The rows of the friend list (img: nothing: the text only).
std::vector<Friend> parse_friends(const Nav::Lines& lines, const cv::Mat* img);
//  (The green pill button, OPEN or SEND, is found by Start::find_pill_button(): it is shared with the start of the game.)
//  The big pink bow of the present at the top of a screen of a gift.
bool is_gift_screen(const cv::Mat& img);
//  Is ADD STICKER on the screen (the strip under the middle of it is read)?
bool has_sticker_button(Loop::Host& host, const cv::Mat& img);
//  SEND on the screen to send a gift: below ADD STICKER when that is there, else the green pill button.
std::optional<Button> send_button(Loop::Host& host, const cv::Mat& img);
//  Is it the friend list (the strip at the top says FRIENDS and SOCIAL, ME or PARTY)?
bool is_friend_list(Loop::Host& host, const cv::Mat& img);
//  The same from the lines of the whole screen: two of its tabs are read at the top (ME, FRIENDS, SOCIAL; one of them is missed now and then).
bool shows_friend_list(const Nav::Lines& lines);
//  Do two pictures of the friend list show the same part of it?  The names and texts are compared, without the avatars (the glow around a friend who is
//  online) and the buttons at the bottom.  On a picture of the list of 24 December 2026 less than 0.2% differs for the same list (as JPEG, in the size of
//  the video, one pixel off), 5% for a list that moved 5 pixels, and 1.1% when only one of the friends is another one.
bool same_list(const cv::Mat& a, const cv::Mat& b);
//  Is there a line that holds all of the words?
bool any_text(const Nav::Lines& lines, const QStringList& needles);


//  ---- the memory of the day

//  The name of the file for the game that is on the phone ('gifts_state.json' for the Play Store version, 'gifts_state_<last word of the package>.json').
QString state_file(Host& host);
//  What was done today: a new day when there is no file, it cannot be read or it is of another day (only the place in the list is kept then).
State load_gift_state(Host& host);
void save_gift_state(Host& host, const State& state);


//  ---- the visits

//  From the map through the avatar and the FRIENDS tab to the friend list.  Returns the last picture: is_friend_list() says whether it is there.
cv::Mat open_friend_list(Host& host);
//  BACK up to three times until the friend list is on the screen again.  The map ends it: that was one BACK too many.
bool back_to_list(Host& host);
//  The screen of the friendship level ('Best Friend', the hearts, BONUS: TRADE ...) that opens when the row FRIENDSHIP LEVEL of the profile is
//  touched (build 0.3.0.57: a scroll that started on it counted as a tap).  It says TRADE too, but at the left, above 'Stardust discount', and without
//  SEND GIFT next to it.  (Until 23 December 2026 only the word BONUS told it from the profile, and that cannot always be read: the TRADE was then
//  taken for the label of the profile and the icon above it for a grey gift.  33 of the 122 friends whose gift was opened got none back that way.)
bool is_friendship_screen(const Nav::Lines& lines);
//  The profile of `name` as it opens, not scrolled yet: the name at the top left, 'Level 40' at the bottom left.
bool is_profile_top(const Nav::Lines& lines, const QString& name);
//  The profile of `name`, as it opens or scrolled down: also known by FRIENDSHIP LEVEL and SEND GIFT, when the name or 'Level 40' was not read.  (As it
//  opens the X button is in front of FRIENDSHIP, and only the LEVEL of it can be read.)
bool is_profile(const Nav::Lines& lines, const QString& name);
//  Where a scroll of the profile starts: y, unless the row FRIENDSHIP LEVEL is there (a drag that starts on it can open it); then above the row,
//  or below it when the row is too high for that.
int profile_swipe_y(const Nav::Lines& lines, int y);
//  profile_name_ok(): the profile that opened is that of the friend that was tapped (or nothing was read at its top left).
bool profile_name_ok(Host& host, const cv::Mat& img, const QString& name);
//  Tap a friend, open the gift that waits (when wanted), send a gift (when wanted), write the memory and go back to the list.  Returns false when the
//  list showed a gift, and the profile of the friend opened without one.
//  26 and 27 December 2026: one friend lost the list on both days.  On the first day his gift 'was still open' after OPEN; on both days BACK closed what
//  was taken for a gift, SEND GIFT was looked for on the friend list, a line there that says 'sent you a Gift!' was taken for the label of a gift that is
//  sent already, and the next BACK closed the list.  (There is no picture of what was taken for the gift; probably the profile, with a lot of pink on it:
//  it is one BACK away from the list as well.)  So a pink screen without the button of a gift is no gift when the text is that of the profile, the
//  search stops when the list is there, and a friend with whom this happens is left alone for the rest of the day.
bool visit_friend(Host& host, const Friend& f, bool want_open, bool want_send, State& state);
//  Where the next round starts, in scrolls from the top of the list.  This one was to start at `start` and stopped at `scrolled`, which was the end of the
//  list or not (`ended`).  The bag got full at `full_at`: the next round starts there, for the gifts that are left.  Not when it was full there the last
//  time too and nothing was `opened`: a bag that stays full does not keep the friends further down waiting.
int next_start(int start, int scrolled, bool ended, const std::optional<int>& full_at, bool opened);
//  The whole round: map, avatar, FRIENDS, the list from the place where the last round stopped, and back to the map.  (When there is nothing to do for
//  today the list is not opened: that is no round that failed.)  A list that is lost on the way is opened again, once in a round.
//  The list is at its end when two swipes in a row do not move it any more.  (Until 24 December 2026 two looks without a new name were the end, and the
//  look right after a visit was one of them: one screen after it whose names could not be read was enough, or one swipe that did nothing.  In the run of
//  that day the second round of the gifts ended after two visits, probably at names that could not be read: there is no picture of it.  Three other rounds
//  of the logs ended halfway down the list for certain.)  A list that is lost for good is gone on with in the next round, where it was lost.
//  `stop_when_full`: the round ends where the bag gets full (it is cleaned up now, and the next round goes on there); otherwise it goes on sending,
//  and ends there as well when no gifts are sent.
Round gifts_round(Host& host, bool stop_when_full = false);
//  A round, and when the bag got full in it: the clean-up, and another round from there.  Returns whether the last round came off.
//  `round` is told whether the bag is cleaned up when it gets full: not when that is off (`cleaning`), when nothing could go the last time (`clean_bag`
//  returns how many items went) or after CLEANED_ROUNDS times.  The round after that opens nothing more, but still sends down to the end of the list.
//  (Until 23 December 2026 the bag was cleaned up at the next PokéStop, and the daily run has one round for each app: in 10 rounds of the logs the rest
//  of the gifts waited for another day.  Until 27 December the round with the full bag read on to the end of the list first, 72 to 154 s, and the one after
//  the clean-up read that same part again.)
bool rounds(const std::function<Round(bool stop_when_full)>& round, const std::function<int()>& clean_bag, bool cleaning = true);

//  Plays the stories of tests/fixtures/gifts_golden.json.qz (what the Python code did) on the port and says in `report` what went another way.
//  Returns how many stories went another way.
int run_gifts_checks(const QString& golden, QStringList& report, bool stop_at_first = false);


}
}
}
}

#endif
