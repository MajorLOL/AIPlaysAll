/*  RSE Egg RNG
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Takes an egg from the Day-Care Man of Emerald at the two moments that give the
 *  one you want: the step that makes it, and the last text when he hands it over.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_EggRng_H
#define PokemonAutomation_PokemonRSE_EggRng_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "Pokemon/Options/Pokemon_NameSelectOption.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_EggRng.h"
#include "PokemonRSE_EggCore.h"
#include "PokemonRSE_RngOptions.h"
#include "PokemonRSE_RngTiming.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  The presses of one try, all of them in one row after a reset. Moments are in pictures of the game since the reset.
class EggRow{
public:
    //  "field": from when the player can move.
    EggRow(double pictures_per_second, double field)
        : m_pictures_per_second(pictures_per_second)
        , m_field(field)
    {}

    //  Which of the two steps, away from the man and back to him, the game rolls on.
    enum class Step{
        AWAY,
        BACK,
    };

    //  The earliest moment for the step.
    double first_step() const;
    //  Waits in the Pokedex, where nobody on the map takes random numbers, and takes the step at this moment.
    void add_step(TimedPresses& row, Step step, double moment) const;

    //  The earliest moment to close his last text, after a step at "step_moment".
    double first_pickup(double step_moment) const;
    //  Goes back to the man if needed, waits in the Pokedex, and takes the egg.
    void add_pickup(TimedPresses& row, Step step, double step_moment, double moment) const;
    //  When YES and NO are on the screen, if there is an egg: from the first moment until the second one.
    double question_from(double pickup_moment) const;
    double question_until(double pickup_moment) const;

private:
    double ms(double pictures) const{ return pictures * 1000 / m_pictures_per_second; }

    double m_pictures_per_second;
    double m_field;
};


class EggRng_Descriptor : public SingleSwitchProgramDescriptor{
public:
    EggRng_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class EggRng : public SingleSwitchProgramInstance{
public:
    using Descriptor = EggRng_Descriptor;
    EggRng();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

private:
    class Hunt;

    enum class StartAt{
        PREPARE,
        SAVE_IS_READY,
    };

    StaticTextOption HOW_TO;
    EnumDropdownOption<StartAt> START_AT;
    OCR::LanguageOCROption LANGUAGE;
    Pokemon::PokemonNameSelectOption EGG_SPECIES;
    EnumDropdownOption<Pokemon::AdvEggCompatibility> COMPATIBILITY;
    PokemonFRLG::ParentIVsTable PARENTS;
    RngFilterOption WANTED;
    EnumDropdownOption<Pokemon::AdvAbility> ABILITY;
    SimpleIntegerOption<uint32_t> MAX_EGGS;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
