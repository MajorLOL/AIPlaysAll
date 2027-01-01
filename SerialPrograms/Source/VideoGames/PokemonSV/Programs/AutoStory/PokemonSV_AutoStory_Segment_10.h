/*  Autostory
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSV_AutoStory_Segment_10_H
#define PokemonAutomation_PokemonSV_AutoStory_Segment_10_H

#include <optional>
#include <utility>
#include <vector>
#include "PokemonSV_AutoStoryTools.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSV{

class AutoStory_Segment_10 : public AutoStory_Segment{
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

class AutoStory_Checkpoint_21 : public AutoStory_Checkpoint{
public:
    virtual std::string name() const override;
    virtual std::string start_text() const override;
    virtual std::string end_text() const override;
    virtual void run_checkpoint(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryOptions options, AutoStoryStats& stats) const override;
};

class AutoStory_Checkpoint_22 : public AutoStory_Checkpoint{
public:
    virtual std::string name() const override;
    virtual std::string start_text() const override;
    virtual std::string end_text() const override;
    virtual void run_checkpoint(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryOptions options, AutoStoryStats& stats) const override;
};

class AutoStory_Checkpoint_23 : public AutoStory_Checkpoint{
public:
    virtual std::string name() const override;
    virtual std::string start_text() const override;
    virtual std::string end_text() const override;
    virtual void run_checkpoint(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryOptions options, AutoStoryStats& stats) const override;
};




enum class MesagozaPokecenter{
    UNKNOWN,
    WEST,
    EAST,
};

//  At which Pokemon Center of Mesagoza the player is, from the icons of the other ones on the map.
//  pokecenters: where they are next to the player, in pixels of a 1920x1080 picture.
MesagozaPokecenter mesagoza_pokecenter_from_map(
    int zoom_level, const std::vector<std::pair<double, double>>& pokecenters
);

//  From the Pokemon Center in the west of Mesagoza, in pixels of a 1920x1080 picture of the map at
//  zoom level 3: x to the east, y to the south.
struct MesagozaSpot{
    double x;
    double y;
};

//  Where the player is, between that Pokemon Center and the other side of the bridge in the west.
//  Nothing if its icon is not on the map, such as with the player on top of it.
std::optional<MesagozaSpot> mesagoza_spot_from_map(
    int zoom_level, const std::vector<std::pair<double, double>>& pokecenters
);

void add_tests_AutoStory_Segment_10(UnitTestDatabase& database);


// start: After the break, with your team for the main story. At Mesagoza West pokecenter.
// end: At Mesagoza West gate flypoint
void checkpoint_21(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    EventNotificationOption& notif_status_update,
    EventNotificationOption& notif_error_recoverable,
    AutoStoryStats& stats,
    const std::string& checkpoint_text
);

// start: At Mesagoza West gate flypoint
// end: At South Province Area Two Pokecenter.
void checkpoint_22(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    EventNotificationOption& notif_status_update,
    EventNotificationOption& notif_error_recoverable,
    AutoStoryStats& stats,
    const std::string& checkpoint_text
);

// start: At South Province Area Two Pokecenter.
// end: At Cortondo East Pokecenter
void checkpoint_23(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    EventNotificationOption& notif_status_update,
    EventNotificationOption& notif_error_recoverable,
    AutoStoryStats& stats,
    const std::string& checkpoint_text
);


}
}
}
#endif
