/*  Watt Trader Items
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: what the traders in the Wild Area sell for Watts, and how to know it by its name.
 */

#ifndef PokemonAutomation_PokemonSwSh_WattTraderItems_H
#define PokemonAutomation_PokemonSwSh_WattTraderItems_H

#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Language.h"
#include "CommonTools/Options/StringSelectOption.h"

namespace PokemonAutomation{
    class Logger;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  "wishing-piece", the balls as in PokeballNameReader, "hyper-potion" and "tr-00" to "tr-99".
std::shared_ptr<const StringSelectDatabase> WattTraderItems_Database();

//  The languages in which the names can be read.
const LanguageSet& watt_trader_languages();

//  The number of a Technical Record in a text such as "TR02 Flamethrower" ("DT02", "TP02", ...).
//  -1 if there is none, or if one of the digits is in doubt.
int parse_technical_record(Language language, const std::string& text);

//  Which item this is. "readings" are the texts that were read in the same place. Empty if none of
//  them is the name of an item, or if they say different things.
std::string parse_watt_trader_item(Logger& logger, Language language, const std::vector<std::string>& readings);


void add_tests_WattTraderItems(UnitTestDatabase& database);


}
}
}
#endif
