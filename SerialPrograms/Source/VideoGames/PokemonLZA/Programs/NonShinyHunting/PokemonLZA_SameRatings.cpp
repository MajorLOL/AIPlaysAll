/*  PokemonLZA - Same Ratings
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <array>
#include "PokemonLZA_SameRatings.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace Pokemon;

namespace{

std::array<IvJudgeValue, 6> all_ratings(const IvJudgeReader::Results& ratings){
    return {ratings.hp, ratings.attack, ratings.defense, ratings.spatk, ratings.spdef, ratings.speed};
}

bool is_unread(IvJudgeValue value){
    return value == IvJudgeValue::UnableToDetect;
}

}  // namespace


bool nothing_was_read(const IvJudgeReader::Results& ratings){
    const std::array<IvJudgeValue, 6> values = all_ratings(ratings);
    return std::all_of(values.begin(), values.end(), is_unread);
}


bool SameRatings::add(const IvJudgeReader::Results& ratings){
    const std::array<IvJudgeValue, 6> values = all_ratings(ratings);
    if (std::any_of(values.begin(), values.end(), is_unread)){
        m_in_a_row = 0;
        return false;
    }
    std::string now = ratings.to_string();
    m_in_a_row = m_in_a_row > 0 && now == m_last ? m_in_a_row + 1 : 1;
    m_last = std::move(now);
    return m_in_a_row >= 4;
}



}
}
}
