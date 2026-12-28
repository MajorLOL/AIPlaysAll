/*  AIPlaysAll AI Plays: what the program does for the AI in Sword and Shield
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStoryScreens.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_RoutineHelp.h"
#include "ClaudePlays_SwordShield.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace SwordShield{

bool asks_nothing(const ImageViewRGB32& frame){
    return NintendoSwitch::PokemonSwSh::read_story_screen(frame).y_comm;
}

}   //  namespace SwordShield


namespace{

using namespace RoutineHelp;

class SwordShieldExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Pokemon Sword and Shield (the routines of its programs)";
    }
    virtual std::string instructions() const override{ return ""; }
    virtual std::vector<PlayTool> tools() const override{ return {}; }
    virtual std::string sees() override{ return ""; }
    virtual PlayResult run(const PlayCall&, PlayConsole&) override{
        return refused("There is no such tool.");
    }
};

}   //  namespace


std::unique_ptr<GameExpert> make_sword_shield_expert(){
    return std::make_unique<SwordShieldExpert>();
}


}
}
}
