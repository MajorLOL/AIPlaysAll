/*  Pokemon Legends: Arceus - AutoStory, what to answer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_PokemonLA_AutoStoryAnswers_H
#define PokemonAutomation_PokemonLA_AutoStoryAnswers_H

#include <stddef.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{


struct StoryAnswers{
    //  Whom to side with: decides which dragon comes first.
    std::string companion = "Adaman";
    //  The professor asks at the camp: go back to the village, or go on here.
    bool to_village = false;
};

//  The place of the answer that brings the story on, from 0. "asked_before": how
//  many times this question came back after an answer.
size_t answer_for(
    const std::string& question, const std::vector<std::string>& answers,
    const StoryAnswers& how, size_t asked_before = 0
);


//  The report of the professor: "To next rank 0 pts". -1: it does not say.
int points_to_next_star(const std::string& report);


}
}
}
#endif
