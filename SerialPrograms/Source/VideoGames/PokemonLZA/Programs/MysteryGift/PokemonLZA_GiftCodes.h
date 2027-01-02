/*  PokemonLZA - Gift codes
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The codes for Mystery Gift that are out, and those that somebody wrote down.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_GiftCodes_H
#define PokemonAutomation_PokemonLZA_GiftCodes_H

#include <chrono>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


struct GiftCode{
    std::string code;
    //  What it gives, for people.
    std::string gift;
    //  Nobody gives the hour, or its time zone.
    std::chrono::year_month_day last_day;
};

const GiftCode& code_for_xerneas();
const GiftCode& code_for_yveltal();
const GiftCode& code_for_items();

//  Whether its last day is over everywhere in the world, with a day to spare.
bool gift_code_is_over(const GiftCode& code, std::chrono::sys_seconds now);

//  "7 January 2027"
std::string tell_day(std::chrono::year_month_day day);

//  The codes of a text, as normalize_gift_code() gives them: with a comma, a
//  semicolon or a new line between them, each once.
std::vector<std::string> split_gift_codes(const std::string& text);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
