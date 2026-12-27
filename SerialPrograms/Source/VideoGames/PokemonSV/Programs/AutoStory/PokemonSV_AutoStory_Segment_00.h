/*  Autostory
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSV_AutoStory_Segment_00_H
#define PokemonAutomation_PokemonSV_AutoStory_Segment_00_H

#include "PokemonSV_AutoStoryTools.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

class AutoStory_Segment_00 : public AutoStory_Segment{
public:
    virtual std::string name() const override;
    virtual std::string start_text() const override;
    virtual std::string end_text() const override;
    virtual void run_segment(
        SingleSwitchProgramEnvironment& env, 
        ProControllerContext& context,
        AutoStoryOptions options,
        AutoStoryStats& stats
    ) const override;
};

class AutoStory_Checkpoint_00 : public AutoStory_Checkpoint{
public:
    virtual std::string name() const override;
    virtual std::string start_text() const override;
    virtual std::string end_text() const override;
    virtual void run_checkpoint(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryOptions options, AutoStoryStats& stats) const override;
};


// start: after selecting character name, style and the cutscene has started
// end: stood up from chair. Walked to left side of room.
void checkpoint_00(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

// AIPlaysAll: the same, from any of the screens before the cutscene: the title, the choice of the language,
// the look or the name, "Ready!", the enrollment form.
// It saves at the end. Until then there is no save to go back to, so when something fails it opens the game again
// and makes the choices again.
void checkpoint_00_new_game(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const AutoStoryOptions& options, AutoStoryStats& stats
);


}
}
}
#endif
