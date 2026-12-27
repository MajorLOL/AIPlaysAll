/*  AIPlaysAll Pokemon GO Storage (is there room for another Pokémon?)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Nothing is caught while the Pokémon storage is full, and only the person can make room: the bot transfers no Pokémon.  23 December 2026: the storage was
 *  full after two catches, the bot only spun PokéStops for the rest of the run, and nothing but a line in the log said so.  So it is told, in the log and
 *  to Discord, the moment it is full, again after a day while it still is, and once before that, when few places are left.
 *
 *  - places(): the places used and all places, read at the top of the storage;
 *  - line(): what a line of the bot's log says of the storage, and whether the person must hear of it now.  The lines themselves are held to the golden
 *    files (--mobile-test), so a text that changes there is seen;
 *  - still_full(): it was told less than a day ago.  Then the log says it once more each time that the app is played: on 27 December 2026 both apps were
 *    played for an hour and a half without a catch, and nothing in that log said why.
 *
 *  Pure, for the test.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoStorage_H
#define PokemonAutomation_AIPlaysAll_PokemonGoStorage_H

#include <optional>
#include <QJsonObject>
#include <QString>
#include "AIPlaysAll_PokemonGoNav.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Storage{


struct Places{
    int used = 0;
    int max = 0;
    int left() const{ return used < max ? max - used : 0; }
};
//  "367/375" at the top of the storage.  The text reader also gives it in pieces: "2348 / 2350".
std::optional<Places> places(const Nav::Lines& lines, int height);


inline constexpr int FEW_LEFT = 20;                         //  this many places left, or fewer: told once
inline constexpr double AGAIN_AFTER = 24 * 60 * 60;         //  s: it is still full: told again

struct News{
    bool full = false;                                      //  else: few places left
    std::optional<Places> places;                           //  when they were read before
    bool again = false;                                     //  told less than a day ago: only for the log
    QString title() const;
    QString what() const;
};
//  `app`: what is remembered of the storage of this app (MEMORY_FILE has one for each), so that the next run does not tell the same again; changed when the line
//  says something of it.  `now`: the time (s since 1970).
std::optional<News> line(const QString& text, QJsonObject& app, double now);
News still_full(const QJsonObject& app);
//  Only these lines say something: no need to read MEMORY_FILE for the others.
bool says_something(const QString& text);
inline constexpr const char* MEMORY_FILE = "gamebot_storage.json";

//  For "What failed" (AIPlaysAll_PartCounts.h): how long nothing could be caught.
inline constexpr const char* PART = "Room in the Pokemon storage";
inline constexpr const char* PART_WHY =
    "the storage is full: no catches, no eggs, no Team GO Rocket and no reward of the GO Battle League until you make room in the game";


int run_self_check(QString& log);


}
}
}
}
#endif
