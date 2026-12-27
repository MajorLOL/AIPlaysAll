/*  AIPlaysAll Packages
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Pokemon Automation's files (its repository "Packages": the pictures and
 *  models its programs read the games with, the OCR models, the firmware of
 *  the boards) are not in AIPlaysAll's package. That repository has no license
 *  that lets others pass them on, so the program fetches them itself from
 *  Pokemon Automation's GitHub, the way Pokemon Automation's own program
 *  fetches its downloadable resources.
 *
 *  The package has Resources/PackagesManifest.json, made by the build: the
 *  commit of Packages the build used, and for each file its path (from the
 *  folder of the program: "Resources/...", "Firmware/..."), size and SHA-256.
 *
 *  At the start (start_packages_download()) every file that is missing or has
 *  another size is downloaded in the background from
 *  raw.githubusercontent.com/PokemonAutomation/Packages/<commit>/<path>, a few
 *  at a time, smallest first, into <path>.part, checked against its SHA-256
 *  and only then put in place. Nothing is shown for it: the intro and the
 *  setup go on, and the output log says how far it is. Only where the files
 *  are needed (the options of a program in the setup, the main window) does
 *  wait_for_packages() hold the program, with a small window that shows how
 *  far it is, if the download is not done by then. After an update only what
 *  changed is fetched again. Two installations of the same folder do not
 *  download at the same time (a lock file).
 *
 *  GitHub is too busy now and then, and refuses files. Such a file is tried
 *  again after the others, as often as it takes; only when nothing at all came
 *  in for a minute does the download give up (and wait_for_packages() asks).
 *
 *  A file marked "OnDemand" (the 85 MB model that reads Japanese and Chinese)
 *  is not fetched at the start but the first time a program needs it
 *  (fetch_package_file_now()).
 *
 *  Without the manifest (a build from source, with Pokemon Automation's
 *  folder whole) nothing happens.
 *
 *  The test of the build (--packages-test [report.txt]): fetches every file
 *  of the manifest, also the ones on demand, without a window, and checks
 *  each. Exit code 0 when all are there and right.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Packages_H
#define PokemonAutomation_AIPlaysAll_Packages_H

#include <stdint.h>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

class QApplication;

namespace PokemonAutomation{
    class Logger;
namespace AIPlaysAll{


extern const char* const PACKAGES_TEST_OPTION;          //  --packages-test
extern const char* const PACKAGES_MANIFEST_FILE;        //  PackagesManifest.json


struct PackageFile{
    std::string path;           //  from the folder of the program, with "/"
    uint64_t size = 0;
    std::string sha256;         //  lower case hex
    bool on_demand = false;
};

struct PackagesManifest{
    bool valid = false;
    std::string commit;
    std::vector<PackageFile> files;
};

//  The folder the paths of the manifest start from: the one that holds Resources/.
std::string packages_base_folder();

//  Reads <base>/Resources/PackagesManifest.json. valid is false when there is
//  none or it cannot be read.
PackagesManifest read_packages_manifest(const std::string& base_folder);

//  The address of a file of the manifest at Pokemon Automation.
std::string package_file_url(const std::string& commit, const std::string& path);

//  The files that are missing or have another size, smallest first. Files on
//  demand only when include_on_demand.
std::vector<PackageFile> missing_package_files(
    const PackagesManifest& manifest, const std::string& base_folder, bool include_on_demand
);

//  At the start of the program: starts fetching what is missing, in the
//  background. Returns at once. Does nothing without a manifest or when
//  nothing is missing.
void start_packages_download(Logger& logger);

//  Where the files are needed: returns at once when the download is done (or
//  never started). Else shows a small window until it is, and when files
//  could not be fetched, asks: try again, go on without them, or (only when
//  offer_close) close the program. Returns false when the user chose to
//  close. Main thread only.
bool wait_for_packages(bool offer_close);

//  When the program ends: stops a download that still runs.
void stop_packages_download();

//  Fetches one file of the manifest now (from the thread of a program).
//  Returns "" when the file is there, else what went wrong. Without a
//  manifest, or a file that is not in it: an explanation.
std::string fetch_package_file_now(const std::string& path);

//  True if the file is in the manifest (and so can be fetched).
bool package_file_listed(const std::string& path);

int run_packages_test(QApplication& application, int argc, char** argv);

void add_tests_Packages(UnitTestDatabase& database);


}
}
#endif
