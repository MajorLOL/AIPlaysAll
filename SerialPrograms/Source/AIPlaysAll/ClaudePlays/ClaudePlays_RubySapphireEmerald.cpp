/*  AIPlaysAll AI Plays: what the program does for the AI in Ruby, Sapphire and Emerald
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_RoutineHelp.h"
#include "ClaudePlays_RubySapphireEmerald.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace RubySapphireEmerald{

bool asks_nothing(const ImageViewRGB32& frame){
    (void)frame;
    return false;
}
std::vector<std::string> sees(const ImageViewRGB32& frame){
    (void)frame;
    return {};
}
bool shows_main_menu(const ImageViewRGB32& frame){
    (void)frame;
    return false;
}

}   //  namespace RubySapphireEmerald


namespace{

using namespace RoutineHelp;

class RubySapphireEmeraldExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Pokemon Ruby, Sapphire and Emerald (the routines of its programs)";
    }
    virtual std::string instructions() const override{ return ""; }
    virtual std::vector<PlayTool> tools() const override{ return {}; }
    virtual std::string sees() override{ return ""; }
    virtual PlayResult run(const PlayCall&, PlayConsole&) override{
        return refused("There is no such tool.");
    }
};

}   //  namespace


std::unique_ptr<GameExpert> make_ruby_sapphire_emerald_expert(){
    return std::make_unique<RubySapphireEmeraldExpert>();
}


}
}
}
