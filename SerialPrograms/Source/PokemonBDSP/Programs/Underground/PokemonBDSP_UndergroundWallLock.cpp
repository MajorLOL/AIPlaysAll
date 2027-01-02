/*  Underground Wall Lock
 *
 *  From: AIPlaysAll
 *
 *  Ported from dayfine/GamePilot (MIT).
 *
 */

#include <optional>
#include "Common/Cpp/PrettyPrint.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/Underground/PokemonBDSP_UndergroundReader.h"
#include "PokemonBDSP_UndergroundNavigation.h"
#include "PokemonBDSP_UndergroundWallLock.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{


//  Long enough to end against the wall from anywhere in the tunnel, which is 3 squares wide.
const Milliseconds TO_WALL = 900ms;

//  Where to look when nothing shows at the place that the map gave.
const int SHIFT_ALONG = 3;
const int SHIFT_BACK = 6;


class WallLock{
public:
    WallLock(
        VideoStream& stream, ProControllerContext& context,
        const RingStop& stop, const RunTiming& timing,
        const std::function<bool(MapDirection facing)>& on_dialog,
        const std::function<void()>& on_battle
    )
        : m_stream(stream)
        , m_context(context)
        , m_stop(stop)
        , m_timing(timing)
        , m_on_dialog(on_dialog)
        , m_on_battle(on_battle)
        , m_along(stop.legs.empty() ? MapDirection::East : stop.legs.back().direction)
        , m_wall(default_wall(m_along, stop.walls))
    {}

    bool run(){
        const bool found = find_sparkle();
        bool dug = press_at_wall();
        if (!dug && found){
            //  Almost there: try the squares next to it.
            const bool across = m_wall == MapDirection::East || m_wall == MapDirection::West;
            const MapDirection back = across ? MapDirection::North : MapDirection::West;
            const TimedRun STEPS[] = {
                {back, 240ms},
                {back, 240ms},
                {opposite(back), 520ms},
                {opposite(back), 240ms},
            };
            for (const TimedRun& step : STEPS){
                underground_run(m_context, step.direction, step.hold);
                dug = press_at_wall();
                if (dug){
                    break;
                }
            }
        }
        if (!dug){
            m_stream.log("No dig spot here.", COLOR_ORANGE);
        }
        //  The route starts from the outer wall again.
        underground_run(m_context, m_stop.tile.x >= 14 ? MapDirection::East : MapDirection::North, TO_WALL);
        return dug;
    }

private:
    void shift(MapDirection direction, int tiles){
        underground_run(m_context, direction, m_timing.run(direction, tiles));
    }

    //  True if a sparkle was found. Then the player is in front of it and m_wall is its wall.
    bool find_sparkle(){
        if (pulse()){
            return true;
        }
        m_stream.log("No sparkle seen. Trying a bit further.");
        shift(m_along, SHIFT_ALONG);
        if (pulse()){
            return true;
        }
        m_stream.log("No sparkle seen. Trying a bit back.");
        shift(opposite(m_along), SHIFT_BACK);
        if (pulse()){
            return true;
        }
        shift(m_along, SHIFT_ALONG);
        return false;
    }

    bool pulse(){
        const std::vector<WallSparkle> before = find_wall_sparkles(underground_snapshot(m_stream, m_context));
        pbf_press_button(m_context, BUTTON_R, 100ms, 1600ms);
        for (size_t c = 0; c < 3; c++){
            if (c > 0){
                m_context.wait_for(300ms);
            }
            const std::optional<SparkleOffset> offset = new_wall_sparkle(
                before, find_wall_sparkles(underground_snapshot(m_stream, m_context))
            );
            if (!offset){
                continue;
            }
            m_wall = wall_of_sparkle(m_along, m_stop.walls, *offset);
            m_stream.log(
                "Sparkle at " + tostr_fixed(offset->dx_part, 2) + ", " + tostr_fixed(offset->dy_part, 2) +
                " from the player: on the " + to_string(m_wall) + " wall."
            );
            if (const std::optional<MapDirection> step = step_to_sparkle(m_wall, *offset)){
                underground_run(m_context, *step, time_to_sparkle(m_wall, *offset));
            }
            return true;
        }
        return false;
    }

    bool press_at_wall(){
        underground_run(m_context, m_wall, TO_WALL);
        if (is_battle_menu(underground_snapshot(m_stream, m_context))){
            m_on_battle();
            return false;
        }
        pbf_press_button(m_context, BUTTON_A, 104ms, 0ms);
        m_context.wait_for_all_requests();
        DetectorToFinder<ShortDialogDetector> dialog("DigDialogWatcher", 100ms);
        if (wait_until(m_stream, m_context, 600ms, {dialog}) < 0){
            return false;
        }
        return m_on_dialog(m_wall);
    }

private:
    VideoStream& m_stream;
    ProControllerContext& m_context;
    const RingStop& m_stop;
    const RunTiming& m_timing;
    const std::function<bool(MapDirection facing)>& m_on_dialog;
    const std::function<void()>& m_on_battle;

    const MapDirection m_along;
    MapDirection m_wall;
};


}  //  namespace



bool dig_at_stop(
    VideoStream& stream, ProControllerContext& context,
    const RingStop& stop, const RunTiming& timing,
    const std::function<bool(MapDirection facing)>& on_dialog,
    const std::function<void()>& on_battle
){
    WallLock lock(stream, context, stop, timing, on_dialog, on_battle);
    return lock.run();
}


}
}
}
