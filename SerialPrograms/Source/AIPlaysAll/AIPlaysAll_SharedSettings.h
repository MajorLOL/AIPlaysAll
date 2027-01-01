/*  AIPlaysAll Shared Settings
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What is the same in every installation: the look (Night, Day, or a classic
 *  one), the language, whether Windows starts the program, whether a program
 *  goes on after a restart, and whether the screen is kept on.
 *
 *  Each installation is a process with settings of its own, and these were some
 *  of those: in the one window that shows them all, the screen went from dark to
 *  light and from English to Dutch when you went from one console to another,
 *  and "Start with Windows" did nothing in any but the first (29 December 2026).
 *  Now what is picked in one of them is written to
 *
 *      UserSettings/AIPlaysAll-Shared.json    (in the folder of installation 1)
 *
 *  and the others, and the main window, take it within a second. The first time
 *  there is no such file: then the look and the language of installation 1 are
 *  those for all, and a switch is on when it is on in any of them.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SharedSettings_H
#define PokemonAutomation_AIPlaysAll_SharedSettings_H

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{


class SharedSettings{
public:
    enum class Role{
        FIRST,      //  installation 1: gives what was never shared yet
        OTHER,
        FOLLOWS,    //  the main window: takes them, and never gives one
    };
    SharedSettings(QString file, Role role);

    //  "own": what this process has now (a name and a text for each). Returns
    //  the ones that it has to take. What was picked here since the last call
    //  goes to the others.
    QJsonObject step(const QJsonObject& own);

    //  What is shared now.
    QJsonObject read() const;

private:
    bool write(const QJsonObject& shared) const;

private:
    const QString m_file;
    const Role m_role;
    //  What was shared last, read or written: something else in this process
    //  was picked here.
    QJsonObject m_last;
};

//  One of these settings files of installations has this switch on ("name" as
//  in the file: START_WITH_WINDOWS).
bool any_has_on(const QStringList& settings_files, const QString& name);

//  Takes what is shared now, and looks once a second from then on. After the
//  settings are read and before a window is made. Not in a test run.
void start_shared_settings();


}
}
#endif
