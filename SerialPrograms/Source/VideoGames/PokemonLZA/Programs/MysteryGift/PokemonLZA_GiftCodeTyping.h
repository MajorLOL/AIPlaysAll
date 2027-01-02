/*  PokemonLZA - Type a gift code
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  On the keyboard that Mystery Gift opens for it. Where the cursor and the field
 *  can be read, every press is checked; where not, it starts on the "1", as the
 *  keyboard opens, and counts on from there.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_GiftCodeTyping_H
#define PokemonAutomation_PokemonLZA_GiftCodeTyping_H

#include <optional>
#include <string>
#include "PokemonLZA_GiftClaim.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  The code as it is typed: in capitals, without spaces and hyphens. The keyboard
//  has no I and no O, so those are the digits 1 and 0.
std::string normalize_gift_code(const std::string& code);

//  Why it cannot be a code, for people. Nothing when it can.
std::optional<std::string> gift_code_problem(const std::string& normalized);

//  Types a normalized code, and leaves the keyboard open. Returns what went wrong,
//  or nothing.
std::optional<std::string> type_gift_code(const GiftConsole& console, const std::string& normalized);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
