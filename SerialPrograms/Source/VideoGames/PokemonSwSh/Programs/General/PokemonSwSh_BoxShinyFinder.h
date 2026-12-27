/*  Find Shinies in the Boxes
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: looks at every Pokemon in a number of boxes, writes down which ones are shiny and can
 *  put these together in a few boxes. It never releases anything.
 */

#ifndef PokemonAutomation_PokemonSwSh_BoxShinyFinder_H
#define PokemonAutomation_PokemonSwSh_BoxShinyFinder_H

#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/Options/NintendoSwitch_StartInGripMenuOption.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_BoxNavigation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  A slot in one of the boxes. The boxes count from 1.
struct BoxSlot{
    uint32_t box = 1;
    BoxPlace place;

    bool operator==(const BoxSlot&) const = default;
    std::string to_str() const;
};
struct ShinyInBox{
    BoxSlot slot;
    std::string description;    //  Species, gender and nature, as far as they are known.
};

//  "30, 31" -> {30, 31}. Nothing if this is not a list of box numbers.
std::optional<std::vector<uint32_t>> parse_box_numbers(const std::string& text);

//  Which shiny goes where: the ones that are in a target box already stay, the others fill the free
//  slots in order. The list ends when there is no free slot left.
struct ShinyMove{
    size_t shiny;   //  Index in "shinies".
    BoxSlot target;
};
std::vector<ShinyMove> plan_shiny_moves(
    const std::vector<ShinyInBox>& shinies,
    const std::vector<uint32_t>& target_boxes,
    const std::vector<BoxSlot>& free_slots
);



class BoxShinyFinder_Descriptor : public SingleSwitchProgramDescriptor{
public:
    BoxShinyFinder_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class BoxShinyMoveOption : public GroupOption{
public:
    BoxShinyMoveOption();

    StringOption TARGET_BOXES;
};

class BoxShinyFinder : public SingleSwitchProgramInstance{
public:
    using Descriptor = BoxShinyFinder_Descriptor;
    BoxShinyFinder();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    bool is_first_box_again(const VideoSnapshot& screen) const;
    void go_to_box(SingleSwitchProgramEnvironment& env, BoxNavigator& navigator, uint32_t box);
    //  The same, and stops if this box does not exist yet.
    void go_to_target_box(SingleSwitchProgramEnvironment& env, BoxNavigator& navigator, uint32_t box);
    //  Returns false if this is the first box again.
    bool scan_box(SingleSwitchProgramEnvironment& env, ProControllerContext& context, BoxNavigator& navigator);
    std::string describe(SingleSwitchProgramEnvironment& env, const ImageViewRGB32& screen);

    //  Returns false if the game does not let it go. Throws if it is not certain where it is.
    bool move_shiny(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, BoxNavigator& navigator,
        const BoxSlot& from, const BoxSlot& to
    );

    bool write_file(SingleSwitchProgramEnvironment& env, const std::string& path) const;

private:
    StaticTextOption m_about;

    StartInGripOrGameOption START_LOCATION;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    OCR::LanguageOCROption LANGUAGE;
    SimpleIntegerOption<uint32_t> FIRST_BOX;
    SimpleIntegerOption<uint32_t> BOXES;

    BoxShinyMoveOption MOVE;

    EventNotificationsOption NOTIFICATIONS;

private:
    uint32_t m_box = 1;
    bool m_panel_seen = false;
    VideoSnapshot m_first_box;  //  Only if there is something in it.
    std::vector<ShinyInBox> m_shinies;
};


void add_tests_BoxShinyFinder(UnitTestDatabase& database);


}
}
}
#endif
