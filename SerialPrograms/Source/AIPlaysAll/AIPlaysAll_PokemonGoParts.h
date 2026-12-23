/*  AIPlaysAll Pokemon GO Parts (how each part of the Pokémon GO bot went, for "What failed": AIPlaysAll_PartCounts.h)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The steps of the bot (Rocket, Flow, Gifts, ...) say with a word how they went ("failed", "nothing", the number of items) and in the log why.  They
 *  are held line by line to the golden files (--mobile-test), so nothing is added to them: what they return and the lines they wrote are read here, by
 *  PhoneBot around each of them (AIPlaysAll_PokemonGoBot.cpp).  Those lines are held to the golden files too, so a text that changes there is seen.
 *
 *  Pure, for the test.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoParts_H
#define PokemonAutomation_AIPlaysAll_PokemonGoParts_H

#include <map>
#include <optional>
#include <string>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PartCounts.h"
#include "AIPlaysAll_PokemonGoFlow.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Parts{


//  The names of the parts.
inline constexpr const char* ROCKET = "Team GO Rocket battle";
inline constexpr const char* BATTLES = "GO Battle League";
inline constexpr const char* GIFTS = "Gifts of friends";
inline constexpr const char* QUESTS = "GO Pass and research rewards";
inline constexpr const char* EGGS = "Egg in an incubator";
inline constexpr const char* BAG = "Clean up the bag";
inline constexpr const char* TEAMS = "Weekly round of the teams";
inline constexpr const char* PARTY = "Battle party";
inline constexpr const char* SHINIES = "Look for new shinies";
inline constexpr const char* START = "Start Pokemon GO";
//  These fail now and then by themselves (Kind::LUCK).
inline constexpr const char* SPIN = "Spin a PokeStop";
inline constexpr const char* CATCH = "Catch a Pokemon";
inline constexpr const char* OPEN = "Open a Pokemon on the map";
inline constexpr const char* FAST_CATCH = "Fast catch";

//  How a go at a part went; none: it was not a go (nothing was tried, or the person stopped it).
struct Result{
    PartCounts::Outcome outcome = PartCounts::Outcome::WORKED;
    std::string why;
};

//  `lines`: what the bot wrote in the log during the go.  `fought`: a fight was on the screen.
Result rocket_result(const QString& result, bool fought, const QStringList& lines);
std::optional<Result> battles_result(const Flow::Run& run, const QStringList& lines);
std::optional<Result> gifts_result(const QStringList& lines);           //  (no name of a friend in the reason)
Result menu_result(const QString& result, const QStringList& lines);    //  the GO Pass and the eggs: "claimed", "nothing", "failed" ...
Result bag_result(int discarded, const QStringList& lines);
//  The parties: `made` of the `wanted` leagues hold their team (also one that held it already).  `stopped`: the time of the run was up.
Result party_result(int made, int wanted, bool stopped, const QStringList& lines);
//  The weekly round: `done` when the leagues were read, whatever became of the storage after that.
Result teams_result(bool done, bool stopped, const QStringList& lines);
std::optional<Result> spin_result(bool spun, const QStringList& lines);
//  The last line with this start, without it ("party: ..."); the last line of all when there is none.
std::string last_reason(const QStringList& lines, const QString& start = QString());


//  A line of the weekly round of the teams that says that it went on to the next Pokémon.  The round takes more than half an hour and counts nothing (no
//  PokéStop, no catch), so these lines are its progress for the stuck watch.
bool round_goes_on(const QString& line);


//  The parts that only the lines of the log tell: starting the game, opening a Pokémon on the map, the fast catch.
class LineWatch{
public:
    struct Note{
        const char* part;
        PartCounts::Kind kind;
        Result result;
        double seconds = 0;
    };
    //  A line of the bot; `now` in seconds.
    std::optional<Note> line(const QString& text, double now);

private:
    std::optional<double> m_starting;
    std::optional<double> m_tapped;
    std::optional<double> m_fast;
};


int run_self_check(QString& log);


}
}
}
}
#endif
