/*  AIPlaysAll Save Backup Panel
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The list of the copies of your saves (AIPlaysAll_SaveBackup.h), in a panel of
 *  the main window: which game, which copy, and back with it. Opened with the
 *  button at "Copies of Your Saves" in the settings.
 *
 *    - Of a game in the built-in mGBA, a copy is put back into the emulator.
 *    - Of a modded Switch, it is sent to the SD card, for JKSV
 *      (AIPlaysAll_SwitchSaves.h). A second page sets that Switch up.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SaveBackupPanel_H
#define PokemonAutomation_AIPlaysAll_SaveBackupPanel_H

#include <string>
#include <vector>
#include <QString>
#include <QStringList>

class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The copies of one save: a game, and on a Switch also a user.
struct SaveSource{
    bool modded_switch = false;
    QString game;               //  as its folder is called, without the number
    std::string title_id;       //  (Switch)
    QString owner;              //  (Switch) the user; empty: the save of no user
    QString folder;             //  with a slash at the end
    QStringList copies;         //  the newest first

    QString label() const;      //  "Pokemon Violet, Ash (modded Switch)"
};

//  All of them, in the folder of the copies. "open_game": the game that is in
//  the built-in mGBA now, which is in it without copies too (empty: none).
std::vector<SaveSource> save_sources(const QString& root, const QString& open_game);


//  Opens the list in the window of "in".
void show_save_copies(QWidget* in);


//  The check of the panel for the test of the setup: how many checks failed.
//  "folder": where pictures of the panel go (empty: nowhere).
int run_save_copies_panel_check(const QString& folder, QString& log);


}
}
#endif
