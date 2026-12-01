/*  AIPlaysAll Old Settings
 *
 *  Part of AIPlaysAll (Claude GG before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The settings file is named after the program. Until build 97 the program
 *  was SerialPrograms.exe (UserSettings/SerialPrograms-Settings.json), from
 *  build 98 ClaudeGG.exe (ClaudeGG-Settings.json), and since 30 November 2026
 *  it is AIPlaysAll.exe (AIPlaysAll-Settings.json). A computer that has run an
 *  older build has its settings in an old file, so the first start of the new
 *  name takes them over: the newest old file is copied to the new name, when
 *  the new one is not there yet. Nothing is overwritten and nothing is deleted
 *  (a build with an old name still finds its file).
 *
 *  The other files of the settings folder (the keys of Claude's panel, OBS,
 *  Twitch, the phone's token...) were ClaudeGG-*.json and are AIPlaysAll-*.json
 *  now: they are moved to their new names, never over a file that has its new
 *  name already. Moved, not copied: a key that is forgotten in the program
 *  must not come back from the old file at the next start.
 *
 *  The small stores of QSettings (Setup, Updates, PiCard: in the user's
 *  settings of Windows, %APPDATA%) were in a folder "ClaudeGG" and are in
 *  "AIPlaysAll" now: the old file is copied the first time, as above.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_OldSettings_H
#define PokemonAutomation_AIPlaysAll_OldSettings_H

#include <string>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The settings files of the builds from before the program was renamed,
//  the newest first.
extern const char* const OLD_SETTINGS_FILE_NAMES[2];

//  "folder" ends with "/" (as SETTINGS_PATH() does). True when an old file
//  was copied to "new_file_name": that is, when one is there and the new one
//  is not. "taken_from" (when given) gets the name of the file that was
//  copied. False when there was nothing to take over, or when the name has
//  not changed, or when the copy failed (the program then starts with new
//  settings, as on a computer that never had any).
bool take_over_old_settings(const std::string& folder, const std::string& new_file_name, std::string* taken_from = nullptr);

//  The other files: "ClaudeGG-<rest>" is moved to "AIPlaysAll-<rest>" when
//  that is not there yet. Not the settings file of the program itself (see
//  above) and not the logs. The number of files moved.
int take_over_renamed_files(const std::string& folder);

//  The file of the program's QSettings store "application" ("Setup",
//  "Updates", "PiCard"), in UTF-8 (this header is also read where Qt is
//  not): QSettings(QString::fromStdString(path), QSettings::IniFormat). Before
//  it is there, the store of the old name (organization "ClaudeGG") is
//  copied to it, when there is one.
std::string settings_store(const char* application);



}
}
#endif
