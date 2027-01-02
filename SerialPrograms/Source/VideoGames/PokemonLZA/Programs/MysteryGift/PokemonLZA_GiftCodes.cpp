/*  PokemonLZA - Gift codes
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <string_view>
#include "PokemonLZA_GiftCodeTyping.h"
#include "PokemonLZA_GiftCodes.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono;

const GiftCode& code_for_xerneas(){
    static const GiftCode CODE{"CELEBRATE30TH", "a shiny Xerneas", 2027y / January / 7};
    return CODE;
}
const GiftCode& code_for_yveltal(){
    static const GiftCode CODE{"ENJ0YH0L1DAYS", "a shiny Yveltal", 2027y / February / 4};
    return CODE;
}
const GiftCode& code_for_items(){
    static const GiftCode CODE{"PREPAR1NG", "5 Max Revive, 10 Full Restore and 10 Ultra Ball", 2027y / March / 31};
    return CODE;
}

bool gift_code_is_over(const GiftCode& code, sys_seconds now){
    return now >= sys_days(code.last_day) + days(3);
}

std::string tell_day(year_month_day day){
    static constexpr std::array<std::string_view, 12> MONTHS{
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December",
    };
    return std::format("{} {} {}", (unsigned)day.day(), MONTHS[((unsigned)day.month() - 1) % MONTHS.size()], (int)day.year());
}

std::vector<std::string> split_gift_codes(const std::string& written){
    //  The commas of a Japanese and a Chinese keyboard.
    std::string text = written;
    for (const std::string comma : {"\xEF\xBC\x8C", "\xE3\x80\x81"}){
        for (size_t at = text.find(comma); at != std::string::npos; at = text.find(comma, at)){
            text.replace(at, comma.size(), ",");
        }
    }
    std::vector<std::string> codes;
    for (size_t start = 0; start <= text.size();){
        const size_t end = std::min(text.find_first_of(",;\r\n", start), text.size());
        std::string code = normalize_gift_code(text.substr(start, end - start));
        if (!code.empty() && std::find(codes.begin(), codes.end(), code) == codes.end()){
            codes.emplace_back(std::move(code));
        }
        start = end + 1;
    }
    return codes;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
