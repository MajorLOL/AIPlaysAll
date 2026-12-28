/*  AIPlaysAll AI Plays: what the program does for the AI in Brilliant Diamond and Shining Pearl
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_RoutineHelp.h"
#include "ClaudePlays_BrilliantDiamond.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace BrilliantDiamond{

bool asks_nothing(const ImageViewRGB32& frame){
    (void)frame;
    return false;
}

}   //  namespace BrilliantDiamond


namespace{

using namespace RoutineHelp;

class BrilliantDiamondExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Pokemon Brilliant Diamond and Shining Pearl (the routines of its programs)";
    }
    virtual std::string instructions() const override{ return ""; }
    virtual std::vector<PlayTool> tools() const override{ return {}; }
    virtual std::string sees() override{ return ""; }
    virtual PlayResult run(const PlayCall&, PlayConsole&) override{
        return refused("There is no such tool.");
    }
};

}   //  namespace


std::unique_ptr<GameExpert> make_brilliant_diamond_expert(){
    return std::make_unique<BrilliantDiamondExpert>();
}


}
}
}
