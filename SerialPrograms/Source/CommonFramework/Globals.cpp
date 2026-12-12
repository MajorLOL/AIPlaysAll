/*  Globals
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Globals.h"

namespace PokemonAutomation{


//
//  ATTENTION!!!
//
//  If you are building from source, do not change any of these version numbers
//  or tags. When filing reports or asking for support, we (the developers) need
//  to know exactly what you are running. Changing these values can lead to
//  misleading version information.
//

#ifndef PA_IS_BETA
#define PA_IS_BETA true
#endif

#ifndef PA_VERSION_MAJOR
#define PA_VERSION_MAJOR 0
#endif

#ifndef PA_VERSION_MINOR
#define PA_VERSION_MINOR 72
#endif

#ifndef PA_VERSION_PATCH
#define PA_VERSION_PATCH 2
#endif

const bool IS_BETA_VERSION = PA_IS_BETA;
const int PROGRAM_VERSION_MAJOR = PA_VERSION_MAJOR;
const int PROGRAM_VERSION_MINOR = PA_VERSION_MINOR;
const int PROGRAM_VERSION_PATCH = PA_VERSION_PATCH;

const std::string PROGRAM_VERSION_BASE =
    "v" + std::to_string(PROGRAM_VERSION_MAJOR) +
    "." + std::to_string(PROGRAM_VERSION_MINOR) +
    "." + std::to_string(PROGRAM_VERSION_PATCH);

#ifdef PA_OFFICIAL
const std::string PROGRAM_VERSION = IS_BETA_VERSION
    ? PROGRAM_VERSION_BASE + "-beta"
    : PROGRAM_VERSION_BASE;
#else
//  AIPlaysAll: without Pokemon Automation's "-user" (their mark for a build
//  that is not theirs): the version only names the upstream version this
//  fork is built on ("Build 0.3.0.1, on Pokemon Automation v0.72.1").
//  AIPlaysAll's own version is its build (VERSION.txt, MILESTONES.md).
const std::string PROGRAM_VERSION = PROGRAM_VERSION_BASE;
#endif



//  AIPlaysAll is a fork of Pokemon Automation's SerialPrograms. The version
//  numbers above stay those of Pokemon Automation: they say which of its
//  versions this fork is built on. The fork's own number is its build:
//  "<version>.0.N", the version from the file VERSION.txt at the top of the
//  repository (raised by hand at each milestone of MILESTONES.md), N the
//  count of builds of that version.

//  The number of the build, written by the workflow that makes the builds
//  (.github/workflows/aiplaysall-windows.yml). "local" for a build made
//  by hand.
#if __has_include("AIPlaysAll/AIPlaysAll_Build.h")
#include "AIPlaysAll/AIPlaysAll_Build.h"
#endif
#ifndef AIPLAYSALL_BUILD
#define AIPLAYSALL_BUILD "local"
#endif
const std::string PROGRAM_BUILD = AIPLAYSALL_BUILD;
//  The commit the build was made from (40 hex digits, written by the same
//  workflow), "" for a build made by hand. The agent of the Raspberry Pi
//  updates itself to exactly this commit (AIPlaysAll_Mobile.cpp). (The SD
//  card of a phone's Pi, which downloaded it too, is gone since 12 Dec 2026.)
#ifndef AIPLAYSALL_COMMIT
#define AIPLAYSALL_COMMIT ""
#endif
extern const std::string PROGRAM_COMMIT;
const std::string PROGRAM_COMMIT = AIPLAYSALL_COMMIT;

//  Before build 98: "PocketPilot Studio" (and "PocketPilot" before build 12).
const std::string PROGRAM_NAME = "AIPlaysAll";
const std::string UPSTREAM_PROGRAM_NAME = "Pok\u00e9mon Automation";

//  Where this fork lives: its source, its builds and its questions.
const std::string PROJECT_HOME_URL = "https://github.com/MajorLOL/AIPlaysAll/tree/main";
const std::string PROJECT_HOME_TEXT = "github.com/MajorLOL/AIPlaysAll";

//  The documentation of the programs is Pokemon Automation's.
const std::string ONLINE_DOC_URL_BASE = "https://pokemonautomation.github.io/";
const std::string PROJECT_SOURCE_URL = "https://github.com/PokemonAutomation/Arduino-Source/";
const std::string RESOURCES_URL_BASE = "https://github.com/PokemonAutomation/Packages/";



//  This the URL that we display. We don't actually use this for linking.
const std::string GITHUB_LINK_TEXT = "pokemonautomation.github.io";

//  This is the URL that we actually link to.
const std::string GITHUB_LINK_URL = "https://pokemonautomation.github.io";



//  AIPlaysAll: all four point to AIPlaysAll's own Discord server.
//  URL to display. (the vanity link)
//  We don't actually use this URL for linking since the vanity link will go
//  away if we lose too many nitro boosts.
const std::string DISCORD_LINK_TEXT = "discord.gg/Nph2NBR4cr";

//  URL to use inside the program.
const std::string DISCORD_LINK_URL_PROGRAM = "https://discord.gg/Nph2NBR4cr";

//  URL to use in the Discord notifications/embeds.
const std::string DISCORD_LINK_URL_EMBED = "https://discord.gg/Nph2NBR4cr";

//  URL to use in the DiscordSocialSDK integration.
const std::string DISCORD_LINK_URL_SDK = "https://discord.gg/Nph2NBR4cr";



#if 0
#elif __INTEL_LLVM_COMPILER
const std::string COMPILER_VERSION = "ICX " + std::to_string(__VERSION__);
#elif __INTEL_COMPILER
const std::string COMPILER_VERSION = "ICC " + std::to_string(__INTEL_COMPILER) + "." + std::to_string(__INTEL_COMPILER_UPDATE);
#elif _MSC_VER
const std::string COMPILER_VERSION = "MSVC " + std::to_string(_MSC_FULL_VER);
#elif __clang__
const std::string COMPILER_VERSION = "Clang " + std::string(__clang_version__);
#elif __GNUC__
const std::string COMPILER_VERSION = "GCC " + std::to_string(__GNUC__) + "." + std::to_string(__GNUC_MINOR__);
#else
const std::string COMPILER_VERSION = "Unknown Compiler";
#endif



const size_t LOG_HISTORY_LINES = 10000;


}

