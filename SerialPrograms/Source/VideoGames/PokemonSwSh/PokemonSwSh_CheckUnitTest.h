/*  Check Unit Test
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A unit test that is one function.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_CheckUnitTest_H
#define PokemonAutomation_PokemonSwSh_CheckUnitTest_H

#include "Common/Cpp/TestRunners/UnitTest.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


class CheckUnitTest : public UnitTest{
public:
    using Check = UnitTestResult (*)(Logger& logger, CancellableScope& scope);

    CheckUnitTest(std::string name, Check check)
        : UnitTest(std::move(name))
        , m_check(check)
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        return m_check(logger, scope);
    }

private:
    Check m_check;
};


}
}
}
#endif
