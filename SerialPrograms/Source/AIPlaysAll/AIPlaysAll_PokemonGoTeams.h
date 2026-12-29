/*  AIPlaysAll Pokemon GO Teams (your Pokémon on the phone: the scan of the storage, the leagues, the tags and the moves of the teams)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A port of the steps on the phone that Mobile/gamebot.py takes for "Your Pokémon and teams" (the sums are AIPlaysAll_PokemonGoCollection):
 *
 *  - open_storage(): from the map, main menu -> POKÉMON -> the tab POKEMON or TAGS (each screen is read before anything is tapped);
 *  - bars(), read_page(): the appraisal of a Pokémon: its three bars (their colours in the white panel at the bottom left), the CP above it (the
 *    text lighter than the background around it, read with only C, P and digits), the name on its card, the HP under it and its types;
 *  - scan_collection(): storage -> (search) -> the first Pokémon -> APPRAISE, then one Pokémon after the other with a swipe: name, CP, HP, IVs and
 *    the species and level that fit them (Collection::identify); a closed appraisal is opened again; the end of the list is the same Pokémon three
 *    times; kept in the collection every 20 Pokémon and at the end.  With a flag (shadow, lucky, purified) the search only marks those;
 *  - make_league_tags(): a tag for each league of now (TAGS -> + -> CREATE TAG: name, colour, DONE), unless it is there already;
 *  - tag_team_members(): the tag of its league on each team member and reserve (search it by name and CP, its page, the tag button);
 *  - check_team(): the candy, candy XL, stardust and moves of the team members and reserves, read on their pages;
 *  - read_leagues(): the leagues on the league list of the Battle screen (the walk of AIPlaysAll_PokemonGoFlow), matched to PvPoke's formats.
 *
 *  Like the rest it knows nothing of the phone: it is given a Host (that of the bag, with the text reader for one line, the collection of the game,
 *  the species of PvPoke and the clock of the wall).  run_teams_checks() holds it, in every build (--mobile-test), to
 *  tests/fixtures/teams_golden.json.qz that Mobile/tools/make_teams_golden.py made with the Python code: the same pictures and readings in, and the
 *  same taps, swipes, adb commands, log lines, sleeps and saved pictures out, at the same moments of a fake clock, with the same collection after.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoTeams_H
#define PokemonAutomation_AIPlaysAll_PokemonGoTeams_H

#include <functional>
#include <optional>
#include <utility>
#include <vector>
#include <opencv2/core.hpp>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include "AIPlaysAll_PokemonGoBag.h"
#include "AIPlaysAll_PokemonGoCollection.h"
#include "AIPlaysAll_PokemonGoNav.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Teams{


//  ---- the numbers (fractions of the screen; the canvas is 1768 x 2208)

inline constexpr double TAG_PLUS[2] = {0.145, 0.885};       //  the round + on the TAGS tab
inline constexpr double FIRST_TILE[2] = {0.205, 0.45};      //  the first Pokémon of the storage (when its CP is not read)
inline constexpr double MENU_RB[2] = {0.88, 0.905};         //  the round menu button at the bottom right of a Pokémon's page
inline constexpr double SCAN_SWIPE[4] = {0.85, 0.30, 0.15, 0.30};   //  to the next Pokémon (from right to left, high on the screen)
inline constexpr int SCAN_SAME = 3;                         //  the same Pokémon this many times after a swipe: the end of the list
inline constexpr int SCAN_EVERY_SAVE = 20;                  //  the scan is kept every so many Pokémon
inline constexpr double TAG_COLOURS[4][2] = {{0.36, 0.405}, {0.475, 0.405}, {0.585, 0.405}, {0.695, 0.405}};
inline constexpr double BARS_BOX[4] = {0.02, 0.50, 0.45, 0.93};     //  the panel with the three appraisal bars (x0, y0, x1, y1)
inline constexpr double CP_BOX[4] = {0.035, 0.14, 0.25, 0.75};      //  (y0, y1, x0, x1): 'CP 3007' above the Pokémon, white on the background
inline constexpr double HP_BOX[4] = {0.56, 0.592, 0.38, 0.62};      //  '161 / 161 HP' under the name
inline constexpr double CP_TEXT[4] = {0.045, 0.122, 0.28, 0.72};    //  only the 'CP 3007' line, above the arc
inline constexpr double NAME_BOX[4] = {0.49, 0.545, 0.2, 0.8};      //  the name (or nickname) on the white card, above the HP bar
inline const char* const CP_CHARS = "CPcp0123456789";
inline const char* const NAME_CHARS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.'- ";
inline const char* const HP_CHARS = "0123456789/HP ";


//  ---- the phone, the person and the files

class Host : public virtual Bag::Host{
public:
    //  _tess_line(img, chars): one line of text (tesseract --psm 7) with only these characters.
    virtual QString tess_line(const cv::Mat& img, const QString& chars) = 0;
    //  The collection of the game (collection.json of the app that is played; {} when there is none) and keeping it.
    virtual QJsonObject load_collection() = 0;
    virtual void save_collection(const QJsonObject& collection) = 0;
    //  The teams that were made last ({} when none were).
    virtual QJsonObject load_teams() = 0;
    //  Make the teams again from this collection (collection.make_teams()).
    virtual void make_teams(const QJsonObject& collection) = 0;
    //  PvPoke's species.
    virtual const Collection::Table& table() = 0;
    //  PvPoke's formats (for the names of the leagues).
    virtual QJsonArray formats() = 0;
    //  The package of the game that is played (each app another account).
    virtual QString game() = 0;
    //  time.strftime("%Y-%m-%d %H:%M").
    virtual QString now_text() = 0;
    //  write_battle_team(): the team of the league that is fought in (of the app that fights) becomes battle_team.json.  `teams`: the teams file.
    virtual bool write_battle_team(const QJsonObject& teams) = 0;
};

typedef std::function<bool()> Stop;


//  ---- the readers

std::optional<std::pair<int, int>> green_button(const cv::Mat& img, double y0 = 0.6, double y1 = 0.97);
//  The three appraisal bars [attack, defense, hp] (0..15), or nothing.
std::optional<std::vector<int>> bars(const cv::Mat& img);
std::optional<int> read_cp(Host& host, const cv::Mat& img);
QString read_name(Host& host, const cv::Mat& img);
std::optional<int> read_hp(Host& host, const cv::Mat& img);

struct Page{
    QString name;                       //  "" when not read
    std::optional<int> cp;
    std::optional<int> hp;
    std::optional<QStringList> types;
};
Page read_page(Host& host, const cv::Mat& img, const Nav::Lines& lines);
//  The number over a label of a Pokémon's page (STARDUST, CANDY, CANDY XL): the one closest to the label from the left or the right.  The reader puts
//  the three numbers in one line, and the labels too: the first number of that line was the stardust, which was kept as the candy (23 December).
//  `k`: the size of the screen (1 for a height of 2208); `exclude`: a label with this word next to it is another one.
std::optional<long long> number_above(const Nav::Lines& lines, const QString& word, double k, const QString& exclude = QString());
//  The three of them on a page of `w` wide.  The labels are small and pale, and were not read at all on 8 of 12 pages on 23 December: the row with a
//  number in the middle and one on each side ("123.456 317 50") is looked for first, the labels say which number is which when one of the three is missing.
struct PageNumbers{
    std::optional<long long> stardust;
    std::optional<long long> candy;
    std::optional<long long> xl;
};
PageNumbers page_numbers(const Nav::Lines& lines, int w, double k);
//  A move of this species in a line of its page, "" when there is none.  Next to the name are the sign of the type, the bars of a charged attack and
//  the damage, and with a bonus that is "14+6": the whole line is not close enough to the name then, the words of three letters or more are.  The line
//  SHADOW BONUS under the moves of a shadow Pokémon is not the move Shadow Bone.
QString move_of_line(const QString& text, const Collection::Species* row);


//  ---- the steps

//  From the map: main menu -> POKEMON -> the tab ("POKEMON" or "TAGS").  The picture and its lines, or nothing.
std::optional<std::pair<cv::Mat, Nav::Lines>> open_storage(Host& host, const QString& tab);
//  The leagues of the league list now, kept in the collection.  Empty when they were not read.
std::vector<Collection::League> read_leagues(Host& host);
//  A tag for every league, unless it is there already.  Returns the names.
QStringList make_league_tags(Host& host, const std::vector<Collection::League>& leagues);
//  Scan the storage (see the top).  Returns the number of Pokémon read.
int scan_collection(Host& host, std::optional<int> limit = {}, const QString& search = QString(), const Stop& stop = Stop(), const QString& flag = QString());
//  Moves, candy and stardust of the team members and reserves.  Returns how many were read.
int check_team(Host& host, const Stop& stop = Stop());
//  The tag of its league on each team member and reserve.  Returns how many got it.
int tag_team_members(Host& host, const QJsonObject& teams);

//  STORAGE_SEARCH of gamebot.py: the Pokémon that may go (two or more of the kind, nothing special, under 1500 CP).
inline const char* const STORAGE_SEARCH =
    "count2-&!shiny&!legendary&!mythical&!ultra beasts&!4*&!3*&!favorite&!#&!costume&!lucky&!shadow&!purified&!traded&!background"
    "&!dynamax&!gigantamax&!xxl&!xxs&cp-1500";
inline constexpr double STORAGE_SEARCH_Y = 0.15;    //  the search field near the top of the storage (fraction of the height), when not read
struct StorageLook{
    bool ok = false;
    std::optional<int> used;
    std::optional<int> max;
    QString why;
    cv::Mat shot;                                       //  the result of the search (gamebot: "shot")
    Nav::Lines lines;                                   //  and what OCR read on it ("lines")
};
//  storage_look(): from the map, main menu -> POKÉMON -> search with `search` -> a picture of what came up (debug/g_storage_result.png)
//  -> back to the map.  Nothing is selected and nothing is sent away: this shows which Pokémon the search would pick.
StorageLook storage_look(Host& host, const QString& search = QString::fromUtf8(STORAGE_SEARCH));

//  gamebot.new_shinies(): the shinies of a search 'shiny&age0' (Nav::storage_tiles()) that were not told yet.  `seen` is {"NAME|CP": time
//  told}; it comes back without the ones older than keep_days and with the fresh ones added.
std::vector<std::pair<QString, int>> new_shinies(const std::vector<std::pair<QString, int>>& found, QJsonObject& seen, double now, int keep_days = 3);


//  ---- the battle parties (gamebot.make_battle_parties()): the game fights with the saved party of a league, so the team of each league becomes a
//  saved party named AIPlaysAll on the PARTY tab of the Battle screen (see Nav: party_*).  The player's own parties are left alone: the bot fills
//  its own card, or makes one with the + of the section; each member is searched by name and CP ("Lapras&cp1489") in the list of the Pokémon,
//  in the order lead, switch, closer; DONE; the card is named AIPlaysAll.

struct PartyWant{
    QString section;                                    //  GREAT LEAGUE, ULTRA LEAGUE or MASTER LEAGUE
    QString title;                                      //  the team's league
    std::vector<std::pair<QString, int>> members;       //  (the name to search, CP) of lead, switch, closer
};
//  The members of the team of a league that can fight now: that of "ready" (Collection::ready_teams()) where the file has three for it, else that of
//  "teams"; empty without three.  "teams" is made of what your Pokémon can become (Litleo of CP 507 for the Great League, 23 December 2026).
QJsonArray team_to_play(const QJsonObject& teams, const QString& title);
//  The Pokémon of "ready" (the team and its reserves) for the league that a party screen names, the one that is worth most first: the name to search
//  for and the CP.  Empty when the file has none for that league: a cup is never taken for the league of its CP, it does not take every type.
std::vector<std::pair<QString, int>> fighters(const QJsonObject& teams, const Nav::Lines& party_screen);
//  party_wanted(): the leagues of a teams file with a whole team (the first team of a section counts).  One that is not there yet (a member has to
//  evolve, or has less than PARTY_READY of the CP it is made for) gets no party, because the battles would be fought with it: `not_ready` says which
//  ("GREAT LEAGUE: Litleo CP 507 of 1493, ...").  `too_few`: the leagues for which fewer than three can fight now (Collection::is_away()).
inline constexpr double PARTY_READY = 0.85;
std::vector<PartyWant> party_wanted(const QJsonObject& teams, const Collection::Table& table, QStringList* not_ready = nullptr, QStringList* too_few = nullptr);
//  parties_due(): a team changed since its party was made (the collection keeps "parties": {section: [cp, cp, cp]}).
bool parties_due(Host& host);
//  Why a teams file has to be made again from the collection, without a new scan: "" when it has not.  It was made by a build that did not know the teams to
//  play with now, or one of its Pokémon was not read well (Collection::well_read()) or is gone.
QString teams_outdated(const QJsonObject& teams, const QJsonObject& collection);
//  Makes them again when they are, or when a Pokémon that could not fight is tried again; is that done?  (Throws what Host::make_teams() throws.)
bool renew_teams(Host& host);
//  s that a Pokémon that is pale in the list (Party::is_pale()) is left out of the teams to play with.  It can have its HP back after that, and a run at the
//  same time on the next day tries it again.
inline constexpr double AWAY_FOR = 20 * 3600;
//  away_again(): takes that mark off the ones that have it the longest, AWAY_AGAIN at most in AWAY_FOR.  (Fewer than PARTY_REPLACED: with more of them
//  without HP the party would come to an end at the same Pokémon every day.)  Which ones: "" without any; `collection` is not saved.
inline constexpr size_t AWAY_AGAIN = 2;
QString away_again(QJsonObject& collection, const QString& now);
//  make_battle_parties(): returns how many parties hold their team afterwards.  A Pokémon that the list has not got any more is kept as gone in the
//  collection, one that is pale in it as away; the teams are made again without it and the party gets its new team in the same run (a league
//  PARTY_REPLACED times at most).
inline constexpr int PARTY_REPLACED = 3;
int make_battle_parties(Host& host, const QJsonObject& teams, const std::function<void()>& beat = {}, const Stop& stop = Stop());


//  The titles of the teams of a teams file in the order of its leagues (the object of Qt sorts its keys).
QStringList team_titles(const QJsonObject& teams);
//  collection.battle_team_entries() on a teams file: the team of the league that is fought in (lead, switch, closer), empty when there is no
//  team of three for it.
QJsonArray battle_team_from_file(const QJsonObject& teams, const QString& league);

//  TEAMS_EVERY: the weekly round is due this long after the last one.
inline constexpr double TEAMS_EVERY = 6.5 * 24 * 3600;
//  teams_due(): the weekly round is due for a collection whose last round ("refreshed", local time) is this long ago.
bool teams_due(const QJsonObject& collection, double now);
//  teams_refresh(): the weekly round of a game: the leagues; when they changed (or never), a tag for each; the Pokémon of the last week (or all,
//  the first time); shadow, lucky and purified; the teams; their moves and candy; their tags (when the leagues changed); the battle team.
//  false: the leagues were not read.
bool teams_refresh(Host& host, const Stop& stop = Stop());


//  Plays the stories of tests/fixtures/teams_golden.json.qz (what the Python code did) on the port and says in `report` what went another way.
//  Returns how many stories went another way.
int run_teams_checks(const QString& golden, QStringList& report);


}
}
}
}
#endif
