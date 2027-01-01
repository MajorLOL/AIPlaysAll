/*  AIPlaysAll: the Game Boy that a story is played on
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The console of AI Plays (ClaudePlays_AnyGame.h), with what a story needs
 *  besides: the reset button and a clock that counts the frames of the game. It
 *  is the built-in mGBA (GameBoyStory_Program.cpp), or a model of the game that
 *  the tests play on (SerialPrograms/Tools/GBStoryGen/Model/).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_GameBoyStory_Console_H
#define PokemonAutomation_AIPlaysAll_GameBoyStory_Console_H

#include <stdint.h>
#include "AIPlaysAll/ClaudePlays/ClaudePlays_AnyGame.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Expert.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace GameBoyStory{


class StoryConsole : public ClaudePlays::PlayConsole{
public:
    //  Off and on again: the title screen comes. What the game itself saved on
    //  the cartridge stays.
    virtual void reset() = 0;
    //  The frames that the game ran since the start (59.7 in a second of the
    //  console). reset() does not set it back.
    virtual uint64_t frames() const = 0;
};


}
}
}
#endif
