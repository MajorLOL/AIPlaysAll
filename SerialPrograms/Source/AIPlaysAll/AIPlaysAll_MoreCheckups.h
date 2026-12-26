/*  AIPlaysAll More Checkups
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Checks of the self-test (AIPlaysAll_Checkup.h) for the parts that came
 *  after it: mGBA, the emulator as a console (its Lua bridge on
 *  127.0.0.1:47801), and the strict test of the reaction time of Claude
 *  Plays (its last result on each console).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_MoreCheckups_H
#define PokemonAutomation_AIPlaysAll_MoreCheckups_H

#include <string>
#include "AIPlaysAll_Checkup.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
}

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Adds these checks with add_checkup(). Only the first call does it; call
//  it before the self-test runs (Main.cpp, at the start).
void add_more_checkups();

//  What the mGBA check makes of what it found, apart from the connecting so
//  that it can be tested on its own. "error" is empty when the bridge said
//  HELLO; then "game" and "bridge" are what it said.
enum class MgbaFound{
    OFF,            //  Not in the lists of this build (PA_MGBA_LINK=0).
    NOT_RUNNING,    //  Nothing listens: mGBA is closed, or bridge.lua is not loaded.
    BUSY,           //  The bridge has a client already: a program is connected.
    ANSWERED,       //  It said HELLO.
    WRONG,          //  Something else answered.
};
MgbaFound mgba_found(bool listed, const std::string& error);
CheckResult mgba_check_result(MgbaFound found, const std::string& game, const std::string& bridge, const std::string& error);

//  What the reaction-time check makes of ClaudePlays-Steadiness.json (its
//  object: console and kind of controller ("switch wired") -> {passed,
//  presses, missed, median_ms, p99_ms, date, from}). Entries that count from
//  the end of the press are left out (reaction_from_press()).
CheckResult steadiness_check_result(const QJsonObject& saved);

//  The tests of the above: the number that failed, what failed in "report".
int more_checkup_tests(std::string& report);
void add_tests_MoreCheckups(UnitTestDatabase& database);


}
}
#endif
