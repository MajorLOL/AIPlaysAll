/*  AIPlaysAll Wild Hunt
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What every hunt for wild shinies does with a Pokemon that it meets, once
 *  handle_encounter() said whether it is a shiny:
 *
 *    - count its species, and what mGBA's memory says of it
 *      (AIPlaysAll_SpeciesTally.h);
 *    - the pace and the odds (AIPlaysAll_HuntPace.h);
 *    - for a shiny the message with the picture, and a clip;
 *    - decide whether the hunt stops for it. A shiny that the player does not
 *      want is passed by only when its name was read the same three times, from
 *      the battle menu, where nothing moves any more.
 *
 *  What a game's battle looks like is in PokemonFRLG_WildHunt.h and
 *  PokemonRSE_WildHunt.h.
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_WildHunt_H
#define PokemonAutomation_AIPlaysAll_WildHunt_H

#include <functional>
#include <string>
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_HuntPace.h"
#include "AIPlaysAll_SpeciesTally.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


class WildHunt{
public:
    virtual ~WildHunt() = default;
    //  "program" is the name in the file of a clip: "ShinyHunt-Repel".
    //  Throws a UserSetupError for a choice of species that cannot work.
    WildHunt(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context,
        std::string program,
        SpeciesTallyOption& tally, HuntPaceOption& pace,
        EventNotificationOption& notification_status,
        EventNotificationOption& notification_shiny
    );

    //  A Pokemon was met, and the counters of the program are up to date.
    //  True: the hunt is over, the shiny is on the screen. False: run from it.
    //  "before_clip": what the program does between the message and the clip.
    bool met(bool shiny, const std::function<void()>& before_clip = nullptr);

    //  A battle on the way that was run from before its name could be read (the
    //  AutoStory's walks do that). It counts for the pace, not for a species.
    void passed();

    //  The last one.
    const SpeciesSeen& seen() const{ return m_seen; }

protected:
    //  Presses B until the battle menu is there. False: it did not come.
    virtual bool go_to_battle_menu() = 0;
    //  Until the box with the name is there.
    virtual void wait_for_box() = 0;

private:
    //  Whether this shiny is for certain one to pass by.
    bool pass_by();

protected:
    NintendoSwitch::SingleSwitchProgramEnvironment& m_env;
    NintendoSwitch::ProControllerContext& m_context;

private:
    const std::string m_program;
    SpeciesTallyOption& m_tally;
    HuntPace m_pace;
    EventNotificationOption& m_status;
    EventNotificationOption& m_shiny;
    SpeciesSeen m_seen;
};



}
}
#endif
