/*  Pokemon LGPE AutoStory: the steps on a Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  With one right Joy-Con, held upright: Let's Go takes no Pro Controller.
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_AutoStoryConsoleBackend_H
#define PokemonAutomation_PokemonLGPE_AutoStoryConsoleBackend_H

#include "CommonFramework/Language.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Controllers/Joycon/NintendoSwitch_Joycon.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "PokemonLGPE_AutoStoryBackend.h"

namespace PokemonAutomation{
    class ProgramEnvironment;
namespace NintendoSwitch{
namespace PokemonLGPE{


class LgpeConsoleBackend : public LgpeStoryBackend{
public:
    LgpeConsoleBackend(ConsoleHandle& console, JoyconContext& context, Language language);

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override;
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace pace) override;
    virtual void wait(Milliseconds duration) override;
    virtual ScreenObservation observe() override;

    //  Throws OperationFailedException when the HOME menu shows: every button
    //  would go to the console then.
    virtual StoryLook look() override;
    virtual void steer(double degrees, double tilt) override;
    virtual void let_go() override;

    virtual bool wild_is_one_of(const std::vector<std::string>& slugs) override;
    virtual StoryResult type_name(const std::string& name) override;
    virtual void swing(size_t way) override;

    virtual void log(std::string_view line) override;
    virtual void log_detail(std::string_view line) override;
    virtual CancellableScope& scope() override;

private:
    //  The next picture that is newer than this.
    VideoSnapshot read_frame(WallClock newer_than);
    VideoSnapshot read_frame();
    void check_home(VideoSnapshot frame);

private:
    ConsoleHandle& m_console;
    JoyconContext& m_context;
    const Language m_language;
    HomeMenuDetector m_home;
    WallClock m_home_checked = WallClock::min();
    WallClock m_last_frame = WallClock::min();

    //  What steer() holds.
    bool m_steering = false;
    double m_degrees = 0;
    double m_tilt = 0;
    WallClock m_steered = WallClock::min();
};


//  What is wrong with a name for the keyboard of the console. "": nothing.
std::string why_no_story_name(const std::string& name);

//  Whether the HOME menu shows. Wakes a dimmed screen with one B.
bool story_on_switch_home(ConsoleHandle& console, JoyconContext& context);

//  From HOME, the game on the first tile, up to its first screen. A game that
//  runs is closed.
StoryResult start_story_game(ConsoleHandle& console, JoyconContext& context);

//  Closes the game and loads its save, up to the player who can walk.
StoryResult load_story_save(ProgramEnvironment& env, ConsoleHandle& console, JoyconContext& context);



}
}
}
#endif
