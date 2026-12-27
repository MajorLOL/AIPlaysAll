/*  AIPlaysAll Arknights: which tags to recruit with
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A recruitment offers five tags, of which up to three are chosen. Whoever
 *  comes has all of the chosen tags (as far as the game keeps them), so some
 *  choices leave only operators of four stars and more. Who can come at all,
 *  and with which tags, is what the game itself says (its Recruit Rules and the
 *  operators' own pages, English version, December 2026):
 *
 *    - 6 stars come only with the tag Top Operator, at nine hours.
 *    - 5 stars are certain with the tag Senior Operator, at nine hours.
 *    - Nine hours leave out one and two stars. At most 3:50 lets one star in
 *      (the robots) and leaves out five.
 *
 *  An operator the game adds later is not in the list: a choice can then give
 *  a new one that has the same tags. The list is easy to add to.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsRecruit_H
#define PokemonAutomation_AIPlaysAll_ArknightsRecruit_H

#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{


//  The names of all the tags, as the English game writes them.
const std::vector<std::string>& recruit_tags();

//  The tag that a line of text is (a letter read wrong is no matter). Nothing: it is no tag.
std::optional<std::string> recruit_tag_of(const QString& text);

struct RecruitChoice{
    //  The tags to choose; empty: none of them helps.
    std::vector<std::string> tags;
    //  The fewest stars that whoever comes has (at nine hours).
    int stars = 3;
    //  Who can come, the ones with the most stars first.
    std::vector<std::string> operators;
};

//  The best choice of at most three of these tags for nine hours: the most stars that are certain, and among those
//  the choice with the highest share of operators above them, then the fewest tags.
RecruitChoice best_recruit_choice(const std::vector<std::string>& tags);

//  "Healing, Caster: at least 4 stars (Silence, ...)".
std::string recruit_choice_text(const RecruitChoice& choice);

//  How many operators the list has (for the test).
size_t recruit_operator_count();


}
}
}
#endif
