/*  Hisui Ribbon
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Prepares one Pokemon after the other at the Photography Studio in Jubilife
 *  Village. That alone gives the Hisui Ribbon, no picture has to be taken:
 *  https://sites.google.com/view/athis-ribbon-handbook/hisui
 *
 *  There was no picture of the studio's screens to build this with. The list
 *  of Pokemon is taken to be the one of the pastures (6 by 5, R for the next
 *  one), as in the Self Box Trade; what is not known is an option.
 *
 *  Experimental: not tried on a console.
 *
 */

#ifndef PokemonAutomation_PokemonLA_HisuiRibbon_H
#define PokemonAutomation_PokemonLA_HisuiRibbon_H

#include <stddef.h>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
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


//  ---- One Pokemon after the other

constexpr size_t PASTURE_COLUMNS = 6;
constexpr size_t PASTURE_ROWS = 5;
constexpr size_t PASTURE_SIZE = PASTURE_COLUMNS * PASTURE_ROWS;

enum class ListMove{
    NEXT_PASTURE,
    LEFT,
    RIGHT,
    UP,
    DOWN,
};
//  From one slot to another. Slots count on over the pastures: 30 is the first
//  one of the second. "to" is not in an earlier pasture than "from".
std::vector<ListMove> moves_between_slots(size_t from, size_t to);

//  Where the cursor is when the list opens again.
enum class ListCursor{
    FIRST_PASTURE,      //  on the first Pokemon of the first pasture
    SAME_PASTURE,       //  on the first Pokemon of the pasture of last time
    LAST_CHOSEN,
};

class StudioGame{
public:
    virtual ~StudioGame() = default;
    //  From the player in front of Dagero to the list.
    virtual void open_list() = 0;
    virtual void move(const std::vector<ListMove>& moves) = 0;
    virtual bool is_empty_slot() = 0;
    //  This one; then back to the player.
    virtual void choose() = 0;
    virtual void close_list() = 0;
};

struct StudioResult{
    size_t prepared = 0;
    size_t empty = 0;
    //  Every slot looked empty: then the look at the slot is wrong.
    bool nothing_there = false;
};
//  Slots "first" to "end" (not included).
StudioResult prepare_pokemon(StudioGame& game, size_t first, size_t end, ListCursor cursor);


//  ---- The program

class HisuiRibbon_Descriptor : public SingleSwitchProgramDescriptor{
public:
    HisuiRibbon_Descriptor();

    class Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class HisuiRibbon : public SingleSwitchProgramInstance{
public:
    using Descriptor = HisuiRibbon_Descriptor;
    HisuiRibbon();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    class OnConsole;

    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint8_t> PASTURES;
    SimpleIntegerOption<uint8_t> FIRST_SLOT;
    BooleanCheckBoxOption ONLY_ONE;
    EnumDropdownOption<ListCursor> CURSOR;
    BooleanCheckBoxOption SKIP_EMPTY;

    SimpleIntegerOption<uint8_t> DIALOGS_BEFORE_MENU;
    SimpleIntegerOption<uint8_t> MENU_ROW;
    SimpleIntegerOption<uint8_t> CONFIRMS;
    MillisecondsOption DIALOG_DELAY;
    MillisecondsOption LIST_DELAY;

    EventNotificationOption NOTIFICATION_STATUS;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_HisuiRibbon(UnitTestDatabase& database);



}
}
}
#endif
