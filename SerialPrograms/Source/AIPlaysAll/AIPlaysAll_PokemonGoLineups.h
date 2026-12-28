/*  AIPlaysAll Pokemon GO Lineups (the known Pokémon of Team GO Rocket, and the best three of your own against them)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The party that the game recommends for a battle with Team GO Rocket is the three Pokémon with the highest CP, whoever is in front of you (seen on a real
 *  phone, 24 December 2026).  But what a Grunt fights with is known before the battle:
 *
 *  - The line of the Grunt on the screen with BATTLE gives the type away: "Coiled and ready to strike!" is always a poison one.  Cliff, Arlo, Sierra and
 *    Giovanni have their name there ("Leader Arlo", over Team GO Rocket Leader), and lines of their own.  who() knows all of these (English, the language
 *    that the bot plays in).
 *  - The three Pokémon of each of them (every one is chosen by the game from up to three) are on LeekDuck (leekduck.com/rocket-lineups), and the open project
 *    ScrapedDuck (github.com/bigfoott/ScrapedDuck) puts them in a JSON file for other programs.  Book reads it at most once a day and keeps it in the
 *    folder of the bot (go_rocket.json).  Nothing is sent: a plain download of a public file.
 *  - Your own Pokémon come from the last scan (the collection of the teams).  Without a scan the recommended party stays.
 *
 *  choose() plays the battle in rough numbers: how long one Pokémon needs for the other and what it loses, one after the other with the HP that is left, for
 *  every line-up that this Grunt can have.  The moves of your Pokémon are mostly not known (the scan does not read them), so their time is the average over
 *  the moves that they can have: one that is only good with a rare move does not win.  The party that is on the screen is played the same way, and it
 *  is only changed when another one does clearly better.
 *
 *  The strength of a Grunt's Pokémon is not public.  Measured by players: about 0.63 x 4 times (base attack + 15) and 0.63 x 2 times (base defense + 15),
 *  charged attacks at half strength, no shields; a leader and Giovanni are a bit stronger and shield the first two charged attacks (gamepress.gg and
 *  bulbapedia.bulbagarden.net).  The choice is a comparison of your own Pokémon with each other, so it does not hang on the exact number.  Against a leader
 *  it did: at the full strength every party of a real scan loses on paper, and then the recommended one seems as good as any.  Those battles are played at
 *  three strengths (LEADER_PARTS of the .cpp), an assumption too.
 *
 *  Nothing of this comes from the Python code.  Experimental: held to run_lineup_checks() (--mobile-test), not tried in a battle on a real phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoLineups_H
#define PokemonAutomation_AIPlaysAll_PokemonGoLineups_H

#include <array>
#include <functional>
#include <optional>
#include <set>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoBattle.h"
#include "AIPlaysAll_PokemonGoNav.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Lineups{


inline constexpr const char* SOURCE_URL = "https://raw.githubusercontent.com/bigfoott/ScrapedDuck/data/rocketLineups.min.json";
inline constexpr const char* SOURCE_NAME = "LeekDuck (through ScrapedDuck)";
inline constexpr const char* CACHE_FILE = "go_rocket.json";
inline constexpr double REFRESH_EVERY = 24 * 3600;      //  s between two downloads (the line-ups change about once a month)
inline constexpr double RETRY_AFTER = 3600;             //  s before another try when a download failed
inline constexpr double GAIN = 0.15;                    //  the party is changed when another one does this much better (Choice::score or Choice::wins)


//  ---- the line-ups

//  One line-up of the file: for each of the three places the Pokémon (the ids of the battle data) that the game chooses from.
struct Lineup{
    QString name;                                       //  "Poison-type Female Grunt", "Cliff", "Male Grunt"
    QString type;                                       //  "poison"; "" when the Grunt has no type, and for a leader and Giovanni
    std::array<QStringList, 3> places;
};

//  The line-ups of the file.  One with an empty place, or with a place whose Pokémon are all not known, is left out.  `error` says what was wrong with the
//  file when nothing could be read.  (Needs the data of the battles.)
std::vector<Lineup> parse(const QByteArray& json, QString* error = nullptr);

//  Who is it: the type of the Grunt ("poison"), "any" (a Grunt without a type), "decoy", "cliff", "arlo", "sierra" or "giovanni"; "" when nothing on this
//  screen says so.
QString who(const Nav::Lines& screen);
//  The line-ups that this one can have (two for "any" and for the water Grunts: the screen does not say which).
std::vector<Lineup> of(const QString& who, const std::vector<Lineup>& all);
//  "a poison Grunt", "Cliff" for the log.
QString title(const QString& who);


//  The line-ups of a running bot: downloaded when they are older than REFRESH_EVERY, kept in a file, read back when the download fails.
class Book{
public:
    //  `fetch`: downloads a URL (throws std::exception when it fails).  `folder`: where go_rocket.json is kept (empty: only in memory).
    Book(std::function<QByteArray(const QString& url)> fetch, const QString& folder, std::function<void(const QString&)> log);
    //  The line-ups as they are known at `now` (s since 1970; downloads first when it is time).
    const std::vector<Lineup>& lineups(double now);

private:
    void load_file();
    void use(const QByteArray& data, double fetched);

    std::function<QByteArray(const QString&)> m_fetch;
    QString m_folder;
    std::function<void(const QString&)> m_log;
    std::vector<Lineup> m_lineups;
    double m_fetched = 0;
    double m_tried = 0;
    bool m_loaded = false;
};


//  ---- your own Pokémon

struct Own{
    Battle::Mon mon;                                    //  its stats (the moves in it are not used)
    QString name;                                       //  what to search for in the list of the game
    int cp = 0;
    QStringList fast;                                   //  the moves that it can have, or those that were read
    QStringList charged;
};
//  The Pokémon of a collection file.  One whose CP does not go with its HP, or with its level and IVs, was misread, and is left out; and so is one that is
//  not there any more.
std::vector<Own> own_from(const QJsonObject& collection);

//  A Pokémon of the party on the screen: its CP, the name that was read ("" when it was not) and the part of its HP that it has left.
struct Member{
    int cp = 0;
    QString name;
    double health = 1.0;
};
typedef std::array<Member, 3> Party;
//  Pokémon that are not to be taken, by search name and CP: those that the list does not have, or that have lost too much HP.
typedef std::set<std::pair<QString, int>> LeftOut;

struct Choice{
    std::array<std::pair<QString, int>, 3> party;       //  the search name and the CP for each place
    //  How it goes, 0 to 2: under 1 the part of the enemy's HP that is beaten, from 1 up a win with (that minus 1) of the own HP left.  The average over the
    //  line-ups that are possible.
    double score = 0;
    double now = 0;                                     //  the same for the party that is on the screen
    double wins = 0;                                    //  the part of the line-ups that is beaten, by the new party and by the one of now
    double wins_now = 0;
};
//  The best three against these line-ups, or nothing when the party on the screen is as good (GAIN).  A Pokémon of the party that stays keeps its place,
//  and no two of the same species are taken.
std::optional<Choice> choose(const std::vector<Lineup>& lineups, const std::vector<Own>& own, const Party& now, const LeftOut& out = LeftOut());


//  ---- the check: "FAILED: ..." lines in `report`; the last line says how many were done.  Returns how many failed.  (Loads the data of the battles that is
//  in the program when nothing was loaded.)
int run_lineup_checks(QStringList& report);


}
}
}
}
#endif
