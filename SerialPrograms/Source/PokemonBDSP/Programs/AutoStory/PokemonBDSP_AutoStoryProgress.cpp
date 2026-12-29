/*  BDSP AutoStory - Progress
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iterator>
#include "PokemonBDSP_AutoStoryProgress.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

//  The checkpoints that win the badges, in the order of bdsp_story_badges().
const char* const GYM_CHECKPOINTS[] = {"01.04"};

}


const std::vector<std::string>& bdsp_story_badges(){
    static const std::vector<std::string> badges{
        "Coal", "Forest", "Cobble", "Fen", "Relic", "Mine", "Icicle", "Beacon"
    };
    return badges;
}
size_t bdsp_badges_before(const std::string& checkpoint_id){
    return (size_t)std::count_if(std::begin(GYM_CHECKPOINTS), std::end(GYM_CHECKPOINTS), [&](const char* gym){
        return gym < checkpoint_id;
    });
}
std::string bdsp_badge_of(const std::string& checkpoint_id){
    return std::find(std::begin(GYM_CHECKPOINTS), std::end(GYM_CHECKPOINTS), checkpoint_id) == std::end(GYM_CHECKPOINTS)
        ? std::string()
        : bdsp_story_badges()[bdsp_badges_before(checkpoint_id)];
}

int bdsp_chapter_of(const std::string& checkpoint_id){
    return std::atoi(checkpoint_id.c_str());
}

std::string bdsp_step_for_viewers(std::string name){
    std::replace(name.begin(), name.end(), '_', ' ');
    if (!name.empty()){
        name[0] = (char)std::toupper((unsigned char)name[0]);
    }
    return name;
}



}
}
}
