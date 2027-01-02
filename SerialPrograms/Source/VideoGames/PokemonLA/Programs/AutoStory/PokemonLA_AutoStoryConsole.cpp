/*  Pokemon Legends: Arceus - AutoStory, on a console
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The way over the map goes in stretches: look at the map, work out the route,
 *  turn to its next corner, walk for some seconds, and look again. What the map
 *  says after a stretch also tells how fast the player is, how far a push of the
 *  stick turns the camera, and where he did not get through.
 *
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string_view>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "AIPlaysAll/AIPlaysAll_CollectionImport.h"
#include "VideoGames/PokemonLA/PokemonLA_Locations.h"
#include "VideoGames/PokemonLA/PokemonLA_TravelLocations.h"
#include "VideoGames/PokemonLA/Inference/Map/PokemonLA_MapDetector.h"
#include "VideoGames/PokemonLA/Inference/Map/PokemonLA_MapMissionTabReader.h"
#include "VideoGames/PokemonLA/Inference/Map/PokemonLA_MapZoomLevelReader.h"
#include "VideoGames/PokemonLA/Inference/Map/PokemonLA_MissionReader.h"
#include "VideoGames/PokemonLA/Inference/Map/PokemonLA_SelectedRegionDetector.h"
#include "VideoGames/PokemonLA/Inference/Objects/PokemonLA_ButtonDetector.h"
#include "VideoGames/PokemonLA/Inference/Objects/PokemonLA_MissionMarkerDetector.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_GameSave.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_RegionNavigation.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_TimeOfDayChange.h"
#include "PokemonLA_AutoStoryBattle.h"
#include "PokemonLA_AutoStoryConsole.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{

using namespace std::chrono_literals;
using AIPlaysAll::ClaudePlays::PlayConsole;
using AIPlaysAll::ClaudePlays::PlayResult;
using AutoStoryData::Area;
using AutoStoryData::Place;
using AutoStoryData::Step;
using AutoStoryData::StepType;
namespace Arceus = AIPlaysAll::ClaudePlays::LegendsArceus;
namespace Hands = AIPlaysAll::ClaudePlays::LegendsArceus::Hands;
using Screen = AIPlaysAll::ClaudePlays::LegendsArceus::Screen;


namespace{

//  How wide the camera looks, in degrees.
constexpr double VIEW = 65;

const ImageFloatBox HAND_LEVEL(0.835, 0.865, 0.100, 0.045);
const ImageFloatBox HAND_COUNT(0.860, 0.873, 0.045, 0.036);

//  Whatever takes the player off the road.
const std::vector<Screen>& events(){
    static const std::vector<Screen> EVENTS = {
        Screen::BATTLE, Screen::NEXT_POKEMON, Screen::BLACKED_OUT, Screen::QUESTION, Screen::TEXT,
    };
    return EVENTS;
}

int number_in(const std::string& text){
    int number = 0;
    bool any = false;
    for (const char c : text){
        if (c >= '0' && c <= '9'){
            number = number * 10 + (c - '0');
            any = true;
            if (number > 9999){
                return 0;
            }
        }else if (any){
            break;
        }
    }
    return number;
}

//  The segment in which the story comes to a place first.
size_t first_segment_of(const std::string& place){
    const std::vector<AutoStoryData::Segment>& segments = AutoStoryData::all_segments();
    for (size_t c = 0; c < segments.size(); c++){
        for (const Step& step : segments[c].steps){
            if (place == step.place){
                return c;
            }
        }
    }
    return segments.size();
}
size_t segment_with_id(const std::string& id){
    const std::vector<AutoStoryData::Segment>& segments = AutoStoryData::all_segments();
    for (size_t c = 0; c < segments.size(); c++){
        if (id == segments[c].id){
            return c;
        }
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "No such segment: " + id);
}

int region_index(Area area){
    switch (area){
    case Area::FIELDLANDS:  return 0;
    case Area::MIRELANDS:   return 1;
    case Area::COASTLANDS:  return 2;
    case Area::HIGHLANDS:   return 3;
    case Area::ICELANDS:    return 4;
    default:                return -1;
    }
}
MapRegion region_of_area(Area area){
    return area == Area::VILLAGE
        ? MapRegion::JUBILIFE
        : area == Area::ELSEWHERE ? MapRegion::RETREAT : (MapRegion)((int)MapRegion::FIELDLANDS + region_index(area));
}

const TravelLocation& travel_location(std::string_view slug){
    const IntegerEnumDropdownDatabase& database = TravelLocations::instance().database_including_village();
    const EnumEntry* entry = database.find_slug(std::string(slug));
    if (entry == nullptr){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "No such travel point: " + std::string(slug));
    }
    return TravelLocations::instance()[entry->enum_value];
}

//  The camp whose tent the program knows the way to.
bool camp_of(const std::string& place, Camp& camp){
    static const std::pair<const char*, Camp> CAMPS[] = {
        {"FIELDLANDS_CAMP", Camp::FIELDLANDS_FIELDLANDS},
        {"HEIGHTS_CAMP",    Camp::FIELDLANDS_HEIGHTS},
        {"MIRELANDS_CAMP",  Camp::MIRELANDS_MIRELANDS},
        {"BOGBOUND_CAMP",   Camp::MIRELANDS_BOGBOUND},
        {"BEACHSIDE_CAMP",  Camp::COASTLANDS_BEACHSIDE},
        {"COASTLANDS_CAMP", Camp::COASTLANDS_COASTLANDS},
        {"HIGHLANDS_CAMP",  Camp::HIGHLANDS_HIGHLANDS},
        {"MOUNTAIN_CAMP",   Camp::HIGHLANDS_MOUNTAIN},
        {"SUMMIT_CAMP",     Camp::HIGHLANDS_SUMMIT},
        {"SNOWFIELDS_CAMP", Camp::ICELANDS_SNOWFIELDS},
        {"ICEPEAK_CAMP",    Camp::ICELANDS_ICEPEAK},
    };
    for (const auto& item : CAMPS){
        if (place == item.first){
            camp = item.second;
            return true;
        }
    }
    return false;
}

//  On the map of the village.
constexpr MapPoint FRONT_GATE{1172, 245};

//  The map of all of Hisui, that the guard at the gate opens. (Its reader also
//  answers on the pages of a Pokemon: only for where those cannot be.)
bool map_of_regions(const VideoSnapshot& snapshot){
    return snapshot && MapDetector().process_frame(snapshot, current_time());
}

bool knocked_out(const PlayResult& result){
    return result.text.find("Knocked out as often") != std::string::npos;
}

}


StoryRides rides_of(size_t segment){
    static const size_t WYRDEER = segment_with_id("M07_02_FLUTE");
    static const size_t BASCULEGION = segment_with_id("M10_03_DUSCLOPS");
    static const size_t SNEASLER = segment_with_id("M11_03_SNEASLER");
    //  Each comes in the course of its segment.
    StoryRides rides;
    rides.wyrdeer = segment > WYRDEER;
    rides.basculegion = segment > BASCULEGION;
    rides.sneasler = segment > SNEASLER;
    return rides;
}


//  The routines of AI Plays only want the text of a picture from it.
class StoryConsole::Reader final : public PlayConsole{
public:
    Reader(Language language) : m_language(language) {}

    virtual std::string read_text(const ImageViewRGB32& picture) override{
        return OCR::ocr_read(m_language, picture, OCR::PageSegMode::AUTO);
    }

    virtual const AIPlaysAll::ClaudePlays::PadLayout& layout() const override{
        return AIPlaysAll::ClaudePlays::pro_controller_layout();
    }
    virtual void hold(const AIPlaysAll::ClaudePlays::PadInput&, std::chrono::milliseconds) override{ not_here(); }
    virtual void mash(const std::string&, std::chrono::milliseconds) override{ not_here(); }
    virtual void wait(std::chrono::milliseconds) override{ not_here(); }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>&) override{ not_here(); }

private:
    [[noreturn]] static void not_here(){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Only for reading text.");
    }
    const Language m_language;
};


StoryConsole::~StoryConsole() = default;
StoryConsole::StoryConsole(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const StoryConsoleOptions& options, const StoryPlace& place
)
    : m_env(env)
    , m_context(context)
    , m_options(options)
    , m_place(place)
    , m_reader(std::make_unique<Reader>(options.language))
    , m_tools{env.program_info(), env.console, context, options.language}
{
    m_answers.companion = options.companion;
}


void StoryConsole::log(const std::string& text){
    m_env.console.log(text);
}
void StoryConsole::trouble(const std::string& text){
    m_env.console.log(text, COLOR_RED);
}
void StoryConsole::tell(const std::string& text){
    m_env.console.log(text, COLOR_BLUE);
    if (m_options.tell){
        m_options.tell(text);
    }
}
void StoryConsole::count(StoryCount what){
    if (m_options.count){
        m_options.count(what);
    }
}
void StoryConsole::fail(const std::string& why, bool lost){
    m_was_lost = lost;
    OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, why, m_env.console);
}
std::string StoryConsole::read(double x, double y, double width, double height){
    m_context.wait_for_all_requests();
    const VideoSnapshot snapshot = m_env.console.video().snapshot();
    return snapshot
        ? OCR::ocr_read(
            m_options.language, extract_box_reference(snapshot, ImageFloatBox(x, y, width, height)), OCR::PageSegMode::AUTO
        )
        : std::string();
}



//
//  What is said, asked and fought.
//

void StoryConsole::answer(Talk& talk){
    //  (The answers slide in.)
    m_context.wait_for(400ms);
    const std::string question = Hands::dialog(m_tools, *m_reader);
    const std::vector<std::string> answers = Hands::answers(m_tools, *m_reader);
    m_same_question = question == m_last_question ? m_same_question + 1 : 0;
    m_last_question = question;
    if (m_same_question > 12){
        fail("The game asks this again and again: \"" + question + "\". Answer it yourself, save, and press Start.", false);
    }
    const size_t place = answer_for(question, answers, m_answers, m_same_question);
    log("Asked: \"" + question + "\". Answer: " + (place < answers.size() ? answers[place] : std::to_string(place + 1)));
    talk.said += question + "\n";
    talk.events++;
    for (size_t c = 0; c < place; c++){
        pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 340ms);
    }
    pbf_press_button(m_context, BUTTON_A, 160ms, 840ms);
    m_context.wait_for_all_requests();
}

void StoryConsole::fight(Talk& talk){
    talk.events++;
    const auto choose = [this]() -> size_t{
        m_context.wait_for_all_requests();
        const VideoSnapshot snapshot = m_env.console.video().snapshot();
        if (!snapshot){
            return 0;
        }
        const BattleSight sight = read_battle(snapshot, m_options.language);
        if (sight.own_level > 0){
            m_level = sight.own_level;
        }
        const size_t place = best_move(sight);
        log(
            (sight.own.empty() ? std::string("?") : sight.own) + " against " + (sight.foe.empty() ? std::string("?") : sight.foe) +
            ": " + (place < sight.moves.size() ? sight.moves[place].name : std::string("move ")) + " (" +
            std::to_string(place + 1) + ")"
        );
        return place;
    };
    const Hands::BattleEnd end = Hands::battle(m_tools, choose, current_time() + std::chrono::minutes(25));
    m_battles_since_rest++;
    m_fainted += end.fainted;
    count(StoryCount::BATTLE);
    if (!end.in_time){
        fail("This battle does not end.", true);
    }
    if (end.no_move){
        trouble("No move can be used: running away.");
        if (Hands::run_away(m_tools).is_error){
            fail("In this battle no move can be used, and there is no running away.", true);
        }
    }
    talk.lost |= end.screen == Screen::BLACKED_OUT;
}

//  The guard at the gate asks where to go. (Else it was left open.)
void StoryConsole::leave_map(){
    const Step& step = AutoStoryData::all_segments()[m_place.segment].steps[m_place.step];
    const Place* place = *step.place == '\0' ? nullptr : &AutoStoryData::place_of(step.place);
    if (place == nullptr || place->area == Area::VILLAGE || !choose_region(place->area, place->travel)){
        pbf_press_button(m_context, BUTTON_B, 160ms, 1000ms);
        m_context.wait_for_all_requests();
    }
}

StoryConsole::Talk StoryConsole::talk(const std::function<bool()>& menu){
    Talk ret;
    const WallClock deadline = current_time() + std::chrono::minutes(45);
    std::string last;
    size_t same = 0;
    size_t unknown = 0;
    while (current_time() < deadline){
        const Screen screen = Hands::wait_for_screen(m_tools, 2500ms, {});
        if (screen != Screen::OTHER){
            unknown = 0;
        }
        switch (screen){
        case Screen::WORLD:
            //  (Between two scenes the player stands there for a moment.)
            m_context.wait_for(700ms);
            if (Hands::current_screen(m_tools) == Screen::WORLD){
                if (ret.lost){
                    count(StoryCount::LOSS);
                }
                return ret;
            }
            break;
        case Screen::TEXT:
        case Screen::BLACKED_OUT:{
            ret.events++;
            ret.lost |= screen == Screen::BLACKED_OUT;
            const std::string text = Hands::dialog(m_tools, *m_reader);
            if (Hands::question_came(m_tools)){
                break;
            }
            same = text == last ? same + 1 : 0;
            last = text;
            if (same == 0){
                log("\"" + text + "\"");
                ret.said += text + "\n";
                if (ret.said.size() > 6000){
                    ret.said.erase(0, 3000);
                }
            }
            //  B goes on as A does, and does not say yes to a question that
            //  comes up in that moment.
            pbf_press_button(m_context, same >= 2 ? BUTTON_A : BUTTON_B, 160ms, 340ms);
            break;
        }
        case Screen::QUESTION:
            answer(ret);
            break;
        case Screen::BATTLE:
        case Screen::NEXT_POKEMON:
            fight(ret);
            break;
        case Screen::MAP:
            leave_map();
            break;
        default:
            unknown++;
            if (unknown <= 2 && map_of_regions(m_env.console.video().snapshot())){
                leave_map();
                break;
            }
            if (menu && menu()){
                ret.events++;
                unknown = 0;
                break;
            }
            //  A scene goes on by itself; a page of a guide wants a button.
            if (unknown % 2 == 0){
                pbf_press_button(m_context, unknown % 4 == 0 ? BUTTON_A : BUTTON_B, 160ms, 340ms);
            }
            if (unknown >= 200){
                fail("For ten minutes the program knows nothing that is on the screen.", false);
            }
            break;
        }
    }
    fail("The talking does not end.", false);
}


//
//  The map.
//

StoryConsole::MapSight StoryConsole::read_map(bool words){
    MapSight ret;
    for (size_t tries = 0; tries < 3 && !ret.open; tries++){
        if (Hands::current_screen(m_tools) != Screen::MAP){
            pbf_press_button(m_context, BUTTON_MINUS, 200ms, 300ms);
        }
        ret.open = Hands::wait_for_screen(m_tools, 4000ms, {Screen::MAP}) == Screen::MAP;
        if (!ret.open){
            const Screen screen = Hands::current_screen(m_tools);
            if (std::find(events().begin(), events().end(), screen) != events().end()){
                return ret;
            }
        }
    }
    if (!ret.open){
        return ret;
    }
    m_context.wait_for(500ms);

    const auto see = [&]{
        m_context.wait_for_all_requests();
        return m_env.console.video().snapshot();
    };
    const auto title = [&]{
        const std::string text = read(MAP_REGION_TITLE.x, MAP_REGION_TITLE.y, MAP_REGION_TITLE.width, MAP_REGION_TITLE.height);
        ret.region = Arceus::region_of(text);
        ret.village = ret.region < 0 && Arceus::letters_of(text).find("jubilife") != std::string::npos;
    };
    title();
    VideoSnapshot snapshot = see();
    //  The whole region, not a part of it, and not all of Hisui.
    for (size_t c = 0; c < 3 && snapshot; c++){
        const int zoom = read_map_zoom_level(snapshot);
        if (zoom == 1 || zoom < 0){
            break;
        }
        pbf_press_button(m_context, zoom == 0 ? BUTTON_ZR : BUTTON_ZL, 200ms, 600ms);
        snapshot = see();
        title();
    }
    //  The cursor starts at the player, with a label that covers what is there.
    static const double AWAY[][2] = {{0, +1}, {-1, 0}, {-1, 0}, {0, -1}, {0, -1}};
    const double* away = AWAY[ret.region < 0 ? 0 : ret.region];
    pbf_move_left_joystick(m_context, {away[0], away[1]}, 400ms, 240ms);

    snapshot = see();
    bool raised = snapshot && is_map_mission_tab_raised(snapshot);
    if (words){
        for (size_t c = 0; c < 2; c++){
            if (!raised || c > 0){
                pbf_press_button(m_context, BUTTON_R, 200ms, 700ms);
                snapshot = see();
            }
            const MissionText text = snapshot ? read_mission_text(snapshot, m_options.language) : MissionText();
            if (AutoStoryData::mission_of(text.title) != 0 || ret.title.empty()){
                ret.title = text.title;
                ret.objective = text.objective;
            }
            if (AutoStoryData::mission_of(text.title) != 0){
                raised = true;
                break;
            }
        }
    }
    if (raised){
        //  The panel lies over a corner of the region.
        pbf_press_button(m_context, BUTTON_R, 200ms, 700ms);
        snapshot = see();
    }
    if (snapshot){
        ret.arrow = read_map_arrow(snapshot);
        ret.mark = read_map_mission(snapshot);
        m_grid = read_region_grid(snapshot);
        const auto known = m_ground.find(ret.region);
        if (known != m_ground.end()){
            m_grid.remember_blocked(known->second);
        }
    }

    pbf_press_button(m_context, BUTTON_B, 160ms, 340ms);
    if (Hands::wait_for_screen(m_tools, 4000ms, {Screen::WORLD}) != Screen::WORLD){
        pbf_press_button(m_context, BUTTON_B, 160ms, 840ms);
    }
    log(
        "Map: " + (ret.village ? std::string("Jubilife Village") : ret.region < 0 ? "?" : Arceus::regions()[(size_t)ret.region]) +
        (ret.arrow
            ? ", player at " + std::to_string((int)ret.arrow->at.x) + " " + std::to_string((int)ret.arrow->at.y) + " facing " +
                std::to_string((int)ret.arrow->direction)
            : std::string(", no player")) +
        (ret.mark ? ", mission at " + std::to_string((int)ret.mark->x) + " " + std::to_string((int)ret.mark->y) : std::string(", no mission")) +
        (words ? ", \"" + ret.title + "\": \"" + ret.objective + "\"" : std::string())
    );
    return ret;
}

StorySight StoryConsole::look(){
    talk();
    m_map = read_map(true);
    if (!m_map.open){
        //  Something came up just then.
        talk();
        m_map = read_map(true);
    }
    return StorySight{m_map.title, m_map.objective};
}


//
//  Walking.
//

void StoryConsole::turn(double degrees){
    if (std::abs(degrees) < 3){
        return;
    }
    const Milliseconds time((int)std::min(std::max(std::abs(degrees) / m_turn_rate, 40.), 5000.));
    pbf_move_right_joystick(m_context, {degrees < 0 ? -1. : +1., 0}, time, 0ms);
}

void StoryConsole::get_off(){
    if (rides_of(m_place.segment).wyrdeer){
        Hands::ride(m_tools, "off");
    }
}

void StoryConsole::get_on(const RegionGrid& grid, const MapPoint& at, const MapPoint& next){
    const StoryRides rides = rides_of(m_place.segment);
    if (!rides.wyrdeer || m_map.village){
        return;
    }
    size_t column;
    size_t row;
    const bool swims = RegionGrid::square_of(at, column, row) && grid.at(column, row).ground == MapGround::WATER;
    float steep = 0;
    const double reach = std::min(map_distance(at, next), 40.);
    const double way = map_distance(at, next);
    for (double c = 0; c < reach; c += 6){
        const MapPoint point{at.x + (next.x - at.x) * c / way, at.y + (next.y - at.y) * c / way};
        if (RegionGrid::square_of(point, column, row)){
            steep = std::max(steep, grid.at(column, row).steep);
        }
    }
    if (swims){
        if (rides.basculegion){
            Hands::ride(m_tools, "basculegion");
        }
    }else if (steep >= 0.28f && rides.sneasler){
        Hands::ride(m_tools, "sneasler");
    }else{
        Hands::ride(m_tools, "wyrdeer");
    }
}

double& StoryConsole::speed_of(bool riding){
    //  (The village has a map on a much larger scale.)
    return m_map.village ? m_speed_village : riding ? m_speed_ride : m_speed_foot;
}

StoryConsole::Way StoryConsole::walk_to(const MapPoint& to, double close, std::chrono::seconds limit){
    const WallClock deadline = current_time() + limit;
    const StoryRides rides = rides_of(m_place.segment);
    const RouteRules rules{rides.basculegion, rides.sneasler};

    struct Leg{
        MapPoint from;
        double direction = 0;
        double turned = 0;
        double length = 0;
        double seconds = 0;
        bool guided = false;
        bool riding = false;
    };
    std::optional<Leg> leg;
    size_t stuck = 0;
    size_t no_arrow = 0;
    bool learned = false;

    //  A short push ahead: the player faces where the camera looks, and that is
    //  what the arrow on the map shows.
    pbf_move_left_joystick(m_context, {0, +1}, 200ms, 200ms);
    while (current_time() < deadline){
        const MapSight map = read_map(false);
        if (!map.open){
            const Screen screen = Hands::current_screen(m_tools);
            return screen == Screen::WORLD || screen == Screen::OTHER ? Way::STUCK : Way::EVENT;
        }
        if (!map.arrow){
            //  The mark can lie over (a part of) the arrow of the player: he is
            //  there, or nearly.
            if (map.mark && map_distance(*map.mark, to) <= close){
                const bool near_by = leg
                    ? map_distance(leg->from, *map.mark) <= leg->length + 30
                    : m_map.arrow && map_distance(m_map.arrow->at, *map.mark) <= 30;
                if (near_by){
                    m_map.arrow = MapArrow{*map.mark, leg ? leg->direction : m_map.arrow->direction};
                    return Way::THERE;
                }
            }
            no_arrow++;
            if (no_arrow >= 3){
                trouble("The map does not show where the player is.");
                return Way::STUCK;
            }
            //  Out from under it.
            const bool covered = map.mark && map_distance(*map.mark, to) <= close + 25;
            pbf_move_left_joystick(m_context, {0, +1}, covered && no_arrow == 1 ? 5000ms : 1000ms, 0ms);
            leg.reset();
            continue;
        }
        no_arrow = 0;
        const MapPoint at = map.arrow->at;
        m_map.arrow = map.arrow;
        if (map_distance(at, to) <= close){
            return Way::THERE;
        }

        if (leg){
            const double moved = map_distance(leg->from, at);
            if (moved > 6 && leg->seconds > 1){
                double& speed = speed_of(leg->riding);
                speed = std::min(std::max((speed + moved / leg->seconds) / 2, 1.5), 60.);
                learned = true;
            }
            if (moved > 10 && !leg->guided && std::abs(leg->turned) > 35){
                const double off = map_turn(leg->direction, map_direction(leg->from, at));
                const double turned = leg->turned + off;
                if (turned * leg->turned > 0){
                    const double ratio = std::min(std::max(turned / leg->turned, 0.5), 2.);
                    m_turn_rate = std::min(std::max(m_turn_rate * (1 + ratio) / 2, 0.03), 0.4);
                }
            }
            if (moved < std::max(2.5, leg->length * 0.25)){
                stuck++;
                const double angle = leg->direction * 3.14159265358979 / 180;
                m_grid.block(MapPoint{at.x + 10 * std::cos(angle), at.y + 10 * std::sin(angle)}, 8);
                RegionGrid& ground = m_ground[map.region];
                ground = m_grid;
                log("No way through here (" + std::to_string(stuck) + ").");
                if (stuck >= 8){
                    return Way::STUCK;
                }
                //  Out of the corner first.
                turn(stuck % 2 == 0 ? 80 : -80);
                pbf_move_left_joystick(m_context, {0, +1}, 1500ms, 0ms);
                leg.reset();
                continue;
            }
            stuck = stuck > 0 ? stuck - 1 : 0;
        }

        std::vector<MapPoint> route = plan_route(m_grid, at, to, rules);
        if (route.empty()){
            log("There is no way over the map: straight ahead.");
            route.push_back(to);
        }
        size_t corner = 0;
        while (corner + 1 < route.size() && map_distance(at, route[corner]) < 5){
            corner++;
        }
        const MapPoint next = route[corner];
        get_on(m_grid, at, next);
        const bool riding = rides.wyrdeer && !m_map.village;

        Leg now;
        now.from = at;
        now.direction = map_direction(at, next);
        now.turned = map_turn(map.arrow->direction, now.direction);
        now.riding = riding;
        const double speed = speed_of(riding);
        //  Until the speed is known, not too far at once.
        now.seconds = std::min(std::max(map_distance(at, next) / speed, 0.7), learned ? 9. : 4.);
        now.length = std::min(now.seconds * speed, map_distance(at, next));

        MissionMarkerTracker tracker;
        const std::optional<MapPoint> mark = map.mark;
        const Screen event = Hands::act_until(
            m_tools, events(),
            [&](ProControllerContext& context){
                if (std::abs(now.turned) >= 3){
                    const Milliseconds time((int)std::min(std::abs(now.turned) / m_turn_rate, 5000.));
                    pbf_move_right_joystick(context, {now.turned < 0 ? -1. : +1., 0}, time, 0ms);
                }
                context.wait_for_all_requests();
                const Button dash = riding ? BUTTON_B : BUTTON_NONE;
                if (!riding){
                    //  (The left stick pressed in: running.)
                    pbf_controller_state(context, BUTTON_LCLICK, DPAD_NONE, {0, +1}, {0, 0}, 120ms);
                }
                const WallClock start = current_time();
                size_t piece = 0;
                while (true){
                    const double gone = std::chrono::duration<double>(current_time() - start).count();
                    if (gone >= now.seconds){
                        break;
                    }
                    //  The mark in the world is a compass: the map says in which
                    //  direction it has to be.
                    double correct = 0;
                    MissionMarkerTracker::Sight sight;
                    if (mark && tracker.get(sight)){
                        const double part = std::min(gone / now.seconds, 1.);
                        const MapPoint here{
                            now.from.x + (next.x - now.from.x) * now.length / map_distance(now.from, next) * part,
                            now.from.y + (next.y - now.from.y) * now.length / map_distance(now.from, next) * part,
                        };
                        if (map_distance(here, *mark) > 15){
                            const double wanted = map_turn(map_direction(now.from, next), map_direction(here, *mark));
                            correct = (sight.x - 0.5) * VIEW - wanted;
                            now.guided = true;
                        }
                    }
                    Milliseconds left = 400ms;
                    if (std::abs(correct) > 5 && std::abs(correct) < 90){
                        const Milliseconds push((int)std::min(std::abs(correct) / m_turn_rate * 0.7, 350.));
                        pbf_controller_state(context, dash, DPAD_NONE, {0, +1}, {correct < 0 ? -1. : +1., 0}, push);
                        left -= push;
                    }
                    //  A picks up what lies on the way: Poke Balls are made of it.
                    piece++;
                    if (piece % 3 == 0 && left > 200ms && !m_map.village){
                        pbf_controller_state(context, BUTTON_A, DPAD_NONE, {0, +1}, {0, 0}, 80ms);
                        left -= 80ms;
                    }
                    pbf_controller_state(context, dash, DPAD_NONE, {0, +1}, {0, 0}, left);
                    context.wait_for_all_requests();
                }
            },
            &tracker
        );
        m_context.wait_for_all_requests();
        if (event != Screen::OTHER){
            return Way::EVENT;
        }
        leg = now;
    }
    trouble("This way takes too long.");
    return Way::STUCK;
}


bool StoryConsole::find_mark(MissionMarkerTracker& tracker, Screen& event){
    bool found = false;
    event = Hands::act_until(
        m_tools, events(),
        [&](ProControllerContext& context){
            MissionMarkerTracker::Sight sight;
            context.wait_for(500ms);
            for (size_t c = 0; c <= 9; c++){
                if (tracker.get(sight)){
                    found = true;
                    return;
                }
                pbf_move_right_joystick(context, {+1, 0}, Milliseconds((int)(40 / m_turn_rate)), 0ms);
                context.wait_for_all_requests();
                context.wait_for(400ms);
            }
        },
        &tracker
    );
    return found;
}

StoryConsole::Way StoryConsole::go_to_mark(){
    for (size_t tries = 0; tries < 7; tries++){
        MissionMarkerTracker tracker;
        Screen event = Screen::OTHER;
        if (!find_mark(tracker, event)){
            if (event != Screen::OTHER){
                return Way::EVENT;
            }
            log("The mark of the mission is not in sight.");
            if (tries >= 2){
                return Way::STUCK;
            }
            pbf_move_left_joystick(m_context, {0, +1}, 1500ms, 0ms);
            continue;
        }

        bool reached = false;
        event = Hands::act_until(
            m_tools, events(),
            [&](ProControllerContext& context){
                WallClock seen = current_time();
                WallClock nearer = current_time();
                double best = 1e9;
                double last = -1;
                const WallClock end = current_time() + 90s;
                while (current_time() < end){
                    MissionMarkerTracker::Sight sight;
                    double correct = 0;
                    if (tracker.get(sight)){
                        seen = current_time();
                        correct = (sight.x - 0.5) * VIEW;
                        if (sight.distance >= 0){
                            last = sight.distance;
                            if (last <= 3){
                                reached = true;
                                return;
                            }
                            if (last < best - 1){
                                best = last;
                                nearer = current_time();
                            }
                        }
                    }else if (current_time() - seen > 2500ms){
                        reached = last >= 0 && last <= 8;
                        return;
                    }
                    if (current_time() - nearer > 6s){
                        //  (Close by, a table or a fence is in the way: A may do.)
                        reached = last >= 0 && last <= 5;
                        return;
                    }
                    Milliseconds left = 300ms;
                    if (std::abs(correct) > 3){
                        const Milliseconds push((int)std::min(std::abs(correct) / m_turn_rate * 0.8, 280.));
                        pbf_controller_state(context, BUTTON_NONE, DPAD_NONE, {0, +1}, {correct < 0 ? -1. : +1., 0}, push);
                        left -= push;
                    }
                    pbf_controller_state(context, BUTTON_NONE, DPAD_NONE, {0, +1}, {0, 0}, left);
                    context.wait_for_all_requests();
                }
            },
            &tracker
        );
        m_context.wait_for_all_requests();
        if (event != Screen::OTHER){
            return Way::EVENT;
        }
        if (reached){
            get_off();
            for (size_t c = 0; c < 4; c++){
                pbf_press_button(m_context, BUTTON_A, 160ms, 900ms);
                if (Hands::current_screen(m_tools) != Screen::WORLD){
                    return Way::EVENT;
                }
                pbf_move_left_joystick(m_context, {0, +1}, 250ms, 100ms);
            }
            return Way::THERE;
        }
        //  Around what is in the way, a little farther each time.
        const double side = tries % 2 == 0 ? 75 : -75;
        turn(side);
        pbf_move_left_joystick(m_context, {0, +1}, Milliseconds(1500 + 500 * (int)tries), 0ms);
        turn(-side);
        m_context.wait_for_all_requests();
    }
    return Way::STUCK;
}


//
//  From one part of Hisui to another.
//

//  With the map of the regions on the screen, that the guard at the gate opens.
bool StoryConsole::choose_region(Area area, const char* travel){
    const MapRegion region = region_of_area(area);
    const DpadPosition direction = region < MapRegion::HIGHLANDS ? DPAD_RIGHT : DPAD_LEFT;
    for (size_t c = 0; c < 10; c++){
        const MapRegion now = detect_selected_region(m_env.console, m_context);
        if (now == region){
            size_t slot = 0;
            if (travel != nullptr){
                const TravelLocation& location = travel_location(travel);
                slot = location.region == region && location.warp_sub_slot == 0 && m_no_travel.count(travel) == 0 ? location.warp_slot : 0;
            }
            if (slot > 0){
                pbf_press_button(m_context, BUTTON_A, 160ms, 840ms);
                for (size_t down = 0; down < slot; down++){
                    pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 240ms);
                }
            }
            try{
                mash_A_to_change_region(m_env, m_env.console, m_context);
                return true;
            }catch (OperationFailedException&){
                trouble("The journey did not begin.");
                return false;
            }
        }
        if (now == MapRegion::NONE && c >= 2){
            break;
        }
        pbf_press_dpad(m_context, direction, 160ms, 340ms);
        m_context.wait_for_all_requests();
    }
    trouble("This map does not lead there.");
    return false;
}

bool StoryConsole::hop(const char* travel){
    const TravelLocation& location = travel_location(travel);
    for (size_t tries = 0; tries < 3; tries++){
        pbf_press_button(m_context, BUTTON_MINUS, 200ms, 300ms);
        if (Hands::wait_for_screen(m_tools, 5000ms, {Screen::MAP}) != Screen::MAP){
            if (Hands::current_screen(m_tools) != Screen::WORLD){
                return false;
            }
            continue;
        }
        m_context.wait_for(500ms);
        pbf_press_button(m_context, BUTTON_X, 160ms, 240ms);
        ButtonDetector list(
            m_env.console.logger(), m_env.console.overlay(), ButtonType::ButtonA, {0.55, 0.40, 0.20, 0.40},
            std::chrono::milliseconds(200), true
        );
        m_context.wait_for_all_requests();
        if (wait_until(m_env.console, m_context, 3s, {list}) == 0){
            m_context.wait_for(400ms);
            for (size_t c = 0; c < location.warp_slot; c++){
                pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 240ms);
            }
            for (size_t c = 0; c < location.warp_sub_slot; c++){
                pbf_press_dpad(m_context, location.reverse_sub_menu_direction ? DPAD_UP : DPAD_DOWN, 160ms, 240ms);
            }
            pbf_mash_button(m_context, BUTTON_A, 1000ms);
            BlackScreenOverWatcher black(COLOR_RED, {0.1, 0.1, 0.8, 0.6});
            m_context.wait_for_all_requests();
            const bool left = wait_until(m_env.console, m_context, 20s, {black}) == 0;
            const bool there = Hands::wait_for_screen(m_tools, 30s, {Screen::WORLD}) == Screen::WORLD;
            m_context.wait_for(1000ms);
            if (left && there){
                tell(std::string("Travelled to ") + location.display + ".");
            }
            return left && there;
        }
        //  Not while something attacks.
        pbf_mash_button(m_context, BUTTON_B, 1200ms);
        pbf_controller_state(m_context, BUTTON_LCLICK, DPAD_NONE, {0, +1}, {0, 0}, 120ms);
        pbf_move_left_joystick(m_context, {0, +1}, 6000ms, 0ms);
        m_context.wait_for_all_requests();
    }
    return false;
}

void StoryConsole::hop_near(const MapPoint& to){
    if (!m_map.arrow || m_map.region < 0){
        return;
    }
    const double now = map_distance(m_map.arrow->at, to);
    const Place* best = nullptr;
    double least = now - 120;
    for (const Place& place : AutoStoryData::all_places()){
        if (place.travel == nullptr || region_index(place.area) != m_map.region || m_no_travel.count(place.travel) != 0){
            continue;
        }
        const double distance = map_distance(place.at, to);
        if (distance < least && first_segment_of(place.id) < m_place.segment){
            least = distance;
            best = &place;
        }
    }
    if (best == nullptr || !hop(best->travel)){
        return;
    }
    const int region = m_map.region;
    const std::optional<MapPoint> mark = m_map.mark;
    const MapSight map = read_map(false);
    m_map.arrow = map.arrow;
    m_map.mark = map.mark ? map.mark : mark;
    m_map.region = map.region < 0 ? region : map.region;
    if (map.arrow && map_distance(map.arrow->at, best->at) > 60){
        log(std::string("The list of the game does not have it there: ") + best->name);
        m_no_travel.insert(best->travel);
    }
}

StoryEnd StoryConsole::to_village(std::string* said){
    tell("Back to Jubilife Village.");
    m_answers.to_village = true;
    const PlayResult result = Hands::first_camp(m_tools, *m_reader, m_map.region, Hands::Then::VILLAGE, TimeOfDay::NONE);
    log(result.text);
    const Talk after = talk();
    if (said != nullptr){
        *said = result.text + "\n" + after.said;
    }
    m_map = read_map(true);
    if (after.lost){
        return StoryEnd::LOST;
    }
    return m_map.village ? StoryEnd::DONE : StoryEnd::AGAIN;
}

StoryEnd StoryConsole::go_to_area(Area area, const char* travel){
    if (!m_map.open){
        //  Nothing was looked at yet: the run began at this step.
        m_map = read_map(false);
    }
    if (area == Area::VILLAGE){
        return m_map.village ? StoryEnd::DONE : to_village();
    }
    const int region = region_index(area);
    if (region >= 0 && m_map.region == region){
        return StoryEnd::DONE;
    }
    if (!m_map.village){
        const StoryEnd end = to_village();
        if (end != StoryEnd::DONE){
            return end;
        }
    }
    tell(std::string("To the ") + AutoStoryData::area_name(area) + ".");
    //  The guard stands at the front gate, behind the one who comes from there.
    bool at_gate = m_map.arrow && map_distance(m_map.arrow->at, FRONT_GATE) < 45;
    for (size_t tries = 0; tries < 4; tries++){
        bool back_to_it = at_gate || hop("village-frontgate");
        if (!back_to_it){
            m_map = read_map(false);
            if (walk_to(m_map.mark.value_or(FRONT_GATE), 10, 120s) == Way::EVENT && talk().lost){
                return StoryEnd::LOST;
            }
        }
        at_gate = false;
        pbf_move_left_joystick(m_context, {0, back_to_it ? -1. : +1.}, 1600ms, 0ms);
        m_context.wait_for_all_requests();
        //  (This map can come without the gauge of the zoom, by which the readers
        //  tell a map from other pages.)
        MapDetector map;
        const int came = run_until<ProControllerContext>(
            m_env.console, m_context,
            [](ProControllerContext& context){
                for (size_t c = 0; c < 10; c++){
                    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
                }
            },
            {{map}}
        );
        m_context.wait_for(500ms);
        if (came == 0 && choose_region(area, travel)){
            const Talk after = talk();
            m_map = read_map(true);
            return after.lost ? StoryEnd::LOST : StoryEnd::DONE;
        }
        talk();
    }
    return StoryEnd::AGAIN;
}

StoryEnd StoryConsole::go_to_place(const Place& place){
    const StoryEnd end = go_to_area(place.area, place.travel);
    if (end != StoryEnd::DONE || place.at.x == 0){
        return end;
    }
    if (m_map.arrow && map_distance(m_map.arrow->at, place.at) <= 25){
        return StoryEnd::DONE;
    }
    tell(std::string("To ") + place.name + ".");
    for (size_t tries = 0; tries < 6; tries++){
        hop_near(place.at);
        switch (walk_to(place.at, 20, std::chrono::minutes(8))){
        case Way::THERE:
            return StoryEnd::DONE;
        case Way::EVENT:
            if (talk().lost){
                return StoryEnd::LOST;
            }
            break;
        case Way::STUCK:
            if (tries >= 2){
                return StoryEnd::AGAIN;
            }
            break;
        }
    }
    return StoryEnd::AGAIN;
}

StoryEnd StoryConsole::travel(const Step& step){
    return go_to_place(AutoStoryData::place_of(step.place));
}


//
//  The steps of the story.
//

StoryEnd StoryConsole::do_at_mark(const Step& step, const std::function<bool()>& menu){
    const Place* place = *step.place == '\0' ? nullptr : &AutoStoryData::place_of(step.place);
    m_answers.to_village = place != nullptr && place->area == Area::VILLAGE;
    tell(step.label);
    size_t stuck = 0;
    for (size_t room = 0; room < 10; room++){
        if (room > 0){
            pbf_move_left_joystick(m_context, {0, +1}, 200ms, 200ms);
            m_map = read_map(false);
        }
        if (!m_map.mark && place != nullptr && (m_map.village || m_map.region >= 0)){
            //  Nothing to go by here: to where the story says it is.
            const StoryEnd end = place->area == Area::VILLAGE ? go_to_area(place->area, nullptr) : go_to_place(*place);
            if (end == StoryEnd::LOST){
                return end;
            }
            if (!m_map.mark){
                m_map = read_map(false);
            }
        }
        if (m_map.mark && m_map.arrow && map_distance(m_map.arrow->at, *m_map.mark) > 14){
            const MapPoint mark = *m_map.mark;
            hop_near(mark);
            if (walk_to(mark, 12, std::chrono::minutes(9)) == Way::EVENT){
                const Talk said = talk(menu);
                if (said.lost){
                    return StoryEnd::LOST;
                }
                if (said.events > 0){
                    return StoryEnd::DONE;
                }
                continue;
            }
        }
        const Way way = go_to_mark();
        const Talk said = talk(menu);
        if (said.lost){
            return StoryEnd::LOST;
        }
        if (said.events > 0){
            return StoryEnd::DONE;
        }
        if (way == Way::STUCK){
            stuck++;
            if (stuck >= 2){
                break;
            }
        }
    }
    return StoryEnd::AGAIN;
}

StoryEnd StoryConsole::follow(const Step& step){
    return do_at_mark(step, nullptr);
}

StoryEnd StoryConsole::choose_starter(const Step& step){
    tell("The first partner: " + m_options.starter + ".");
    //  In front of the player: Cyndaquil at the left, Rowlet in the middle,
    //  Oshawott at the right. A small step to it, and A.
    const double side = m_options.starter == "Cyndaquil" ? -1 : m_options.starter == "Oshawott" ? +1 : 0;
    const std::string wanted = Arceus::letters_of(m_options.starter);
    for (size_t tries = 0; tries < 10; tries++){
        if (side != 0){
            pbf_move_left_joystick(m_context, {side, 0.35}, Milliseconds(tries == 0 ? 450 : 250), 200ms);
        }else if (tries > 0){
            pbf_move_left_joystick(m_context, {0, +1}, 250ms, 200ms);
        }
        pbf_press_button(m_context, BUTTON_A, 160ms, 1200ms);
        std::string said;
        //  What it is comes first, then the question.
        for (size_t texts = 0; texts < 8; texts++){
            const Screen screen = Hands::wait_for_screen(m_tools, 3s, {});
            if (screen == Screen::TEXT){
                said += Hands::dialog(m_tools, *m_reader) + "\n";
                if (!Hands::question_came(m_tools)){
                    pbf_press_button(m_context, BUTTON_B, 160ms, 500ms);
                }
                continue;
            }
            if (screen != Screen::QUESTION){
                break;
            }
            m_context.wait_for(400ms);
            said += Hands::dialog(m_tools, *m_reader) + "\n";
            const bool right = Arceus::letters_of(said).find(wanted) != std::string::npos;
            log("\"" + said + "\": " + (right ? "yes" : "no"));
            if (!right){
                pbf_press_button(m_context, BUTTON_B, 160ms, 1000ms);
                break;
            }
            pbf_press_button(m_context, BUTTON_A, 160ms, 1500ms);
            talk();
            return StoryEnd::DONE;
        }
        talk();
    }
    trouble(std::string("Not found among the three: ") + step.label);
    return StoryEnd::AGAIN;
}


//  At the workbench: Poke Balls are the first in the list.
bool StoryConsole::craft_menu(){
    m_context.wait_for(800ms);
    pbf_press_button(m_context, BUTTON_A, 160ms, 740ms);
    //  From 1 down is as many as there can be.
    pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 540ms);
    pbf_press_button(m_context, BUTTON_A, 160ms, 1500ms);
    pbf_press_button(m_context, BUTTON_B, 160ms, 1000ms);
    m_context.wait_for_all_requests();
    return true;
}
//  The fourth page has the uniform, the fifth the sandals. "Would you like to go
//  with this outfit?" is answered as any question.
bool StoryConsole::mirror_menu(){
    m_context.wait_for(1500ms);
    for (size_t c = 0; c < 3; c++){
        pbf_press_button(m_context, BUTTON_R, 160ms, 540ms);
    }
    pbf_press_button(m_context, BUTTON_A, 160ms, 840ms);
    pbf_press_button(m_context, BUTTON_R, 160ms, 540ms);
    pbf_press_button(m_context, BUTTON_A, 160ms, 840ms);
    pbf_press_button(m_context, BUTTON_B, 160ms, 1200ms);
    pbf_press_button(m_context, BUTTON_A, 160ms, 1200ms);
    m_context.wait_for_all_requests();
    return true;
}

StoryEnd StoryConsole::special(const Step& step){
    const std::string what = step.text;
    if (what == "MIRROR"){
        return do_at_mark(step, [this]{ return mirror_menu(); });
    }
    if (what == "CRAFT"){
        return do_at_mark(step, [this]{ return craft_menu(); });
    }
    if (what == "TEMPLE"){
        fail(
            "The doors of Snowpoint Temple are for you: Rock, Steel, Ice; then Ice, Rock, Steel, Rock, Ice; then Steel, Ice, Rock, "
            "Ice, Steel, Rock. Save behind the last one, and press Start: the story goes on from there.", false
        );
    }
    if (what == "AZELF"){
        //  Azelf goes from place to place, and things are thrown at it as at a
        //  noble.
        return noble(step);
    }
    if (what == "DRAGON"){
        for (size_t tries = 0; tries < 4; tries++){
            const Screen screen = Hands::wait_for_screen(m_tools, 3s, {});
            if (screen != Screen::BATTLE){
                const StoryEnd end = do_at_mark(step, nullptr);
                if (end == StoryEnd::LOST){
                    return end;
                }
                continue;
            }
            for (const char* ball : {"ultra-ball", "great-ball", "poke-ball"}){
                if (Hands::current_screen(m_tools) == Screen::BATTLE){
                    log(Hands::catch_pokemon(m_tools, *m_reader, ball, 20).text);
                }
            }
            if (talk().lost){
                return StoryEnd::LOST;
            }
            return StoryEnd::DONE;
        }
        return StoryEnd::AGAIN;
    }
    if (what == "CREDITS"){
        //  The Origin Ball is in the hand: aim, and throw.
        for (size_t c = 0; c < 4; c++){
            pbf_press_button(m_context, BUTTON_ZL, 600ms, 0ms);
            pbf_press_button(m_context, BUTTON_ZL | BUTTON_ZR, 400ms, 0ms);
            pbf_press_button(m_context, BUTTON_ZL, 400ms, 1000ms);
            m_context.wait_for_all_requests();
            if (Hands::current_screen(m_tools) != Screen::WORLD){
                break;
            }
        }
        tell("The end of the story, and its credits.");
        talk();
        return StoryEnd::DONE;
    }
    //  The rest is told and asked at the mark: the clans, the lakes, the ice.
    return do_at_mark(step, nullptr);
}

StoryEnd StoryConsole::noble(const Step& step){
    const auto choose = [this]() -> size_t{
        m_context.wait_for_all_requests();
        const VideoSnapshot snapshot = m_env.console.video().snapshot();
        return snapshot ? best_move(read_battle(snapshot, m_options.language)) : 0;
    };
    for (size_t round = 0; round < 5; round++){
        if (Hands::current_screen(m_tools) == Screen::WORLD){
            bool item = false;
            const std::string hand = Arceus::letters_of(Hands::in_hand(m_tools, *m_reader, item));
            if (item && hand.find("balm") != std::string::npos){
                tell(std::string("The battle: ") + step.label);
                const PlayResult result = Hands::fight_noble(m_tools, *m_reader, choose, 4);
                log(result.text);
                count(StoryCount::BATTLE);
                if (knocked_out(result)){
                    //  "Admit defeat" is the last answer: to come back stronger.
                    const Screen screen = Hands::wait_for_screen(m_tools, 10s, {Screen::QUESTION});
                    if (screen == Screen::QUESTION){
                        pbf_press_dpad(m_context, DPAD_UP, 160ms, 440ms);
                        pbf_press_button(m_context, BUTTON_A, 160ms, 1000ms);
                    }
                    talk();
                    count(StoryCount::LOSS);
                    return StoryEnd::LOST;
                }
                talk();
                if (!result.is_error){
                    return StoryEnd::DONE;
                }
                continue;
            }
        }
        const StoryEnd end = do_at_mark(step, nullptr);
        if (end == StoryEnd::LOST){
            return end;
        }
        if (round > 0){
            const MapSight map = read_map(true);
            if (map.open && !AutoStoryData::says_words(map.objective, step.when)){
                m_map = map;
                return StoryEnd::DONE;
            }
        }
    }
    return StoryEnd::AGAIN;
}


//
//  Wild Pokemon.
//

std::string StoryConsole::look_for(const std::string& wanted, const std::optional<MapPoint>& middle, size_t looks, bool& event){
    const std::string letters = Arceus::letters_of(wanted);
    event = false;
    for (size_t c = 0; c < looks; c++){
        if (Hands::current_screen(m_tools) != Screen::WORLD){
            event = true;
            return "";
        }
        const std::string who = Hands::locked_on(m_tools, *m_reader);
        if (!who.empty() && (letters.empty() || Arceus::letters_of(who).find(letters) != std::string::npos)){
            return who;
        }
        turn(who.empty() ? 55 : 80);
        if (c % 6 == 5){
            pbf_move_left_joystick(m_context, {0, +1}, 3500ms, 0ms);
            m_context.wait_for_all_requests();
        }
        if (c % 12 == 11 && middle){
            const MapSight map = read_map(false);
            if (map.arrow && map_distance(map.arrow->at, *middle) > 45 && walk_to(*middle, 20, 120s) == Way::EVENT){
                event = true;
                return "";
            }
        }
    }
    event = Hands::current_screen(m_tools) != Screen::WORLD;
    return "";
}

StoryEnd StoryConsole::catch_pokemon(const Step& step){
    tell(step.label);
    m_answers.to_village = false;
    std::optional<MapPoint> middle = m_map.mark;
    if (!middle && *step.place != '\0'){
        const Place& place = AutoStoryData::place_of(step.place);
        const StoryEnd end = go_to_place(place);
        if (end == StoryEnd::LOST){
            return end;
        }
        if (place.at.x != 0){
            middle = place.at;
        }
    }
    if (middle && m_map.arrow && map_distance(m_map.arrow->at, *middle) > 30 && walk_to(*middle, 20, 360s) == Way::EVENT){
        const Talk said = talk();
        if (said.lost){
            return StoryEnd::LOST;
        }
    }
    int caught = 0;
    static const char* const BALLS[] = {"poke-ball", "great-ball", "feather-ball", "heavy-ball", "ultra-ball"};
    size_t ball = 0;
    for (size_t tries = 0; tries < 14 && caught < std::max(step.number, 1);){
        bool event = false;
        const std::string who = look_for(step.text, middle, 24, event);
        if (event){
            const Talk said = talk();
            if (said.lost){
                return StoryEnd::LOST;
            }
            continue;
        }
        tries++;
        if (who.empty()){
            continue;
        }
        get_off();
        PlayResult result = Hands::catch_pokemon(m_tools, *m_reader, BALLS[ball], 4);
        log(result.text);
        if (result.is_error && result.text.find("There is no \"") != std::string::npos){
            ball++;
            if (ball >= 5){
                fail("There are no balls to throw. Get some, save, and press Start.", false);
            }
            continue;
        }
        if (Hands::wait_for_screen(m_tools, 1500ms, {Screen::BATTLE}) == Screen::BATTLE){
            result = Hands::catch_pokemon(m_tools, *m_reader, BALLS[ball], 5);
            log(result.text);
        }
        const Talk said = talk();
        if (said.lost){
            return StoryEnd::LOST;
        }
        if (!result.is_error){
            caught++;
            m_caught[pokemon_in_text(who)]++;
            AIPlaysAll::Collection::names_registered("PokemonLA", {pokemon_in_text(who)});
            count(StoryCount::CATCH);
        }
    }
    return caught > 0 ? StoryEnd::DONE : StoryEnd::AGAIN;
}

int StoryConsole::own_level(){
    if (!Hands::take_in_hand(m_tools, *m_reader, false, "")){
        return 0;
    }
    const int level = number_in(read(HAND_LEVEL.x, HAND_LEVEL.y, HAND_LEVEL.width, HAND_LEVEL.height));
    return level <= 100 ? level : 0;
}

StoryEnd StoryConsole::wild_battle(const Place& place){
    bool event = false;
    const std::string who = look_for("", place.at, 24, event);
    if (!event){
        if (who.empty()){
            return StoryEnd::AGAIN;
        }
        get_off();
        const PlayResult result = Hands::start_battle(m_tools, *m_reader, "");
        if (result.is_error){
            log(result.text);
            return Hands::current_screen(m_tools) == Screen::WORLD || !talk().lost ? StoryEnd::AGAIN : StoryEnd::LOST;
        }
    }
    return talk().lost ? StoryEnd::LOST : StoryEnd::DONE;
}

StoryEnd StoryConsole::rest_at(const Place& place, TimeOfDay time){
    tell("A rest in the tent.");
    const StoryEnd end = go_to_area(place.area, place.travel);
    if (end != StoryEnd::DONE){
        return end;
    }
    bool rested = false;
    Camp camp = Camp::FIELDLANDS_FIELDLANDS;
    if (camp_of(place.id, camp) && place.travel != nullptr && m_no_travel.count(place.travel) == 0 && hop(place.travel)){
        try{
            change_time_of_day_at_tent(m_env.console, m_context, time, camp);
            rested = true;
        }catch (OperationFailedException&){
            trouble("No tent there.");
            m_no_travel.insert(place.travel);
        }
    }
    if (!rested){
        const PlayResult result = Hands::first_camp(m_tools, *m_reader, m_map.region, Hands::Then::REST, time);
        log(result.text);
        rested = !result.is_error;
    }
    const Talk said = talk();
    if (rested){
        m_battles_since_rest = 0;
        m_fainted = 0;
    }
    m_map = read_map(false);
    return said.lost ? StoryEnd::LOST : rested ? StoryEnd::DONE : StoryEnd::AGAIN;
}
StoryEnd StoryConsole::rest(const Step& step){
    return rest_at(
        AutoStoryData::place_of(step.place),
        std::string(step.text) == "NIGHT" ? TimeOfDay::MIDNIGHT : TimeOfDay::NONE
    );
}

StoryEnd StoryConsole::train(const Step& step, int level){
    const Place& place = AutoStoryData::place_of(step.place);
    size_t unread = 0;
    size_t nothing = 0;
    size_t lost = 0;
    for (size_t battles = 0; battles < 250; battles++){
        const int now = own_level();
        if (now > 0){
            m_level = now;
            unread = 0;
        }else{
            unread++;
        }
        if (m_level >= level){
            log("Level " + std::to_string(m_level) + ": enough.");
            return StoryEnd::DONE;
        }
        if (unread >= 25){
            trouble("The level cannot be read: on with the story.");
            return StoryEnd::DONE;
        }
        tell("Training: level " + std::to_string(m_level) + " of " + std::to_string(level) + ".");
        if (m_battles_since_rest >= 5 || m_fainted > 0){
            if (rest_at(place, TimeOfDay::NONE) == StoryEnd::AGAIN){
                nothing++;
            }
        }
        if (go_to_area(place.area, place.travel) != StoryEnd::DONE){
            nothing++;
        }
        switch (wild_battle(place)){
        case StoryEnd::DONE:
            nothing = 0;
            break;
        case StoryEnd::LOST:
            lost++;
            m_fainted++;
            break;
        case StoryEnd::AGAIN:
            nothing++;
            break;
        }
        if (nothing >= 8 || lost >= 6){
            return StoryEnd::AGAIN;
        }
    }
    return StoryEnd::AGAIN;
}

StoryEnd StoryConsole::research(const Step& step, bool& ready){
    ready = false;
    const Place& place = AutoStoryData::place_of(step.place);
    tell(step.label);
    StoryEnd end = go_to_place(place);
    if (end != StoryEnd::DONE){
        return end;
    }
    for (size_t round = 0; round < 14; round++){
        if (m_battles_since_rest >= 5 || m_fainted > 0){
            end = rest_at(place, TimeOfDay::NONE);
            if (end == StoryEnd::LOST){
                return end;
            }
        }
        bool event = false;
        const std::string who = look_for("", place.at, 24, event);
        if (event){
            if (talk().lost){
                m_fainted++;
            }
            continue;
        }
        if (who.empty()){
            continue;
        }
        get_off();
        //  A kind that is new, or caught only a few times, gives the most points.
        size_t& caught = m_caught[pokemon_in_text(who)];
        if (caught < 5){
            const PlayResult result = Hands::catch_pokemon(m_tools, *m_reader, "poke-ball", 3);
            log(result.text);
            caught++;
            if (!result.is_error){
                count(StoryCount::CATCH);
            }
        }else{
            log(Hands::start_battle(m_tools, *m_reader, "").text);
        }
        if (talk().lost){
            m_fainted++;
        }
    }
    std::string said;
    end = to_village(&said);
    ready = AutoStoryData::says_words(said + "\n" + m_map.objective, "cyllene|enough+points|next+rank");
    return end;
}

StoryEnd StoryConsole::balls(const Step& step){
    if (!Hands::take_in_hand(m_tools, *m_reader, true, "poke-ball")){
        fail("There are no Poke Balls for what comes next. Get about " + std::to_string(step.number) + ", save, and press Start.", false);
    }
    const int number = number_in(read(HAND_COUNT.x, HAND_COUNT.y, HAND_COUNT.width, HAND_COUNT.height));
    log("Poke Balls: " + std::to_string(number) + " (best " + std::to_string(step.number) + " or more).");
    return StoryEnd::DONE;
}

void StoryConsole::save(){
    for (size_t c = 0; c < 4; c++){
        talk();
        if (save_game_from_overworld(m_env, m_env.console, m_context)){
            tell("Saved.");
            return;
        }
        //  Not in the air, in the water, or while something attacks.
        pbf_mash_button(m_context, BUTTON_B, 1000ms);
        pbf_move_left_joystick(m_context, {0, +1}, 4000ms, 1000ms);
        m_context.wait_for_all_requests();
    }
    fail("The game does not let the player save here.", false);
}


}
}
}
