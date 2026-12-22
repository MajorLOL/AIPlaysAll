/*  AIPlaysAll Disk Clean-up: what the program leaves on the disk, and what goes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  12 December 2026: the disk of the program went from 10.6 GB free (10
 *  December) to 2.0 GB, and nothing was ever cleaned up. What the program
 *  itself keeps grows with every run: the pictures of the Pokemon GO sight
 *  diary (PokemonGo/sight/<day>/, 200-500 MB a day, stopped at 1 GB), the
 *  pictures of the GO bot, the error pictures and error reports (a video of
 *  17 MB each), the pictures of failed AutoStory steps, the pictures of every
 *  reset of a shiny hunt (AIPlaysAll_ResetPictures.h), crash reports, test
 *  log zips and the logs that were rotated at 50 MB.
 *
 *  At every start (a few minutes after, in the background) and then once a
 *  day, each installation removes from its own folder (RUNTIME_BASE_PATH())
 *  only those files, and only when they are older than 14 days. Never:
 *  settings (UserSettings/), the pictures of the AutoStory's saves, the
 *  resources and models, the JSON files of the GO bot, the log in use,
 *  the screenshots and shiny clips a person keeps. Updates/ has its own
 *  clean-up (clean_old_updates() in AIPlaysAll_Updater.h).
 *
 *  "Copy for Claude" and the test log zip get a block "## Disk": the free
 *  space and how much each of these folders takes, so a full disk can be
 *  traced to the program or not.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DiskCleanup_H
#define PokemonAutomation_AIPlaysAll_DiskCleanup_H

#include <stdint.h>
#include <vector>
#include <QString>
#include <QStringList>

class QObject;

namespace PokemonAutomation{

class Logger;

namespace AIPlaysAll{


//  How old a file must be before it goes.
constexpr int DISK_CLEANUP_DAYS = 14;


//  One kind of thing the program leaves: where it is and what was removed.
struct DiskCleanupKind{
    QString name;           //  "error pictures"
    QString folder;         //  "ErrorDumps/", relative to the base folder
    int files = 0;          //  removed
    int64_t bytes = 0;      //  removed
};
struct DiskCleanupResult{
    std::vector<DiskCleanupKind> kinds;
    int files = 0;
    int64_t bytes = 0;
    int failed = 0;         //  files that could not be removed (in use, read-only)

    //  "removed 312 files (1.2 GB) older than 14 days: 280 sight pictures (1.1 GB), ..."
    QString summary(int days = DISK_CLEANUP_DAYS) const;
};

//  Removes what the program left in `base` (a folder with a slash at the end)
//  that is older than `days` days at `now_msec`. Only the kinds listed in
//  the header; everything else stays.
DiskCleanupResult clean_old_files(const QString& base, int64_t now_msec, int days = DISK_CLEANUP_DAYS);


//  How much a folder of the program takes now.
struct DiskFolderSize{
    QString folder;         //  relative to the base folder, "" for the rest
    QString name;
    int files = 0;
    int64_t bytes = 0;
};
std::vector<DiskFolderSize> disk_folder_sizes(const QString& base);

//  "## Disk" for "Copy for Claude" and the test log zip: the free space, the
//  folders of this installation and the last clean-up.
QStringList disk_report_lines();

//  "1.2 GB", "340 MB", "12 KB".
QString disk_size_text(int64_t bytes);


//  The clean-up of this installation's folder: a few minutes after the start
//  and once a day after that, in the background. Not in the tests.
void start_disk_cleanup_at_start(QObject* owner);


//  The test (--ui-screenshots): in a folder of its own under `out`.
int check_disk_cleanup(const QString& out, Logger& logger);



}
}
#endif
