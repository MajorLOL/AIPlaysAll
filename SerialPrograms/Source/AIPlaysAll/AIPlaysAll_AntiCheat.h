/*  AIPlaysAll Anti-Cheat
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A game that is guarded by an anti-cheat is not played. This looks whether
 *  one is there, before a program touches a game in a window of this computer
 *  (AIPlaysAll_PhoneGameWindow.h).
 *
 *  It only looks at names, and only to stay away: of the files in the game's
 *  own folder, and of the processes, services and drivers that run. Nothing is
 *  opened or changed, no memory of another process is read, and nothing is
 *  hidden from anybody. A list that Windows does not give, or a folder that
 *  cannot be read, counts as a no.
 *
 *  The list has the anti-cheats that are known here. One that nobody has heard
 *  of yet is only found when its name says what it is.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_AntiCheat_H
#define PokemonAutomation_AIPlaysAll_AntiCheat_H

#include <functional>
#include <optional>
#include <vector>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_WindowPlace.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{


//  What was seen around a game. Nothing: it could not be looked at.
struct AroundGame{
    //  The game's program, with its folder.
    std::optional<QString> program;
    //  The names of all files and folders around it: names_around().
    std::optional<QStringList> files;
    //  The names of the processes that run now, and of the services and drivers.
    std::optional<QStringList> processes;
    std::optional<QStringList> services;
};

struct AntiCheatAnswer{
    bool play = false;
    //  Why not. Empty: play.
    QString why;
};

//  May the game be played? Not with an anti-cheat, and not when something of
//  the above is missing.
AntiCheatAnswer may_be_played(const AroundGame& around);

//  Is this name one of an anti-cheat, and of which? Nothing: of none.
std::optional<QString> anti_cheat_of_file(const QString& name);
std::optional<QString> anti_cheat_that_runs(const QString& name);


//  What stands in one folder. Nothing: it could not be read.
struct FolderEntry{
    QString name;
    bool folder = false;
};
using ReadFolder = std::function<std::optional<std::vector<FolderEntry>>(const QString& folder)>;

//  The names of all files and folders in the folder of this program and below it,
//  and of what stands beside that folder, up to three folders higher (a game can
//  keep its anti-cheat there). Not of a folder with many programs, such as
//  "Program Files". Nothing as soon as one folder could not be read: half a list
//  would say that there is none.
std::optional<QStringList> names_around(const QString& program, const ReadFolder& read);


//  Looks around the program of this window. "with_files": also in its folder
//  (some seconds for a large game, "busy" is called in between and may throw);
//  without it "files" is left out. Windows only: elsewhere nothing could be
//  looked at.
AroundGame look_around(WindowHandle window, bool with_files, const std::function<void()>& busy = nullptr);


void add_tests_AntiCheat(UnitTestDatabase& database);


}
}
#endif
