/*  AIPlaysAll Pokemon GO Nav (the screens of GO Battle League, read from text)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A port to C++ of Mobile/battle_nav.py, the first of the screen readers of
 *  the Pokémon GO bot (issue #30): OCR lines in, decisions out. Which screen is
 *  this (the map, the main menu, the Battle screen, the party screen, a
 *  question in a fight), where to tap, what a question or a result says. It
 *  does not touch the phone and does not read a picture: the lines come from
 *  an OCR of the screenshot (the bot reads them with Tesseract), as a list of
 *  lines of words with the position of each in pixels of the full screen.
 *  "k" is the height of the screen divided by 2208 (the inner display of a
 *  Galaxy Z Fold3, which the positions were measured on).
 *
 *  What the functions answer is what battle_nav.py answers, to the letter:
 *  Mobile/tools/make_nav_golden.py makes a file with its answers for 109 screens
 *  (real ones, and ones that OCR has misread) and run_nav_checks() holds this
 *  port to it in every build (--mobile-test). Change battle_nav.py and the
 *  test of Python says the file is old; make it again, and the test of this
 *  port says what is different.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoNav_H
#define PokemonAutomation_AIPlaysAll_PokemonGoNav_H

#include <optional>
#include <utility>
#include <vector>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Nav{


//  What OCR read: words with the place of each, and the line that they are in.
struct Word{
    QString text;
    int x = 0;
    int y = 0;
};
struct Line{
    QString text;
    int x = 0;
    int y = 0;
    std::vector<Word> words;
};
typedef std::vector<Line> Lines;
typedef std::pair<int, int> Spot;


//  difflib.SequenceMatcher(None, word, target).ratio() >= threshold: a word that is misread a little.
double similarity(const QString& a, const QString& b);
bool like(const QString& word, const QString& target, double threshold = 0.8);

//  A word in plain capitals without accents or punctuation ("POKÉMON?" is "POKEMON").
QString plain(const QString& word);
QString reads(const Lines& lines, int count = 150);
//  reads_private(): reads() for a screen that can show the names of the trainers (BATTLE STARTING... and both names, above and below
//  it): only BATTLE STARTING... is said, so that no name ends up in a log.
inline constexpr const char* PRIVATE_AFTER = "STARTING";
//  hatching(): 'Oh?', an egg hatches (only that word is on the screen).  hatched_page(): after it, the screen of the Pokémon that came
//  out of the egg (at least HATCH_PAGE_WORDS words: its name, CP, ...), not the egg itself.
inline constexpr int HATCH_PAGE_WORDS = 3;
bool hatching(const Lines& lines);
//  bag_full_popup(): 'Your Item Bag is full!' (MANAGE ITEMS, UPGRADE ITEM BAG): the words ITEM, BAG and FULL are all on the screen.
bool bag_full_popup(const Lines& lines);
//  storage_full_popup(): 'Your Pokémon storage is full.' (MANAGE POKÉMON, GO TO UPGRADES; 7 December, after CLAIM ALL of a GO Pass): the words STORAGE
//  and FULL are both on the screen.
bool storage_full_popup(const Lines& lines);
bool hatched_page(const Lines& lines);
QString reads_private(const Lines& lines, int count = 150);

//  The words of a league name ("Great League" is GREAT LEAGUE).
QStringList league_words(const QString& league);
struct LeagueLine{
    QString text;
    int x = 0;
    int y = 0;
};
//  The lines that show the league name, best first.
std::vector<LeagueLine> league_lines(const Lines& lines, const QString& league, double threshold = 0.8);
//  The part of the league list that is open now: what is above 'SEE WHAT'S COMING NEXT ON ...' (a tap on the pale leagues under it does nothing).
Lines open_part(const Lines& lines);
//  The leagues on the league list that are open now, top to bottom: (title, max CP).
std::vector<std::pair<QString, int>> read_leagues(const Lines& lines, int width = 1768);
//  The same with the place of each title (its first line), to tap it.
struct OpenLeague{
    QString name;
    int cp = 0;                 //  the most CP a Pokémon may have (10000: no limit)
    int x = 0;
    int y = 0;
};
std::vector<OpenLeague> open_leagues(const Lines& lines, int width = 1768);
//  The league that is fought in when `league` is not on the list under its own name: the first that has all its words in its name ('Holiday Cup: Great
//  League Edition', which the game writes over two lines), else the first with the same CP limit.  Nothing: no open league is like it.
//  (The game opens other leagues every week: from 16 to 22 December 2026 no Great League was on the list, only that one, and 8 rounds of battles ended
//  there without a fight.)
std::optional<OpenLeague> league_instead(const std::vector<OpenLeague>& open, const QString& league);

//  Is this the league list, also when CHOOSE of its title was not read (white letters on a background that moves)?  On 24 and 25 December 2026 "YOUR
//  LEAGUE" was read four rounds of battles long; BACK brought 'Exit the Trainer Battle?', the game was restarted and the other battles were not fought.
//  Two of its words with an open league and its CP limit under them, or two of such leagues.  (The party screen shows one league and its limit; the
//  PARTY tab shows several, in the middle of the screen: see open_leagues(), which only takes the right side.)
bool league_list(const Lines& lines, double k = 1.0);

//  What is on the screen: "map", "party", "welcome", "home", "menu", "exit", "exit_battle", "league"
//  or "other" (see battle_nav.py).
QString screen_kind(const Lines& lines, bool on_map = false, const QString& league = QString(), double k = 1.0);

std::vector<Spot> menu_battle_spots(const Lines& lines, double k = 1.0);
std::vector<Spot> home_battle_spots(const Lines& lines, double k = 1.0);
//  Where the BATTLE button of the Battle screen is when it is not found (battle_nav.HOME_BUTTON_FALLBACK, on the 2208 high screen);
//  home_battle_spots() ends with these, in this order.
inline constexpr size_t HOME_BUTTON_FALLBACKS = 2;
Spot home_button_fallback(size_t index);
bool max_battles_today(const Lines& lines);
std::vector<Spot> collect_spots(const Lines& lines, int height);
QString claim_label(const Lines& lines, double k = 1.0);
struct NextWord{
    QString text;
    int x = 0;
    int y = 0;
};
std::vector<NextWord> next_words(const Lines& lines, double k = 1.0);
bool keep_off_label(const QString& text);
bool go_on_label(const QString& text);
QStringList danger_words(const Lines& lines);
bool premium_above(const Lines& lines, double y);       //  (y is a fraction of a height in pixels: a number with decimals)
bool battle_words(const Lines& lines);
struct ExitSpots{
    Spot yes;
    bool has_no = false;
    Spot no;
};
ExitSpots exit_battle_spots(const Lines& lines, double k = 1.0);
QString party_title(const Lines& lines, double k = 1.0);
QStringList party_members(const Lines& lines, const QStringList& names);
//  The party the game chose: the row with the CP of the Pokémon (party_cps(): cp, x, y from left to right, at most three) and their
//  names under it, read again from a band of their own PARTY_NAMES under that row (party_names(): name and CP, in the order of the CP,
//  only those with a name no farther than PARTY_NAME_X from it).  The reading of the whole screen leaves the names out (build 0.3.0.20).
inline constexpr double PARTY_NAMES[2] = {0.09, 0.185};
inline constexpr double PARTY_NAME_X = 0.12;
struct PartyCp{
    int cp = 0;
    int x = 0;
    int y = 0;
};
std::vector<PartyCp> party_cps(const Lines& lines, int h = 2208);
std::vector<std::pair<QString, int>> party_names(const std::vector<PartyCp>& cps, const Lines& lines, int w = 1768);
//  A name the band left out (build 0.3.0.75: TOXTRICITY, the first of three - the party was taken to be the other two) is read once
//  more from its own tile: the line of the name alone (PARTY_TILE_NAME under the row of the CP, PARTY_NAME_X to each side of its CP),
//  its dark letters made black on white (darker than PARTY_TILE_DARK).  party_tile_name(): the longest word of three letters or more
//  of what was read there, in capitals ("" when there is none).
inline constexpr double PARTY_TILE_NAME[2] = {0.125, 0.185};
inline constexpr int PARTY_TILE_DARK = 110;
QString party_tile_name(const QString& text);
//  A CP that the reading of the whole screen left out (build 0.3.0.78: CP 1498 of Toxtricity, the first of three - the party was taken
//  to be the other two and the switch question was not answered) is read again from its own tile.  The CP numbers of the three tiles
//  stand at PARTY_CP_COLUMNS (in screen widths); a column without one (party_missing_columns(), in pixels) is read from the box
//  PARTY_CP_BOX around it (left, right of the column in screen widths; above, under the row of the other CP numbers in screen
//  heights).  party_tile_cp(): the first number of three or four digits, 100 to 9999, in what was read there (nothing when there is none:
//  a part of a misread number, '1A98', is not taken for a CP).
inline constexpr double PARTY_CP_COLUMNS[3] = {0.33, 0.52, 0.71};
inline constexpr double PARTY_CP_BOX[4] = {0.10, 0.08, 0.025, 0.025};
std::vector<int> party_missing_columns(const std::vector<PartyCp>& cps, int w = 1768);
std::optional<int> party_tile_cp(const QString& text);

//  The search 'shiny&age0' of the Pokemon storage (the shinies of the last day, battle_nav.storage_tiles()): three tiles a row, the CP at
//  the top of each tile, the name under it.  STORAGE_TILE_NAMES: the band of the names under the row of the CP (in screen heights);
//  STORAGE_TOP: above it (in screen heights) are the tabs and the search, not tiles.  storage_tiles(): [(name, cp), ...] row after row,
//  left to right; a tile is a word 'CP' with 2 to 4 digits (or 'CP' and the number after it) below STORAGE_TOP, its name the word of
//  three letters or more in the band under it, no farther than PARTY_NAME_X from it ("" when none).
inline constexpr double STORAGE_TILE_NAMES[2] = {0.06, 0.17};
inline constexpr double STORAGE_TOP = 0.18;
inline const char* const SHINY_SEARCH = "shiny&age0";
std::vector<std::pair<QString, int>> storage_tiles(const Lines& lines, int w = 1080, int h = 2340);

//  The fight: the question in the middle ("shield", "noshield", "switch" or ""), the name boxes, the
//  tiles of the pop-up, the move names, the result ("win", "loss" or "").
QString question_kind(const Lines& lines);
struct NameBox{
    QString name;
    bool has_cp = false;
    int cp = 0;
};
NameBox name_box(const Lines& lines);
std::vector<std::pair<int, int>> popup_tiles(const Lines& lines);
std::pair<QString, QString> button_texts(const Lines& lines, int width);
QString result_kind(const Lines& lines);
QString result_word(const QString& text);
std::vector<Spot> party_use_spots(const Lines& lines, double k = 1.0);


//  ---- the battle parties (battle_nav.py: party_*): the PARTY tab of the Battle screen, a section for each league with a green + and the saved
//  parties (cards: a name with a pencil, the CP of three Pokémon, their slots), the list of the Pokémon that a slot opens (Search, CANCEL, DONE)
//  and 'Set battle party name'.  Seen on 6 December on a phone of 1080 x 2340; the places are fractions of the screen.
inline const char* const PARTY_NAME = "AIPlaysAll";
inline constexpr double PARTY_TAB[2] = {0.70, 0.068};
inline constexpr double PARTY_PLUS_X = 0.866;
inline constexpr double PARTY_PENCIL_X = 0.771;
inline constexpr double PARTY_CP_BELOW[2] = {0.04, 0.11};
inline constexpr double PARTY_SLOT_BELOW = 0.2925;      //  the middle of the slots under the name of the card, and where they are ...
inline constexpr double PARTY_SLOT_X[3] = {0.22, 0.498, 0.776};     //  ... from the left to the right: parts of party_width()
inline constexpr double PARTY_SIGNS_X = 0.75;           //  the pencil and the trash can of a card are right of this part of it, its name left
inline constexpr double PARTY_NAME_FIELD[2] = {0.5, 0.447};
inline constexpr double PARTY_NAME_OK[2] = {0.5, 0.538};
inline constexpr double PICKER_SEARCH[2] = {0.5, 0.248};
inline constexpr double PICKER_SEARCH_WIDE = 0.431;     //  ... and its height on an unfolded phone
inline constexpr double PICKER_DONE[2] = {0.731, 0.93};
struct PartySection{
    QString name;           //  GREAT LEAGUE, ULTRA LEAGUE, MASTER LEAGUE, GYMS & RAIDS, POWER SPOTS
    int cap = 0;            //  1500, 2500, 10000; 0 for the last two
    int y = 0;
};
//  The sections in the order of the tab, with their caps.
const std::vector<std::pair<QString, int>>& party_section_names();
//  The league of a team title as a section: 1500, 2500, 10000 or 0.
int section_cap(const QString& title);
std::vector<PartySection> party_sections(const Lines& lines);
//  "name", "picker", "tab" or "".
QString party_screen(const Lines& lines, int h = 2340);
Spot party_tab_spot(const Lines& lines, int w = 1080, int h = 2340);
//  The tabs BATTLE and PARTY of the Battle screen are read.
bool battle_tabs(const Lines& lines);
struct PartyCard{
    QString name;
    int y = 0;
    std::vector<int> cps;
};
//  `w`: the width of the screen: then the signs next to the name are left out of it, and an empty card is known by its 'SELECT YOUR POKEMON!' too.
std::vector<PartyCard> party_cards(const Lines& lines, double top, double bottom, int h = 2340, int w = 0);
QString party_name(const QString& text);
//  The name on the line of a card, without what is read of its pencil and its trash can.
QString card_name(const Line& line, int w, int h);
bool is_own_party(const QString& name);
//  The game draws the cards of this tab as on a screen of 9 : 16 in the middle of a wider one (27 December 2026, a phone of 1768 x 2208 unfolded: 1242
//  pixels wide).  With fractions of the whole screen the tap on the first slot was 30 pixels left of it, and the list never opened.
double party_width(int w, int h);
std::vector<Spot> slot_spots(int card_y, int w = 1080, int h = 2340);
std::optional<Spot> picker_first(const Lines& lines, int w = 1080, int h = 2340);


//  The checks against the file of answers of battle_nav.py ("golden": its path). One line in "report" for each
//  that went wrong and one that counts; returns how many went wrong (1 when the file is not there or not right).
int run_nav_checks(const QString& golden, QStringList& report);


}
}
}
}
#endif
