/*  Mass Attach Items
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: gives the same item to every Pokemon in a number of boxes, like the program with this
 *  name for Scarlet and Violet.
 */

#ifndef PokemonAutomation_PokemonSwSh_MassAttachItems_H
#define PokemonAutomation_PokemonSwSh_MassAttachItems_H

#include <optional>
#include <string>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/Options/NintendoSwitch_StartInGripMenuOption.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxScreenReader.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_BoxNavigation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Whether a line of the bag is this item: "row" may have a count behind the name and a few loose
//  characters before it (the picture of the item).
bool is_line_of_item(const std::string& item, const std::string& row);


class MassAttachItems_Descriptor : public SingleSwitchProgramDescriptor{
public:
    MassAttachItems_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class MassAttachItems : public SingleSwitchProgramInstance{
public:
    using Descriptor = MassAttachItems_Descriptor;
    MassAttachItems();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    enum class OtherItem{
        STOP,
        SKIP,
    };
    enum class GiveResult{
        GIVEN,
        FAILED,
        NO_ITEM,    //  Not in the bag.
    };

    //  Returns false if the item ran out.
    bool do_box(SingleSwitchProgramEnvironment& env, ProControllerContext& context, BoxNavigator& navigator);
    GiveResult give(SingleSwitchProgramEnvironment& env, ProControllerContext& context, BoxNavigator& navigator);

    //  Where the arrow of the bag is, if the bag is open.
    std::optional<ImageFloatBox> bag_arrow(SingleSwitchProgramEnvironment& env, const ImageViewRGB32& screen);
    //  "row" is what was read first.
    bool reads_as_item(
        SingleSwitchProgramEnvironment& env, const ImageViewRGB32& screen, const ImageFloatBox& arrow, std::string& row
    );
    bool is_item_at_arrow(SingleSwitchProgramEnvironment& env, ProControllerContext& context, std::string& row);
    bool go_to_held_item(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    bool find_in_bag(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

private:
    StaticTextOption m_about;

    StartInGripOrGameOption START_LOCATION;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    OCR::LanguageOCROption LANGUAGE;
    SimpleIntegerOption<uint32_t> BOXES;
    EnumDropdownOption<OtherItem> OTHER_ITEM;

    EventNotificationsOption NOTIFICATIONS;

private:
    std::string m_item;     //  The name that was read.
    TextShape m_item_text;  //  What it looks like in the panel.
    bool m_panel_seen = false;
    size_t m_given = 0;
    size_t m_failures = 0;

    //  How the item was found in the bag the last time.
    size_t m_pockets = 0;
    size_t m_rows = 0;
};


void add_tests_MassAttachItems(UnitTestDatabase& database);


}
}
}
#endif
