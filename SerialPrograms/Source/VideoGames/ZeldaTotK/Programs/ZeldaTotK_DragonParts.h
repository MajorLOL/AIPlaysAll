/*  TotK Dragon Parts
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A dragon gives a new part ten minutes after the last one, of time in the
 *  game (a menu does not count, and neither does the passing of time at a
 *  fire). The way that needs no aiming is to stand on the dragon and stay
 *  there: next to a spike on its back, where A takes the shard of the spike,
 *  or on its head in front of a horn, where one swing of the weapon breaks a
 *  piece off that falls at Link's feet. The Light Dragon is the one to stand
 *  on: it goes round in the sky for ever, and never down into the Depths.
 *
 *  The user climbs on it and stands in the right place; the program waits,
 *  swings and picks up, round after round. It walks nowhere.
 *
 *  Before each round it presses ZL, which only turns the camera behind Link,
 *  and looks for the red hearts at the top left. Without them (Link fell and
 *  it is Game Over, a menu, a cutscene) it presses nothing and looks again a
 *  minute later; after three times it stops. When the hearts were not found
 *  at the start either, it goes on without that check and says so.
 *
 *  Experimental: made from guides, not tried on a Switch.
 *
 *  The presses, the rounds and the look at the hearts have no controller and
 *  no clock, and are tested (add_tests_DragonParts()).
 *
 */

#ifndef PokemonAutomation_ZeldaTotK_DragonParts_H
#define PokemonAutomation_ZeldaTotK_DragonParts_H

#include <stdint.h>
#include <vector>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"

namespace PokemonAutomation{

class ImageViewRGB32;

namespace NintendoSwitch{
namespace ZeldaTotK{


enum class DragonPart : uint8_t{
    SPIKE,      //  Next to a spike on its back: A.
    HIT,        //  In front of a horn (or on the back, for a scale): Y, then A.
};

enum class DragonButton : uint8_t{
    A,
    Y,
};

//  A button held for "hold_ms", then a pause of "wait_ms".
struct DragonPress{
    DragonButton button;
    uint32_t hold_ms;
    uint32_t wait_ms;
};

//  The presses that take one part. "swings" and "fall_ms" are for HIT only:
//  how many swings, and how long the piece needs to come to rest.
std::vector<DragonPress> plan_dragon_part(DragonPart part, uint32_t swings, uint32_t fall_ms, uint32_t picks);


//  How much of the part of the picture with the hearts (the top left) has
//  their bright red: 0 to 1.
double hearts_share(const ImageViewRGB32& image);
bool sees_hearts(const ImageViewRGB32& image);


//  When to take a part and when to stop. No controller and no clock of its
//  own: next() gets the time.
class DragonRounds{
public:
    enum class Action{
        WAIT,           //  Nothing: look again.
        WAKE,           //  ZL: the camera behind Link, and the picture bright again.
        TAKE,           //  plan_dragon_part()
        DONE,           //  All the rounds are done.
        HEARTS_GONE,    //  Three times without hearts, a minute apart.
    };

    //  "rounds": 0 goes on for ever. "every_ms": from one part to the next.
    DragonRounds(uint32_t rounds, uint64_t every_ms);

    //  "hearts": sees_hearts() of the picture now; false without a picture.
    Action next(uint64_t now_ms, bool hearts);

    //  The time from one part to the next counts from here: call it once the
    //  presses of TAKE are done.
    void taken(uint64_t now_ms);

    uint32_t rounds() const{ return m_taken; }
    //  Whether the hearts were seen in the first round, so that they count.
    bool watches_hearts() const{ return m_watch; }

    //  After ZL: the camera turns, and the picture is on its way.
    static constexpr uint64_t WAKE_MS = 1500;
    //  How long to look for the hearts, before it counts as "not there".
    static constexpr uint64_t LOOK_MS = 10000;
    static constexpr uint64_t AGAIN_MS = 60000;
    static constexpr uint32_t MISSES = 3;

private:
    uint32_t m_rounds;
    uint64_t m_every_ms;

    bool m_looking = false;
    uint64_t m_due_ms = 0;
    uint64_t m_woke_ms = 0;
    uint32_t m_misses = 0;
    uint32_t m_taken = 0;
    bool m_watch = false;
};


void add_tests_DragonParts(UnitTestDatabase& database);



class DragonParts_Descriptor : public SingleSwitchProgramDescriptor{
public:
    DragonParts_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class DragonParts : public SingleSwitchProgramInstance{
public:
    using Descriptor = DragonParts_Descriptor;
    DragonParts();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;
    //  It also works without a picture.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    EnumDropdownOption<DragonPart> PART;
    SimpleIntegerOption<uint16_t> ROUNDS;
    SimpleIntegerOption<uint16_t> EVERY_SECONDS;
    SimpleIntegerOption<uint8_t> SWINGS;
    SimpleIntegerOption<uint16_t> FALL_MS;
    SimpleIntegerOption<uint8_t> PICKS;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};

}
}
}
#endif
