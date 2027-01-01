/*  AIPlaysAll Old Settings
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The settings file is named after the program. Pokemon Automation's program
 *  is SerialPrograms.exe (UserSettings/SerialPrograms-Settings.json), this one
 *  AIPlaysAll.exe (AIPlaysAll-Settings.json). A computer that has run
 *  SerialPrograms in the same folder has its settings in that file, so the
 *  first start of AIPlaysAll takes them over: the old file is copied to the
 *  new name, when the new one is not there yet. Nothing is overwritten and
 *  nothing is deleted (SerialPrograms still finds its file).
 *
 *  The small stores of QSettings (Setup, Updates, PiCard: in the user's
 *  settings of Windows, %APPDATA%) are in a folder "AIPlaysAll".
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_OldSettings_H
#define PokemonAutomation_AIPlaysAll_OldSettings_H

#include <string>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The settings file of Pokemon Automation's program.
extern const char* const OLD_SETTINGS_FILE_NAMES[1];

//  "folder" ends with "/" (as SETTINGS_PATH() does). True when an old file
//  was copied to "new_file_name": that is, when one is there and the new one
//  is not. "taken_from" (when given) gets the name of the file that was
//  copied. False when there was nothing to take over, or when the name has
//  not changed, or when the copy failed (the program then starts with new
//  settings, as on a computer that never had any).
bool take_over_old_settings(const std::string& folder, const std::string& new_file_name, std::string* taken_from = nullptr);

//  The file of the program's QSettings store "application" ("Setup",
//  "Updates", "PiCard"), in UTF-8 (this header is also read where Qt is
//  not): QSettings(QString::fromStdString(path), QSettings::IniFormat).
std::string settings_store(const char* application);

//  A program's name in the list as it is now, for a name that was kept by an
//  older build. "AutoStory" and "AutoStory (Emerald)" are called "Auto Story",
//  as in every other game (29 December 2026), also behind the name of the game
//  ("Pokemon FRLG: AutoStory"). Any other name stays as it is.
std::string program_name_now(const std::string& name);

//  The same for the name of a game's list: "Nintendo 3DS" is "Nintendo 2DS/3DS"
//  since 1 January 2027 (the two play the same games). program_name_now()
//  knows it in front of a program's name ("Nintendo 3DS: AI Plays").
std::string list_name_now(const std::string& name);



}
}
#endif
