/*  Mass Outbreak Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <math.h>
#include <stdlib.h>
#include <algorithm>
#include <array>
#include <map>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSV/PokemonSV_Settings.h"
#include "VideoGames/PokemonSV/Inference/Map/PokemonSV_OutbreakReader.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_Battles.h"
#include "VideoGames/PokemonSV/Resources/PokemonSV_PokemonSprites.h"
#include "PokemonSV_OutbreakFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


namespace{

//  All positions here are pixels of a 1080p screen, with the map zoomed out one
//  step from how it opens. That is as far as it goes without losing the icons
//  that are known from pictures of the real map.
const int ZOOM_LEVEL = 1;
const double CURSOR_X = 960;
const double CURSOR_Y = 540;

//  What is visible of the map is 1300 x 680. An icon can be 80 wide, and the
//  cursor does not stop exactly where it should. So these overlap by more than
//  that. An icon exactly below the cursor cannot be read. That is about 1% of the
//  map, and seeing that too would take twice as many stops.
const double COLUMN_WIDTH = 1100;
const double ROW_HEIGHT = 500;

//  The whole map is about 2000 x 2000 (estimated from pictures of parts of it).
const int MAX_COLUMN = 3;
const int MAX_ROW = 7;

double distance_between(const MapStop& stop0, const MapStop& stop1){
    return hypot(
        (stop0.column - stop1.column) * COLUMN_WIDTH,
        (stop0.row - stop1.row) * ROW_HEIGHT
    );
}

}


MapExploration::MapExploration()
    : m_open{MapStop{0, 0}}
    , m_first{-MAX_COLUMN, -MAX_ROW}
    , m_last{MAX_COLUMN, MAX_ROW}
{}
bool MapExploration::is_beyond_border(const MapStop& stop) const{
    return stop.column < m_first.column || stop.column > m_last.column
        || stop.row < m_first.row || stop.row > m_last.row;
}
void MapExploration::add_view(const MapStop& stop, const MapSides& sides){
    m_seen.insert(stop);
    m_open.erase(stop);

    auto add = [&](double land, int columns, int rows){
        const MapStop next{stop.column + columns, stop.row + rows};
        if (land >= MapSides::MIN_LAND && !is_beyond_border(next) && !m_seen.contains(next)){
            m_open.insert(next);
        }
    };
    add(sides.left, -1, 0);
    add(sides.right, +1, 0);
    add(sides.top, 0, -1);
    add(sides.bottom, 0, +1);
}
void MapExploration::add_border(const MapStop& stop, int side_x, int side_y){
    if (side_x < 0){
        m_first.column = std::max(m_first.column, stop.column);
    }
    if (side_x > 0){
        m_last.column = std::min(m_last.column, stop.column);
    }
    if (side_y < 0){
        m_first.row = std::max(m_first.row, stop.row);
    }
    if (side_y > 0){
        m_last.row = std::min(m_last.row, stop.row);
    }
    std::erase_if(m_open, [&](const MapStop& open){ return is_beyond_border(open); });
}
bool MapExploration::next_stop(MapStop& next, const MapStop& current) const{
    auto iter = std::min_element(m_open.begin(), m_open.end(), [&](const MapStop& a, const MapStop& b){
        return distance_between(current, a) < distance_between(current, b);
    });
    if (iter == m_open.end()){
        return false;
    }
    next = *iter;
    return true;
}


std::vector<MapStop> plan_map_route(const std::set<MapStop>& stops){
    //  Take the columns one by one, each of them from the top to the bottom or
    //  the other way around. Try all orders of the columns. There are only a few.
    std::map<int, std::vector<MapStop>> columns;
    for (const MapStop& stop : stops){
        columns[stop.column].emplace_back(stop);    //  From the top to the bottom.
    }
    std::vector<int> order;
    for (const auto& item : columns){
        order.emplace_back(item.first);
    }

    struct Route{
        double length = 0;
        std::vector<MapStop> stops;
    };
    Route best;
    do{
        //  The shortest routes that end at the bottom and at the top of the
        //  columns so far.
        std::vector<Route> routes(1);
        for (int column : order){
            const std::vector<MapStop>& down = columns[column];
            const std::vector<MapStop> up(down.rbegin(), down.rend());
            std::vector<Route> longer;
            for (const std::vector<MapStop>* part : {&down, &up}){
                Route shortest;
                for (const Route& route : routes){
                    const MapStop last = route.stops.empty() ? MapStop{0, 0} : route.stops.back();
                    const double length = route.length
                        + distance_between(last, part->front())
                        + distance_between(part->front(), part->back());
                    if (shortest.stops.empty() || length < shortest.length){
                        shortest.length = length;
                        shortest.stops = route.stops;
                        shortest.stops.insert(shortest.stops.end(), part->begin(), part->end());
                    }
                }
                longer.emplace_back(std::move(shortest));
            }
            routes = std::move(longer);
        }
        for (Route& route : routes){
            if (best.stops.empty() || route.length < best.length){
                best = std::move(route);
            }
        }
    }while (std::next_permutation(order.begin(), order.end()));
    return best.stops;
}


void add_outbreak(std::vector<MassOutbreak>& outbreaks, MassOutbreak outbreak){
    //  The position of the cursor is off by a few pixels.
    const double SAME_ICON = 60;
    const double SAME_PLACE = 25;

    for (MassOutbreak& known : outbreaks){
        const double distance = hypot(known.x - outbreak.x, known.y - outbreak.y);
        const bool unknown = known.species.empty() || outbreak.species.empty();
        if (distance < SAME_PLACE || (distance < SAME_ICON && (unknown || known.species == outbreak.species))){
            if (known.species.empty() ? !outbreak.species.empty() : !outbreak.species.empty() && outbreak.score > known.score){
                known = std::move(outbreak);
            }
            return;
        }
    }
    outbreaks.emplace_back(std::move(outbreak));
}

bool are_same_outbreaks(const std::vector<MassOutbreak>& list0, const std::vector<MassOutbreak>& list1){
    const double SAME_ICON = 80;
    const size_t same = (size_t)std::count_if(list0.begin(), list0.end(), [&](const MassOutbreak& outbreak){
        return std::any_of(list1.begin(), list1.end(), [&](const MassOutbreak& other){
            return outbreak.species == other.species
                && hypot(outbreak.x - other.x, outbreak.y - other.y) < SAME_ICON;
        });
    });
    return same * 5 >= std::max(list0.size(), list1.size()) * 4;
}

std::string describe_outbreaks(const std::vector<MassOutbreak>& outbreaks){
    static const std::array<const char*, 8> DIRECTIONS{
        "east", "south-east", "south", "south-west", "west", "north-west", "north", "north-east"
    };
    const double CLOSE = 150;

    std::set<std::string> lines;
    for (const MassOutbreak& outbreak : outbreaks){
        std::string line = outbreak.species.empty()
            ? "unknown " + STRING_POKEMON
            : get_pokemon_name(outbreak.species).display_name();
        if (hypot(outbreak.x, outbreak.y) < CLOSE){
            line += " (close to you)";
        }else{
            const long direction = lround(atan2(outbreak.y, outbreak.x) * 4 / 3.14159265358979);
            line += std::string(" (") + DIRECTIONS[(size_t)(direction + 8) % 8] + ")";
        }
        lines.insert(std::move(line));
    }

    std::string ret;
    for (const std::string& line : lines){
        ret += (ret.empty() ? "" : ", ") + line;
    }
    return ret.empty() ? "none" : ret;
}

std::vector<MassOutbreak> filter_outbreaks(
    const std::vector<MassOutbreak>& outbreaks,
    const std::set<std::string>& species, bool unknown
){
    std::vector<MassOutbreak> ret;
    for (const MassOutbreak& outbreak : outbreaks){
        if (outbreak.species.empty() ? unknown : species.contains(outbreak.species)){
            ret.emplace_back(outbreak);
        }
    }
    return ret;
}



namespace{

//  Every Pokemon that OutbreakReader can find, with its icon.
StringSelectDatabase make_OUTBREAK_NAMES(){
    std::map<std::string, const SpriteDatabase::Sprite*> icons;
    for (const auto& item : ALL_POKEMON_SPRITES()){
        const SpriteDatabase::Sprite*& icon = icons[species_of_sprite(item.first)];
        if (icon == nullptr || item.first.ends_with("-paldean")){
            icon = &item.second;
        }
    }

    StringSelectDatabase database;
    for (const std::string& slug : OUTBREAK_SPECIES()){
        const SpriteDatabase::Sprite* icon = icons[slug];
        database.add_entry(StringSelectEntry(
            slug, get_pokemon_name(slug).display_name(),
            icon == nullptr ? ImageViewRGB32() : icon->icon
        ));
    }
    return database;
}
const std::shared_ptr<const StringSelectDatabase>& OUTBREAK_NAMES(){
    static const std::shared_ptr<const StringSelectDatabase> database =
        std::make_shared<StringSelectDatabase>(make_OUTBREAK_NAMES());
    return database;
}


//  Zoom the opened map.
void zoom_map(VideoStream& stream, ProControllerContext& context){
    for (size_t c = 0; c < 10; c++){
        context.wait_for_all_requests();
        const int level = read_map_zoom_level(stream.video().snapshot());
        if (level == ZOOM_LEVEL){
            return;
        }
        if (level < 0){
            context.wait_for(std::chrono::milliseconds(500));
        }else{
            pbf_press_button(context, level > ZOOM_LEVEL ? BUTTON_ZL : BUTTON_ZR, 320ms, 800ms);
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Unable to zoom the map.",
        stream
    );
}

}


//  Moves the cursor over the map and keeps track of where it is. It always stays
//  in the middle of the screen, and the map moves below it.
//
//  Nobody knows for sure how fast the cursor is on your console, and the icons of
//  places to fly to pull it towards them. So this only believes what it sees: it
//  compares the pictures from before and after every push.
class OutbreakFinder::MapCursor{
public:
    //  This changes the speed to what it measures.
    MapCursor(VideoStream& stream, ProControllerContext& context, CursorSpeed& speed)
        : m_stream(stream)
        , m_context(context)
        , m_speed(speed)
        , m_screen(take_screenshot())
    {}

    //  Pixels from where it started.
    double x() const{ return m_x.position; }
    double y() const{ return m_y.position; }
    const VideoSnapshot& screen() const{ return m_screen; }

    //  Whether the map ended before the last target: -1 if it ended at the left or
    //  the top of it, +1 at the right or the bottom, and 0 if not.
    int border_x() const{ return m_x.border; }
    int border_y() const{ return m_y.border; }

    //  Begin to move, and return at once.
    void start(double x, double y){
        m_x.set_target(x);
        m_y.set_target(y);
        push();
    }

    //  Wait until it is there, or as close to it as the map goes.
    void finish(){
        for (size_t c = 0; c < 40; c++){
            measure();
            if (hypot(m_x.remaining(), m_y.remaining()) < 40){
                return;
            }
            push();
        }
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Unable to move over the map.",
            m_stream
        );
    }

    //  An icon can still pull the cursor towards it after a push. Wait until that
    //  is over.
    void settle(){
        for (size_t c = 0; c < 5; c++){
            m_context.wait_for(std::chrono::milliseconds(300));
            const double last_x = m_x.position;
            const double last_y = m_y.position;
            m_x.step = 0;
            m_y.step = 0;
            measure();
            if (hypot(m_x.position - last_x, m_y.position - last_y) < 6){
                return;
            }
        }
    }

private:
    struct Axis{
        double position = 0;
        double target = 0;
        double step = 0;        //  How far the last push should go.
        size_t blocked = 0;     //  Pushes in a row that did nearly nothing.
        int border = 0;

        //  Closer than this it can be an icon that holds the cursor.
        static constexpr double PULL = 100;

        double remaining() const{ return target - position; }
        bool is_stuck() const{ return blocked > 0 && fabs(remaining()) > PULL; }

        void set_target(double value){
            target = value;
            blocked = 0;
            border = 0;
        }
        void move(double distance){
            position += distance;
            if (fabs(step) < 20){
                return;
            }
            blocked = distance / step < 0.3 ? blocked + 1 : 0;
            if (blocked >= 2){
                //  This is as far as it goes.
                if (fabs(remaining()) > PULL){
                    border = remaining() < 0 ? -1 : +1;
                }
                target = position;
            }
        }
    };

private:
    VideoSnapshot take_screenshot(){
        m_context.wait_for_all_requests();
        for (size_t c = 0; c < 5; c++){
            VideoSnapshot screen = m_stream.video().snapshot();
            if (screen && read_map_zoom_level(screen) == ZOOM_LEVEL){
                return screen;
            }
            m_context.wait_for(std::chrono::milliseconds(300));
        }
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The map is no longer visible.",
            m_stream
        );
    }

    void push(){
        //  If it did not move, then the map ends there, or a push was too short to
        //  get away from an icon. So push three times as long to find out.
        m_boost = m_x.is_stuck() || m_y.is_stuck() ? 3 : 1;

        //  Not further than what can be measured. And only a little as long as
        //  it is not known how far that really is.
        double longest_x = 400;
        double longest_y = 280;
        if (m_speed.speed <= 0){
            longest_x = 120;
            longest_y = 90;
        }else if (!m_speed.is_sure || m_boost > 1){
            longest_x = 200;
            longest_y = 140;
        }
        m_x.step = m_x.remaining();
        m_y.step = m_y.remaining();
        const double shorten = std::min({
            1.,
            longest_x / std::max(1., fabs(m_x.step)),
            longest_y / std::max(1., fabs(m_y.step))
        });
        m_x.step *= shorten;
        m_y.step *= shorten;

        const double distance = std::max(1., hypot(m_x.step, m_y.step));
        m_joystick = JoystickPosition{m_x.step / distance * 0.5, -m_y.step / distance * 0.5};
        m_duration = Milliseconds((int64_t)std::clamp(distance * m_boost / assumed_speed(), 50., 5000.));
        pbf_move_left_joystick(m_context, m_joystick, m_duration, 240ms);
    }

    void measure(){
        double x = 0;
        double y = 0;
        for (size_t tries = 0; tries < 4; tries++){
            VideoSnapshot screen = take_screenshot();
            if (measure_map_move(m_screen, screen, m_x.step, m_y.step, x, y)){
                m_screen = std::move(screen);
                update_speed(x, y);
                m_x.move(x);
                m_y.move(y);
                return;
            }
            m_stream.log("Unable to see how far the map moved.", COLOR_ORANGE);
            if (tries == 1){
                //  Go back the same way. Then most of what was visible before is
                //  visible again. After that it goes on with short pushes.
                m_stream.log("Moving back...");
                pbf_move_left_joystick(m_context, {-m_joystick.x, -m_joystick.y}, m_duration, 240ms);
                m_x.step = 0;
                m_y.step = 0;
                m_speed = CursorSpeed();
            }else{
                //  Maybe there was something in front of the map.
                m_context.wait_for(std::chrono::milliseconds(700));
            }
        }
        m_speed = CursorSpeed();
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Lost track of the position on the map.",
            m_stream
        );
    }

    double assumed_speed() const{
        //  From PokemonSV_WorldNavigation.cpp, which uses other zoom levels.
        return m_speed.speed > 0 ? m_speed.speed : 1 / (0.29 * 8);
    }

    void update_speed(double x, double y){
        //  Only the axis in which it got the furthest: the other one can be at a
        //  border of the map. Very short pushes say nothing, since the icons pull
        //  the cursor too.
        const double SHORTEST = m_speed.is_sure ? 150 : 60;
        double part = 0;
        for (const auto& [axis, distance] : {std::pair(&m_x, x), std::pair(&m_y, y)}){
            if (fabs(axis->step) >= SHORTEST && fabs(distance) >= 20){
                part = std::max(part, distance / axis->step / m_boost);
            }
        }
        if (part <= 0){
            return;
        }
        if (!m_speed.is_sure){
            const bool is_long = std::max(fabs(m_x.step), fabs(m_y.step)) >= 130;
            m_speed.speed = assumed_speed() * part;
            m_speed.is_sure = is_long && 0.6 < part && part < 1.7;
        }else if (part > 1){
            m_speed.speed *= part;
        }else{
            //  Slower than expected. If that happens only once, then it was a
            //  border of the map.
            m_speed.speed *= std::max(part, m_last_part);
        }
        m_speed.speed = std::clamp(m_speed.speed, 0.05, 5.);
        m_last_part = std::min(part, 1.);
    }

private:
    VideoStream& m_stream;
    ProControllerContext& m_context;
    CursorSpeed& m_speed;

    Axis m_x;
    Axis m_y;

    //  The last push.
    JoystickPosition m_joystick;
    Milliseconds m_duration{0};
    double m_boost = 1;
    double m_last_part = 1;     //  Which part of the distance it went, at most 1.

    VideoSnapshot m_screen;
};



OutbreakFinder_Descriptor::OutbreakFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:OutbreakFinder",
        STRING_POKEMON + " SV", "Mass Outbreak Finder",
        "",
        "Skip days until there is a mass outbreak of the " + STRING_POKEMON + " that you want. (experimental)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_PerformanceClassSensitive,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct OutbreakFinder_Descriptor::Stats : public StatsTracker{
    Stats()
        : m_skips(m_stats["Date Skips"])
        , m_outbreaks(m_stats["Outbreaks"])
        , m_unknown(m_stats["Unknown"])
        , m_matches(m_stats["Found"])
        , m_resets(m_stats["Resets"])
        , m_errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Date Skips");
        m_display_order.emplace_back("Outbreaks");
        m_display_order.emplace_back("Unknown", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Found", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Resets", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& m_skips;
    std::atomic<uint64_t>& m_outbreaks;
    std::atomic<uint64_t>& m_unknown;
    std::atomic<uint64_t>& m_matches;
    std::atomic<uint64_t>& m_resets;
    std::atomic<uint64_t>& m_errors;
};
std::unique_ptr<StatsTracker> OutbreakFinder_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



OutbreakFinder::OutbreakFinder()
    : INSTRUCTIONS(
        "Stand outdoors in Paldea where no wild " + STRING_POKEMON + " can reach you, for example in a city, and not riding. "
        "The maps of Kitakami and the Blueberry Academy are not supported.<br>"
        "Turn off \"Synchronize Clock via Internet\" in the settings of the Switch.<br>"
        "<b>This saves the game now and then.</b>"
    )
    , GO_HOME_WHEN_DONE(true)
    , SPECIES(
        "<b>" + STRING_POKEMON + " to Find:</b><br>"
        "Not every " + STRING_POKEMON + " of this list has mass outbreaks. All forms of a " + STRING_POKEMON + " count. "
        "One that is not in your Pokédex yet has a question mark on the map instead of its icon, so it cannot be found by its name.",
        STRING_POKEMON, OUTBREAK_NAMES(), "charcadet"
    )
    , UNKNOWN_OUTBREAKS(
        "<b>Also Find Unknown " + STRING_POKEMON + ":</b><br>"
        "Look for mass outbreaks with a question mark too. The map does not tell which " + STRING_POKEMON + " that is. "
        "This takes about twice as long, and was not tested with a real game yet.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , ACTION(
        "<b>When Found:</b>",
        {
            {Action::STOP,      "stop",     "Stop the program"},
            {Action::CONTINUE,  "continue", "Send a notification and go on"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        Action::STOP
    )
    , SAVE_WHEN_FOUND(
        "<b>Save the Game When Found:</b><br>Only if the program stops there. The mass outbreak stays until midnight of the Switch's clock.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , MAX_DAYS(
        "<b>Maximum Number of Days:</b><br>Stop after skipping this many days. 0 disables this option.",
        LockMode::UNLOCK_WHILE_RUNNING,
        300
    )
    , PERIODIC_RESET(
        "<b>Periodic Game Reset:</b><br>Reset the game after this many skips. This clears up the framerate bug.",
        LockMode::UNLOCK_WHILE_RUNNING,
        20, 0, 100
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_FOUND(
        "Mass Outbreak Found",
        true, true, ImageAttachmentMode::JPG,
        {"Notifs", "Showcase"}
    )
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_FOUND,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_last_reset(WallClock::min())
    , m_day(0)
    , m_unchanged_days(0)
    , m_empty_days(0)
{
    PA_ADD_OPTION(INSTRUCTIONS);
    PA_ADD_OPTION(SPECIES);
    PA_ADD_OPTION(UNKNOWN_OUTBREAKS);
    PA_ADD_OPTION(ACTION);
    PA_ADD_OPTION(SAVE_WHEN_FOUND);
    PA_ADD_OPTION(MAX_DAYS);
    PA_ADD_OPTION(PERIODIC_RESET);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}

std::string OutbreakFinder::check_validity() const{
    std::string error = SingleSwitchProgramInstance::check_validity();
    if (!error.empty()){
        return error;
    }
    if (SPECIES.all_slugs().empty() && !UNKNOWN_OUTBREAKS){
        return "Add at least one " + STRING_POKEMON + " to find.";
    }
    return "";
}


void OutbreakFinder::skip_day(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    OutbreakFinder_Descriptor::Stats& stats = env.current_stats<OutbreakFinder_Descriptor::Stats>();

    //  This opens the date in the settings and confirms it without a change. The
    //  game then makes new mass outbreaks, as if the day changed.
    env.log("Skipping a day...");
    day_skip_from_overworld(env.console, context);

    //  This does not always work right after a restart of the game.
    while (m_last_reset + std::chrono::seconds(20) > current_time()){
        env.log("Fresh out of a reset. Skipping again.");
        day_skip_from_overworld(env.console, context);
    }
    pbf_wait(context, GameSettings::instance().RAID_SPAWN_DELAY0);
    context.wait_for_all_requests();

    m_day++;
    stats.m_skips++;
    env.update_stats();
}

void OutbreakFinder::save_and_reset(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    OutbreakFinder_Descriptor::Stats& stats = env.current_stats<OutbreakFinder_Descriptor::Stats>();

    env.log("Resetting game to clear framerate.");
    save_game_from_overworld(env.program_info(), env.console, context);
    reset_game(env.program_info(), env.console, context);
    m_last_reset = current_time();
    stats.m_resets++;
    env.update_stats();
}


std::vector<MassOutbreak> OutbreakFinder::read_outbreaks(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const OutbreakReader& reader
){
    open_map_from_overworld(env.program_info(), env.console, context);
    zoom_map(env.console, context);

    const bool look_for_unknown = UNKNOWN_OUTBREAKS;
    const bool explore = m_route.empty();
    if (explore){
        env.log("Finding out how large the map is around you...");
    }

    std::vector<MassOutbreak> ret;
    MapExploration exploration;
    std::map<MapStop, MapPlace> places;     //  Where the cursor really was.
    MapCursor cursor(env.console, context, m_cursor_speed);
    MapStop stop;
    size_t visited = 0;
    if (!explore){
        cursor.start(m_route[0].x, m_route[0].y);
        cursor.finish();
        visited++;
    }

    while (true){
        if (look_for_unknown){
            cursor.settle();
        }
        const VideoSnapshot screen = cursor.screen();
        const double x = cursor.x();
        const double y = cursor.y();
        env.log("Reading the map at " + tostr_fixed(x, 0) + ", " + tostr_fixed(y, 0) + " from you...");

        std::vector<ImageFloatBox> pulsing;
        if (look_for_unknown){
            std::vector<VideoSnapshot> snapshots;
            std::vector<ImageViewRGB32> frames;
            for (size_t c = 0; c < 12; c++){
                snapshots.emplace_back(env.console.video().snapshot());
                if (snapshots.back()){
                    frames.emplace_back(snapshots.back());
                }
                context.wait_for(std::chrono::milliseconds(200));
            }
            pulsing = find_pulsing_places(frames);
        }

        //  Move on while reading this part.
        bool more;
        MapPlace next{0, 0};
        if (explore){
            places[stop] = MapPlace{x, y};
            exploration.add_border(stop, cursor.border_x(), cursor.border_y());
            exploration.add_view(stop, read_land_at_map_sides(screen));
            more = exploration.next_stop(stop, MapStop(stop));
            next = MapPlace{stop.column * COLUMN_WIDTH, stop.row * ROW_HEIGHT};
        }else{
            more = visited < m_route.size();
            if (more){
                next = m_route[visited++];
            }
        }
        if (more){
            cursor.start(next.x, next.y);
        }

        auto add = [&](const ImageFloatBox& box, const std::string& species, double score){
            add_outbreak(ret, MassOutbreak{
                species,
                x + (box.x + box.width / 2) * 1920 - CURSOR_X,
                y + (box.y + box.height / 2) * 1080 - CURSOR_Y,
                score, screen
            });
        };
        for (const OutbreakIcon& icon : reader.read(screen)){
            env.log(
                "Mass outbreak: " + icon.sprite + " (match: " + tostr_fixed(icon.score, 2) + ")",
                COLOR_BLUE
            );
            add(icon.box, icon.species, icon.score);
        }
        for (const ImageFloatBox& box : pulsing){
            add(box, "", 0);
        }

        if (!more){
            break;
        }
        cursor.finish();
        if (explore && (cursor.border_x() != 0 || cursor.border_y() != 0)){
            env.log("This is the border of the map.");
        }
    }

    if (explore){
        //  Next to a border of the map several stops can be the same place.
        std::vector<MapPlace> route;
        for (const MapStop& item : plan_map_route(exploration.seen())){
            const MapPlace& place = places.at(item);
            const bool known = std::any_of(route.begin(), route.end(), [&](const MapPlace& other){
                return hypot(place.x - other.x, place.y - other.y) < 100;
            });
            if (!known){
                route.emplace_back(place);
            }
        }
        if (route.size() < 2){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Unable to look around on the map. This only works with the map of Paldea.",
                env.console
            );
        }
        m_route = std::move(route);
        env.log("The whole map takes " + std::to_string(m_route.size()) + " stops.");
    }
    leave_phone_to_overworld(env.program_info(), env.console, context);
    return ret;
}


bool OutbreakFinder::check_day(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const OutbreakReader& reader
){
    OutbreakFinder_Descriptor::Stats& stats = env.current_stats<OutbreakFinder_Descriptor::Stats>();

    std::vector<MassOutbreak> outbreaks = read_outbreaks(env, context, reader);
    const std::string day = m_day == 0 ? "Today" : "Day " + std::to_string(m_day);
    const std::string description = describe_outbreaks(outbreaks);
    env.log(day + ": " + description, COLOR_PURPLE);
    env.console.overlay().add_log(day + ": " + std::to_string(outbreaks.size()) + " outbreaks", COLOR_WHITE);

    //  There are always some, and after a day never the same ones.
    if (outbreaks.empty()){
        m_empty_days++;
        if (m_empty_days >= 3){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Found no mass outbreaks on the map three times in a row.",
                env.console
            );
        }
        return false;
    }
    m_empty_days = 0;
    if (m_day > 0 && are_same_outbreaks(outbreaks, m_last_outbreaks)){
        env.log("The mass outbreaks are still the same.", COLOR_RED);
        stats.m_errors++;
        env.update_stats();
        m_unchanged_days++;
        if (m_unchanged_days >= 3){
            throw UserSetupError(
                env.logger(),
                "The mass outbreaks stay the same after skipping a day. "
                "Turn off \"Synchronize Clock via Internet\" in the settings of the Switch, and select the right type of Switch in the program."
            );
        }
        return false;
    }
    m_unchanged_days = 0;

    for (const MassOutbreak& outbreak : outbreaks){
        (outbreak.species.empty() ? stats.m_unknown : stats.m_outbreaks)++;
    }
    m_last_outbreaks = std::move(outbreaks);

    const std::vector<std::string> slugs = SPECIES.all_slugs();
    const std::vector<MassOutbreak> matches = filter_outbreaks(
        m_last_outbreaks,
        std::set<std::string>(slugs.begin(), slugs.end()), UNKNOWN_OUTBREAKS
    );
    stats.m_matches += matches.size();
    env.update_stats();

    //  The next day only needs the places. This saves much memory.
    for (MassOutbreak& outbreak : m_last_outbreaks){
        outbreak.screen.reset();
    }
    if (matches.empty()){
        return false;
    }

    const std::string found = describe_outbreaks(matches);
    env.log("Found: " + found, COLOR_GREEN);
    env.console.overlay().add_log("Found: " + found, COLOR_GREEN);
    send_program_notification(
        env, NOTIFICATION_FOUND,
        COLOR_GREEN,
        "Found a Mass Outbreak",
        {
            {"Found:", found},
            {day + ":", description},
        }, "",
        *matches[0].screen
    );
    return ACTION == Action::STOP;
}


void OutbreakFinder::go_to_overworld(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    try{
        press_Bs_to_back_to_overworld(env.program_info(), env.console, context);
        return;
    }catch (UnexpectedBattleException&){
        run_from_battle(env.console, context);
        return;
    }catch (OperationFailedException&){}

    //  It can also be stuck in the settings of the Switch.
    env.log("This is not the game. Going back to it through the Home menu...");
    go_home(env.console, context);
    resume_game_from_home(env.console, context);
    press_Bs_to_back_to_overworld(env.program_info(), env.console, context);
}


void OutbreakFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    assert_16_9_720p_min(env.logger(), env.console);

    OutbreakFinder_Descriptor::Stats& stats = env.current_stats<OutbreakFinder_Descriptor::Stats>();

    m_last_reset = WallClock::min();
    m_day = 0;
    m_route.clear();
    m_cursor_speed = CursorSpeed();
    m_last_outbreaks.clear();
    m_unchanged_days = 0;
    m_empty_days = 0;

    const OutbreakReader reader;

    //  Connect the controller.
    require_player(env.console, context, BUTTON_L);

    size_t failures = 0;        //  In a row.
    uint32_t skips = 0;         //  Since the last reset.
    bool skip = false;          //  Everything of this day was seen.
    bool found = false;
    while (true){
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        try{
            if (skip){
                const uint8_t reset_period = PERIODIC_RESET;
                if (reset_period != 0 && skips >= reset_period){
                    save_and_reset(env, context);
                    skips = 0;
                }
                skip_day(env, context);
                skips++;
                skip = false;
            }
            found = check_day(env, context, reader);
            failures = 0;
        }catch (OperationFailedException& e){
            stats.m_errors++;
            env.update_stats();
            failures++;
            if (failures >= 3 || m_empty_days >= 3){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
            context.wait_for_all_requests();
            go_to_overworld(env, context);
            continue;
        }

        skip = true;
        if (found){
            break;
        }
        const uint32_t max_days = MAX_DAYS;
        if (max_days != 0 && m_day >= max_days){
            env.log("The maximum number of days is reached.");
            break;
        }
    }

    if (found && SAVE_WHEN_FOUND){
        save_game_from_overworld(env.program_info(), env.console, context);
    }
    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



namespace{

class Test_MapExploration : public UnitTest{
public:
    //  The size of the land, and the place of the player on it, in pixels.
    Test_MapExploration(int width, int height, int player_x, int player_y)
        : UnitTest(
            "PokemonSV::OutbreakFinder - map of " + std::to_string(width) + "x" + std::to_string(height)
            + " from " + std::to_string(player_x) + "," + std::to_string(player_y)
        )
        , m_width(width)
        , m_height(height)
        , m_player_x(player_x)
        , m_player_y(player_y)
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  What is visible of the map.
        const ImageFloatBox& area = OutbreakReader::area();
        const double left   = area.x * 1920 - CURSOR_X;
        const double right  = left + area.width * 1920;
        const double top    = area.y * 1080 - CURSOR_Y;
        const double bottom = top + area.height * 1080;
        const double STRIP = 100;

        //  The cursor stops up to 50 pixels away from where it should, and not
        //  outside of the map. That ends 300 pixels away from the land.
        const double BORDER = 300;
        auto place_x = [&](const MapStop& item){
            const double wrong = (abs(item.column * 7 + item.row * 13 + 40) % 5 - 2) * 25;
            return std::clamp(m_player_x + item.column * COLUMN_WIDTH + wrong, -BORDER, m_width + BORDER);
        };
        auto place_y = [&](const MapStop& item){
            const double wrong = (abs(item.column * 11 + item.row * 3 + 40) % 5 - 2) * 25;
            return std::clamp(m_player_y + item.row * ROW_HEIGHT + wrong, -BORDER, m_height + BORDER);
        };
        auto side = [](double wanted, double reached){
            return fabs(wanted - reached) < 100 ? 0 : wanted < reached ? -1 : +1;
        };

        MapExploration exploration;
        MapStop stop;
        size_t steps = 0;
        do{
            const double x = place_x(stop);
            const double y = place_y(stop);
            exploration.add_border(
                stop,
                side(m_player_x + stop.column * COLUMN_WIDTH, x),
                side(m_player_y + stop.row * ROW_HEIGHT, y)
            );
            const bool in_x = x + right > 0 && x + left < m_width;
            const bool in_y = y + bottom > 0 && y + top < m_height;
            MapSides sides;
            sides.left      = in_y && 0 < x + left + STRIP  && x + left < m_width;
            sides.right     = in_y && 0 < x + right         && x + right - STRIP < m_width;
            sides.top       = in_x && 0 < y + top + STRIP   && y + top < m_height;
            sides.bottom    = in_x && 0 < y + bottom        && y + bottom - STRIP < m_height;
            exploration.add_view(stop, sides);
            steps++;
        }while (steps < 200 && exploration.next_stop(stop, MapStop(stop)));

        const std::vector<MapStop> route = plan_map_route(exploration.seen());
        TEST_RESULT_EQUAL_STR(route.size(), exploration.seen().size());
        TEST_RESULT_EQUAL_STR(std::set<MapStop>(route.begin(), route.end()) == exploration.seen(), true);

        //  Every icon on the land must be completely visible from a stop, and
        //  nearly always not below the cursor there.
        size_t icons = 0;
        size_t below_cursor = 0;
        for (int icon_y = 0; icon_y <= m_height; icon_y += 10){
            for (int icon_x = 0; icon_x <= m_width; icon_x += 10){
                bool visible = false;
                bool readable = false;
                for (const MapStop& item : route){
                    const double x = icon_x - place_x(item);
                    const double y = icon_y - place_y(item);
                    if (left + 40 <= x && x <= right - 40 && top + 40 <= y && y <= bottom - 40){
                        visible = true;
                        readable |= hypot(x, y) > 45;
                    }
                }
                if (!visible){
                    return "Not visible: " + std::to_string(icon_x) + "," + std::to_string(icon_y);
                }
                icons++;
                below_cursor += readable ? 0 : 1;
            }
        }
        //  The smallest map has only one stop.
        if (route.size() > 3 && below_cursor * 50 > icons){
            return "Too often below the cursor: " + std::to_string(below_cursor) + " of " + std::to_string(icons);
        }

        double length = 0;
        MapStop last;
        for (const MapStop& item : route){
            length += distance_between(last, item);
            last = item;
        }
        if (length > 4. * (m_width + m_height)){
            return "The route is too long: " + std::to_string(length);
        }
        return true;
    }

private:
    const int m_width;
    const int m_height;
    const int m_player_x;
    const int m_player_y;
};


class Test_MapRoute : public UnitTest{
public:
    Test_MapRoute()
        : UnitTest("PokemonSV::OutbreakFinder - route")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Up and then down again is shorter than down and then up.
        const std::vector<MapStop> route = plan_map_route({
            {0, -1}, {0, 0}, {0, 1}, {0, 2}, {0, 3},
            {1, 2}, {1, 3},
        });
        const std::vector<MapStop> expected{
            {0, -1}, {0, 0}, {0, 1}, {0, 2}, {0, 3},
            {1, 3}, {1, 2},
        };
        TEST_RESULT_EQUAL_STR(route == expected, true);
        TEST_RESULT_EQUAL_STR(plan_map_route({}).empty(), true);
        return true;
    }
};


class Test_OutbreakList : public UnitTest{
public:
    Test_OutbreakList()
        : UnitTest("PokemonSV::OutbreakFinder - list of outbreaks")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::vector<MassOutbreak> day1;
        add_outbreak(day1, {"golduck", 1000, 0, 0.80, nullptr});
        add_outbreak(day1, {"golduck", 1020, 15, 0.95, nullptr});       //  The same one from another stop.
        add_outbreak(day1, {"", 1010, 5, 0, nullptr});                  //  Its glow.
        add_outbreak(day1, {"golduck", -700, 700, 0.90, nullptr});      //  Another one.
        add_outbreak(day1, {"nacli", 50, -40, 0.90, nullptr});
        TEST_RESULT_EQUAL_STR(day1.size(), (size_t)3);
        TEST_RESULT_EQUAL_STR(day1[0].score, 0.95);
        TEST_RESULT_EQUAL_STR(
            describe_outbreaks(day1),
            std::string("Golduck (east), Golduck (south-west), Nacli (close to you)")
        );

        //  The glow was seen first.
        std::vector<MassOutbreak> day2;
        add_outbreak(day2, {"", 0, -500, 0, nullptr});
        add_outbreak(day2, {"dreepy", 10, -510, 0.90, nullptr});
        add_outbreak(day2, {"", 500, 500, 0, nullptr});
        TEST_RESULT_EQUAL_STR(day2.size(), (size_t)2);
        TEST_RESULT_EQUAL_STR(
            describe_outbreaks(day2),
            "Dreepy (north), unknown " + STRING_POKEMON + " (south-east)"
        );
        TEST_RESULT_EQUAL_STR(describe_outbreaks({}), std::string("none"));

        std::vector<MassOutbreak> day1_again(day1.rbegin(), day1.rend());
        day1_again[0].x += 30;
        TEST_RESULT_EQUAL_STR(are_same_outbreaks(day1, day1_again), true);
        TEST_RESULT_EQUAL_STR(are_same_outbreaks(day1, day2), false);
        day1_again[0].x += 200;
        TEST_RESULT_EQUAL_STR(are_same_outbreaks(day1, day1_again), false);

        //  One of six was not recognized this time. Two is too many.
        std::vector<MassOutbreak> many;
        for (int c = 0; c < 6; c++){
            add_outbreak(many, {"golduck", c * 300., 0, 0.90, nullptr});
        }
        std::vector<MassOutbreak> fewer(many.begin() + 1, many.end());
        TEST_RESULT_EQUAL_STR(are_same_outbreaks(many, fewer), true);
        TEST_RESULT_EQUAL_STR(are_same_outbreaks(fewer, many), true);
        fewer.pop_back();
        TEST_RESULT_EQUAL_STR(are_same_outbreaks(many, fewer), false);

        TEST_RESULT_EQUAL_STR(filter_outbreaks(day1, {"golduck", "ditto"}, true).size(), (size_t)2);
        TEST_RESULT_EQUAL_STR(filter_outbreaks(day2, {"golduck"}, false).size(), (size_t)0);
        TEST_RESULT_EQUAL_STR(filter_outbreaks(day2, {"golduck"}, true).size(), (size_t)1);
        return true;
    }
};

}


void add_tests_OutbreakFinder(UnitTestDatabase& database){
    database.add<Test_MapRoute>();
    database.add<Test_OutbreakList>();
    database.add<Test_MapExploration>(2000, 2000, 1000, 1500);
    database.add<Test_MapExploration>(2000, 2000, 50, 50);
    database.add<Test_MapExploration>(2400, 1800, 2350, 900);
    database.add<Test_MapExploration>(600, 300, 300, 150);
}


}
}
}
