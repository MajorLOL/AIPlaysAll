/*  BDSP AutoStory Resources
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <iterator>
#include "PokemonBDSP_AutoStoryResources.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

const std::string_view PATHS[] = {
    //  Actions/PokemonBDSP_AutoStoryEventsLake.cpp
    "PokemonBDSP/StarterBriefcase.png",
    //  Inference/PokemonBDSP_SelectionArrow.cpp and
    //  PokemonBDSP_NameListDetector.cpp
    "PokemonBDSP/SelectionArrow.png",
    //  Actions/PokemonBDSP_AutoStoryBattleMoves.cpp: the move names in
    //  every language.
    "PokemonSV/PokemonMovesOCR.json",
};

} // namespace


const std::vector<std::string_view>& autostory_resource_paths(){
    static const std::vector<std::string_view> LIST(std::begin(PATHS), std::end(PATHS));
    return LIST;
}


} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
