/*  AIPlaysAll Assistant: Place
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Where what the program asks of its AI goes: for the texts that say so. The
 *  service keeps it up to date with the settings; any thread can read it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_Place_H
#define PokemonAutomation_AIPlaysAll_Assistant_Place_H

#include <atomic>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


enum class AiPlace{
    ANTHROPIC,      //  Claude, at Anthropic (the default).
    OWN_NETWORK,    //  A model on this computer or another one of the network.
    ELSEWHERE,      //  A model at an address on the internet.
    NOT_FOR_VIEWERS,    //  One that may not be asked what viewers start (serves()).
};

inline std::atomic<AiPlace>& ai_place(){
    static std::atomic<AiPlace> place(AiPlace::ANTHROPIC);
    return place;
}



}
}
}
#endif
