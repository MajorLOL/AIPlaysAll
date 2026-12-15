/*  AIPlaysAll: go back to the build that ran before the last update
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  14 December 2026: a new build every few hours, and a tester whose new
 *  build does not work has no way back but to download an old zip by hand.
 *
 *  An update over this copy (AIPlaysAll_Updater.h) moves every file it
 *  replaces to a backup first. When the update went well, that backup is
 *  the whole build that ran before: it is kept in Updates/previous/files/
 *  (with its number in Updates/previous/build.txt), where the cleaning of
 *  Updates/ leaves it, until the next update replaces it. About about
 *  500 MB on Windows.
 *
 *  Going back is an update the other way: the OLD AIPlaysAll.exe in that
 *  folder is started with --apply-update, waits until this program has
 *  closed, puts its files over the new ones (the user's files stay, as in
 *  every update) and starts the program again. The build it went back from
 *  is then skipped at the start, so it is not offered again at once (a later
 *  one is). Files that the newer build added and the old one does not know
 *  stay; the old build does not read them.
 *
 *  Two ways to it:
 *    - About: "Go back to build 0.3.9.12" (pressed twice: the second press
 *      closes the program);
 *    - at the start: when the last two starts of this build ended before its
 *      window had been up for a minute (a crash at the start, or nothing
 *      came up and it was ended), a question before anything else: go back
 *      to the build before, or start anyway.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Rollback_H
#define PokemonAutomation_AIPlaysAll_Rollback_H

#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  "previous": the folder in Updates/ with the build before the last update.
extern const char* const PREVIOUS_BUILD_FOLDER;
//  Starts of one build that end before this are not "went well".
constexpr int START_WELL_AFTER_MS = 60 * 1000;
//  After this many such starts in a row, the start offers to go back.
constexpr int FAILED_STARTS_TO_OFFER = 2;


//  The updater (--apply-update, in the new build) after it put a build in
//  place: the files it replaced ("backup") become the build to go back to.
//  "running_from": the folder of the package it runs from. Returns a line for
//  the update's log.
QString keep_previous_build(const QString& data, const QString& backup, const QString& running_from);

struct PreviousBuild{
    bool available = false;
    QString build;      //  "0.3.9.12", or empty when not known
    QString files;      //  the folder with its AIPlaysAll.exe, with "/"
};
//  "data": the data folder of installation 1 (with "/").
PreviousBuild previous_build(const QString& data);
PreviousBuild previous_build();

//  Starts the old build to put itself back, and closes this program (all of
//  its installations). False, with a reason, when it could not be started.
bool go_back_to_previous_build(QString& error);


//  ---- Starts that did not go well (installation 1)

//  How many starts of "build" in a row ended before their window was up for
//  a minute (read from Updates/starts.json), counting this one as not yet
//  gone well.
int note_start(const QString& data, const QString& build);
//  This start went well (its window was up for a minute, or it was closed
//  normally): the count starts again.
void start_went_well();

//  Before the intro, in installation 1: when the last starts did not go well
//  and there is a build to go back to, asks whether to. True: going back, the
//  program ends now.
bool offer_rollback_at_start(const QString& build);


}
}
#endif
