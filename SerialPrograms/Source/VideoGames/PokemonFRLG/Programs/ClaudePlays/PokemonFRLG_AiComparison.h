/*  Pokemon FRLG AI Comparison
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  AIPlaysAll's own program (experimental: not tried with a real game, and not
 *  with a real AI either).
 *
 *  Which AI plays best, and which one does it for the least money? Each AI of
 *  the table plays the same short tasks (PokemonFRLG_AiTrials.h), with the tools
 *  of AI Plays, each try from exactly the same moment: a save state of the
 *  built-in mGBA. The game's own memory says whether a task is done. The result
 *  is a table (ClaudePlays_Trials.h) and a page with every try.
 *
 *  The user's own game is put aside meanwhile and goes on afterwards where it
 *  was; its save is not touched.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AiComparison_H
#define PokemonAutomation_PokemonFRLG_AiComparison_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_TrialsTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class AiComparison_Descriptor : public SingleSwitchProgramDescriptor{
public:
    AiComparison_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class AiComparison : public SingleSwitchProgramInstance, private ConfigOption::Listener{
public:
    using Descriptor = AiComparison_Descriptor;
    ~AiComparison();
    AiComparison();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

    //  Where the tries begin.
    enum class Start{
        NEW_GAME,
        HERE,
    };
    //  For HERE: what to do.
    enum class Task{
        HEAL,
        CATCH,
        BADGE,
        OWN,
    };

private:
    //  Only the options that the choices use show.
    virtual void on_config_value_changed(void* object) override;

private:
    StaticTextOption SETUP_TEXT;
    AIPlaysAll::ClaudePlays::TrialAiTable AIS;
    EnumDropdownOption<Start> START;
    //  For NEW_GAME: an index of new_game_trials().
    IntegerEnumDropdownOption LAST_TASK;
    EnumDropdownOption<Task> TASK;
    TextEditOption GOAL;
    SimpleIntegerOption<uint32_t> TRIES;
    SimpleIntegerOption<uint32_t> MAX_ACTIONS;
    FloatingPointOption MAX_COST;
    FloatingPointOption TOTAL_COST;
    SimpleIntegerOption<uint32_t> MINUTES;
    BooleanCheckBoxOption NEW_BEGINNINGS;
    StaticTextOption RESULTS;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
