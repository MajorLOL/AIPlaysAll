/*  PokemonSwSh Battles: the battles on a Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_BattleConsole_H
#define PokemonAutomation_PokemonSwSh_BattleConsole_H

#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "PokemonSwSh_BattleRunner.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


class BattleConsole : public BattleDriver{
public:
    BattleConsole(ConsoleHandle& console, ProControllerContext& context);

    //  Throws OperationFailedException when the HOME menu shows: every button
    //  would go to the console then.
    virtual BattleView look() override;
    virtual BattleMoves read_moves() override;
    virtual std::optional<uint32_t> read_money() override;

    virtual void press(Button button, Milliseconds release) override;
    virtual void dpad(DpadPosition direction, Milliseconds release) override;
    virtual void step_to_desk() override;
    virtual void wait(Milliseconds duration) override;
    virtual WallClock now() override;
    virtual Milliseconds fitted(Milliseconds timeout) override;
    virtual void log(std::string_view line) override;

private:
    VideoSnapshot read_frame();

private:
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    HomeMenuDetector m_home;
    //  What look() saw last: read_moves() and read_money() read the same picture.
    VideoSnapshot m_frame;
};


//  Plays until the listener says stop. Throws, with a picture of the screen, when
//  it cannot go on.
void run_battles(
    ConsoleHandle& console, ProControllerContext& context,
    const BattlePlan& plan, BattleListener& listener
);



}
}
}
#endif
