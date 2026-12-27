/*  Mass Outbreak Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Skip days until there is a mass outbreak of the Pokemon that you want.
 */

#ifndef PokemonAutomation_PokemonSV_OutbreakFinder_H
#define PokemonAutomation_PokemonSV_OutbreakFinder_H

#include <compare>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/StringSelectTableOption.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

struct MapSides;
class OutbreakReader;


//
//  The map is larger than the part of it that is visible at once. So the cursor
//  goes from stop to stop. These are counted from the place of the player, where
//  the cursor is when the map opens. Right and down are positive.
//
struct MapStop{
    int column = 0;
    int row = 0;

    auto operator<=>(const MapStop&) const = default;
};

//  The first time nobody knows where on the map the player is. This finds out
//  which stops are needed to see all of the land.
class MapExploration{
public:
    MapExploration();

    //  What was visible at the sides of the map with the cursor at this stop.
    void add_view(const MapStop& stop, const MapSides& sides);

    //  The cursor could not get as far as this stop: -1 for a border of the map
    //  at the left or the top of it, +1 for one at the right or the bottom.
    //  There is nothing to see further that way.
    void add_border(const MapStop& stop, int side_x, int side_y);

    //  The closest stop that is still to be seen. Returns false if there is none.
    bool next_stop(MapStop& next, const MapStop& current) const;

    const std::set<MapStop>& seen() const{ return m_seen; }

private:
    bool is_beyond_border(const MapStop& stop) const;

private:
    std::set<MapStop> m_seen;
    std::set<MapStop> m_open;

    //  The first and the last stops that are useful.
    MapStop m_first;
    MapStop m_last;
};

//  A short way along all of these stops, starting from where the player is.
std::vector<MapStop> plan_map_route(const std::set<MapStop>& stops);


struct MassOutbreak{
    std::string species;    //  Slug. Empty if the map shows a question mark.
    double x = 0;           //  Pixels on the map from the player. Down is positive.
    double y = 0;
    double score = 0;
    std::shared_ptr<const ImageRGB32> screen;   //  A picture with it.
};

//  Add an outbreak to the list, unless it is there already. The same one is
//  visible from several stops.
void add_outbreak(std::vector<MassOutbreak>& outbreaks, MassOutbreak outbreak);

//  Whether nothing changed on the map. One of many can be missing, since not
//  every icon is recognized every time.
bool are_same_outbreaks(const std::vector<MassOutbreak>& list0, const std::vector<MassOutbreak>& list1);

//  For the log: "Golduck (north-west), Nacli (close to you)"
std::string describe_outbreaks(const std::vector<MassOutbreak>& outbreaks);

//  Only the ones that the user is looking for.
std::vector<MassOutbreak> filter_outbreaks(
    const std::vector<MassOutbreak>& outbreaks,
    const std::set<std::string>& species, bool unknown
);



class OutbreakFinder_Descriptor : public SingleSwitchProgramDescriptor{
public:
    OutbreakFinder_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class OutbreakFinder : public SingleSwitchProgramInstance{
public:
    using Descriptor = OutbreakFinder_Descriptor;

    OutbreakFinder();

    virtual std::string check_validity() const override;
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    void skip_day(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    void save_and_reset(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  A place for the cursor on the map, counted from the player.
    struct MapPlace{
        double x;
        double y;
    };

    //  How fast the cursor goes over the map, in pixels per millisecond with the
    //  joystick halfway.
    struct CursorSpeed{
        double speed = 0;       //  0 if it is not known yet.
        bool is_sure = false;   //  Whether it was measured well enough for long pushes.
    };
    class MapCursor;

    //  From the overworld and back. Reads the whole map.
    std::vector<MassOutbreak> read_outbreaks(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        const OutbreakReader& reader
    );

    //  Returns true if the program should stop here.
    bool check_day(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        const OutbreakReader& reader
    );

    void go_to_overworld(SingleSwitchProgramEnvironment& env, ProControllerContext& context);


private:
    StaticTextOption INSTRUCTIONS;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    StringSelectTableOption SPECIES;
    BooleanCheckBoxOption UNKNOWN_OUTBREAKS;

    enum class Action{
        STOP,
        CONTINUE,
    };
    EnumDropdownOption<Action> ACTION;
    BooleanCheckBoxOption SAVE_WHEN_FOUND;

    SimpleIntegerOption<uint32_t> MAX_DAYS;
    SimpleIntegerOption<uint8_t> PERIODIC_RESET;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationsOption NOTIFICATIONS;


private:
    //  State of the run.
    WallClock m_last_reset;
    uint32_t m_day;                             //  How often the date was changed.
    std::vector<MapPlace> m_route;              //  Empty if the map is not explored yet.
    CursorSpeed m_cursor_speed;
    std::vector<MassOutbreak> m_last_outbreaks;
    size_t m_unchanged_days;                    //  In a row.
    size_t m_empty_days;                        //  In a row.
};



void add_tests_OutbreakFinder(UnitTestDatabase& database);


}
}
}
#endif
