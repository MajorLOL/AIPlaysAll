/*  AIPlaysAll Pokemon Showdown: what the tests share
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Showdown_Tests_H
#define PokemonAutomation_AIPlaysAll_Showdown_Tests_H

#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace Showdown{


//  Everything that a test finds wrong, not only the first.
class Failures{
public:
    void check(bool fine, const std::string& what){
        if (!fine){
            m_text += what + "\n";
        }
    }
    void same(const std::string& got, const std::string& want, const std::string& what){
        if (got != want){
            m_text += what + ": \"" + got + "\" and not \"" + want + "\"\n";
        }
    }
    UnitTestResult result() const{
        return m_text.empty() ? UnitTestResult(true) : UnitTestResult(m_text);
    }

private:
    std::string m_text;
};

//  Those of the player (Showdown_PlayerTests.cpp).
void add_player_tests(UnitTestDatabase& database);



}
}
}
#endif
