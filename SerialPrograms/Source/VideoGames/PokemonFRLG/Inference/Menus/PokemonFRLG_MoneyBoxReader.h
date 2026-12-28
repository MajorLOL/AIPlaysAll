/*  Money Box Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Reads the money box a Mart's BUY menu shows on the top left: "MONEY",
 *  and below it the amount with the POKEDOLLAR sign, right-aligned
 *  (pokefirered money.c PrintMoneyAmountInMoneyBox). The sign stands before
 *  the amount in the English and Italian games, and behind it in the
 *  Spanish, French and German ones.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_MoneyBoxReader_H
#define PokemonAutomation_PokemonFRLG_MoneyBoxReader_H

#include <cstddef>
#include <optional>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  The money the box on `screen` (the whole frame) shows; nothing if it
//  can't be read. It finds the POKEDOLLAR sign first (before or behind the
//  amount), which tells how many digits the amount has, and reads only the
//  digits: a number with another count of digits is not taken.
std::optional<size_t> read_money_box(Logger& logger, const ImageViewRGB32& screen);

//  Registers the money box reader's unit tests.
void add_tests_MoneyBoxReader(UnitTestDatabase& database);


} // namespace PokemonFRLG
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
