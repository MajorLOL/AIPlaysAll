/*  Arceus Fight
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Fights the last battle of the game (request "The Deified Pokemon"), or one
 *  of the nobles, in a fixed pattern: lock on, throw balms, dodge, and after
 *  being knocked out go on from the checkpoint. It does not see the attacks:
 *  what wins is that the checkpoints keep what was done.
 *
 *  Sources: https://game8.co/games/Pokemon-Legends-Arceus/archives/356056
 *  (the attacks) and .../archives/354037 (the menu after a loss).
 *
 *  Experimental: not tried on a console.
 *
 */

#ifndef PokemonAutomation_PokemonLA_ArceusFight_H
#define PokemonAutomation_PokemonLA_ArceusFight_H

#include <stddef.h>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonLA{


//  ---- The course of the fight

enum class FightEvent{
    NONE,
    BATTLE,         //  a battle with your own Pokemon has started
    LOST,           //  knocked out
    DIALOG,
};

class FightGame{
public:
    virtual ~FightGame() = default;
    //  Throw and dodge. "even": to which side. Stops for an event.
    virtual FightEvent attack(bool even) = 0;
    //  After a won battle the opponent is open for a moment: only throw.
    virtual FightEvent throw_all() = 0;
    //  The battle with the first move, until it is over.
    virtual void pokemon_battle() = 0;
    virtual void next_dialog() = 0;
    //  From being knocked out to the fight again.
    virtual void continue_from_checkpoint() = 0;
    virtual double seconds() = 0;
};

struct FightRules{
    size_t max_losses = 20;
    double max_seconds = 3600;
    //  This many times a dialog without anything in between: the fight is over.
    size_t dialogs_at_end = 4;
};
struct FightResult{
    enum class End{ OVER, LOSSES, TIME_UP };
    End end = End::TIME_UP;
    size_t rounds = 0;
    size_t battles = 0;
    size_t losses = 0;
};
FightResult fight(FightGame& game, const FightRules& rules);


//  ---- The program

class ArceusFight_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ArceusFight_Descriptor();

    class Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class ArceusFight : public SingleSwitchProgramInstance{
public:
    using Descriptor = ArceusFight_Descriptor;
    ArceusFight();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    class OnConsole;

    enum class AfterLoss{
        CHECKPOINT,
        START_OVER,
        STOP,
    };

    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint8_t> THROWS;
    SimpleIntegerOption<uint8_t> DODGES;
    MillisecondsOption THROW_TIME;
    MillisecondsOption DODGE_TIME;
    SimpleIntegerOption<uint8_t> THROWS_WHEN_OPEN;

    EnumDropdownOption<AfterLoss> AFTER_LOSS;
    MillisecondsOption MENU_DELAY;
    SimpleIntegerOption<uint16_t> MAX_LOSSES;
    SimpleIntegerOption<uint16_t> MAX_MINUTES;

    EventNotificationOption NOTIFICATION_STATUS;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_ArceusFight(UnitTestDatabase& database);



}
}
}
#endif
