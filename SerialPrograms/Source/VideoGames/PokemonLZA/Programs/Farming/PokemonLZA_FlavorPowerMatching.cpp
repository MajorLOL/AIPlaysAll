/*  Flavor Power Matching
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "PokemonLZA_FlavorPowerMatching.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

// Split flavor power notation into its individual tokens
std::vector<std::string> get_flavor_power_tokens(const std::string& power_string){
    std::vector<std::string> tokens;
    size_t start = 0;
    size_t end = power_string.find('-');
    while (end != std::string::npos){
        tokens.push_back(power_string.substr(start, end - start));
        start = end + 1;
        end = power_string.find('-', start);
    }
    tokens.push_back(power_string.substr(start));
    return tokens;
}

bool contains(const std::vector<std::string>& tokens, const std::string& token){
    return std::find(tokens.begin(), tokens.end(), token) != tokens.end();
}

bool is_type(const std::string& token){
    static const std::vector<std::string> TYPES{
        "normal", "fire", "water", "electric", "grass", "ice",
        "fighting", "poison", "ground", "flying", "psychic", "bug",
        "rock", "ghost", "dragon", "dark", "steel", "fairy",
    };
    return contains(TYPES, token);
}

} // namespace


// Check if all flavor tokens are in the donut flavor tokens
// Apply some extra logic for "any" token and the special level tokens
bool flavor_power_matches(const std::string& wanted, const std::string& donut_power, AllTypesRule all_types){
    const std::vector<std::string> superset = get_flavor_power_tokens(donut_power);
    for (const std::string& token : get_flavor_power_tokens(wanted)){
        if (token == "any"){
            continue;
        }
        if (token == "12"){
            if (!contains(superset, "1") && !contains(superset, "2")){
                return false;
            }
            continue;
        }
        if (token == "23"){
            if (!contains(superset, "2") && !contains(superset, "3")){
                return false;
            }
            continue;
        }
        if (contains(superset, token)){
            continue;
        }
        if (all_types == AllTypesRule::COUNTS_AS_EACH_TYPE && is_type(token) && contains(superset, "all")){
            continue;
        }
        return false;
    }
    return true;
}

bool donut_has_powers(const std::vector<std::string>& donut_powers, const std::vector<std::string>& wanted_powers){
    return std::all_of(wanted_powers.begin(), wanted_powers.end(), [&](const std::string& wanted){
        return std::any_of(donut_powers.begin(), donut_powers.end(), [&](const std::string& donut_power){
            return flavor_power_matches(wanted, donut_power, AllTypesRule::COUNTS_AS_EACH_TYPE);
        });
    });
}

std::string find_unwanted_power(const std::vector<std::string>& donut_powers, const std::vector<std::string>& unwanted_powers){
    for (const std::string& donut_power : donut_powers){
        for (const std::string& unwanted : unwanted_powers){
            if (flavor_power_matches(unwanted, donut_power, AllTypesRule::ONLY_ITSELF)){
                return donut_power;
            }
        }
    }
    return "";
}



}
}
}
