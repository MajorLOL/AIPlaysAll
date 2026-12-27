/*  RNG Messages
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What the RNG programs say when they stop without a shiny.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_RngMessages_H
#define PokemonAutomation_PokemonFRLG_RngMessages_H

#include <cstdint>
#include <string>
#include <vector>
#include "CommonFramework/Language.h"
#include "Pokemon/Pokemon_AdvRng.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  For a game in a language that has no seed list of its own, so that the English one is used (seeds_json_path()).
//  Nobody measured whether such a game has the same seeds: Pokemon Automation's manual says that only the Japanese game has
//  other ones, some players think otherwise. Empty for the languages that have a list.
std::string english_seed_list_message(Language language);

//  The target was hit and was not shiny. The programs do not know the TID and SID that the
//  user searched the target with, so they cannot tell whether that was the plan.
std::string nonshiny_hit_message();

//  Wild RNG: the target frame was hit, but the caught Pokemon only fits other RNG methods than the
//  one of the target, so its IVs are not the ones that were wanted.
std::string other_method_message(Pokemon::AdvRngMethod wanted, const std::vector<Pokemon::AdvRngMethod>& found);

//  The names that the RNG search tools give the methods of an egg.
std::string egg_method_name(Pokemon::AdvRngMethod method);
//  Egg RNG: the same as other_method_message() for the pickup frame.
std::string other_egg_method_message(Pokemon::AdvRngMethod wanted, const std::vector<Pokemon::AdvRngMethod>& found);

//  "Find the target myself" has ruled out every possible SID.
std::string no_sid_left_message(uint16_t tid);

//  Roaming Legendary RNG: the one that was caught is not the target, but another one that can roam.
//  Takes the slugs, and gives an empty text for anything else (also when the name was not read).
std::string other_roamer_message(const std::string& target, const std::string& caught);

//  Egg RNG: every IV of both parents is still 31, what the table starts with.
bool parent_ivs_not_set(const Pokemon::AdvIVs& parent_a, const Pokemon::AdvIVs& parent_b);
//  Egg RNG: the wild Pokemon matched, but the eggs did not.
std::string no_egg_matches_message(bool pickup_frame, bool parents_not_set);


}
}
}
#endif
