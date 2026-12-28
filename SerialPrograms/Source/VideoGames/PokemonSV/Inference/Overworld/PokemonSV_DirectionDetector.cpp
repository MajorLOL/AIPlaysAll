/*  Direction Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <array>
#include <cmath>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Kernels/Waterfill/Kernels_Waterfill_Types.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Tools/DebugDumper.h"
#include "CommonTools/Images/WaterfillUtilities.h"
#include "CommonTools/ImageMatch/WaterfillTemplateMatcher.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "PokemonSV_DirectionDetector.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


class DirectionMatcher : public ImageMatch::WaterfillTemplateMatcher{
public:
    
    DirectionMatcher() : WaterfillTemplateMatcher(
        "PokemonSV/Map/DirectionIcon-Template.png", Color(0, 100, 30), Color(50, 230, 85), 50
    ){
        m_aspect_ratio_lower = 0.8;
        m_aspect_ratio_upper = 1.2;
        m_area_ratio_lower = 0.8;
        m_area_ratio_upper = 1.2;

    }

    static const ImageMatch::WaterfillTemplateMatcher& instance(){
        static DirectionMatcher matcher;
        return matcher;
    }
};


DirectionDetector::~DirectionDetector() = default;

DirectionDetector::DirectionDetector(Color color, const ImageFloatBox& box)
    : m_color(color)
    , m_minimap_box(box)
{}


bool DirectionDetector::detect_north(Logger& logger, const ImageViewRGB32& screen) const{
    std::pair<double, double> north_location = locate_north(logger, screen);

    return !(north_location.first == 0 && north_location.second == 0);
}


std::pair<double, double> DirectionDetector::locate_north(Logger& logger, const ImageViewRGB32& screen) const{
    assert_16_9_720p_min(logger, screen);

    const std::vector<std::pair<uint32_t, uint32_t>> filters = {
        {combine_rgb(0, 100, 0), combine_rgb(50, 230, 80)},

    };

    const double min_object_size = 50.0;
    const double rmsd_threshold = 60.0;

    const double screen_rel_size = (screen.height() / 1080.0);
    const size_t min_size = size_t(screen_rel_size * screen_rel_size * min_object_size);

    std::pair<double, double> north_location(0, 0);
    OverworldDetector detector;
    std::pair<double, double> zero_coord = detector.locate_ball(screen, true); // 0.9061, 0.8328
    if (zero_coord.first > 0.91 || zero_coord.first < 0.90 || 
        zero_coord.second > 0.84 || zero_coord.second < 0.82)
    {
        logger.log("Unable to locate the overworld radar ball, falling back on hard coded location.", COLOR_ORANGE);
        zero_coord.first = 0.9061;
        zero_coord.second = 0.8328;
        // throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unable to locate the overworld radar ball.");
    }

    ImagePixelBox pixel_search_area = floatbox_to_pixelbox(screen.width(), screen.height(), m_minimap_box);
    match_template_by_waterfill(
        screen.size(),
        extract_box_reference(screen, m_minimap_box), 
        DirectionMatcher::instance(),
        filters,
        {min_size, SIZE_MAX},
        rmsd_threshold,
        [&](Kernels::Waterfill::WaterfillObject& object) -> bool {
            
            // relative coord wrt upper left corner
            double x1 = (object.center_of_gravity_x() + pixel_search_area.min_x) / (double)screen.width();
            double y1 = (object.center_of_gravity_y() + pixel_search_area.min_y) / (double)screen.height();
            // relative coord wrt minimap radar
            double x2 = x1 - zero_coord.first;
            double y2 = zero_coord.second - y1; // subtract y from zero_coord since I want north to be positive
            // absolute coord wrt minimap radar, scaled to screen size
            double x3 = x2 * (double)screen.width() / screen_rel_size;
            double y3 = y2 * (double)screen.height() / screen_rel_size;

            double hypotenuse = std::hypot(x3, y3);
            // std::cout << "hypotenuse: " << std::to_string(hypotenuse) << std::endl;
            if (hypotenuse < 135 || hypotenuse > 155){
                return false;
            }
            north_location = std::make_pair(x3, y3);
            return true;
        }
    );

    // std::cout << "north location: " << std::to_string(north_location.first) << ", " << std::to_string(north_location.second) << std::endl;

    return north_location;
}


namespace{

enum class RingColor{ NONE, EAST, SOUTH, WEST };

RingColor ring_color(uint32_t pixel){
    const int r = (pixel >> 16) & 0xff;
    const int g = (pixel >> 8) & 0xff;
    const int b = pixel & 0xff;
    if (g > 170 && b > 170 && r < 120){
        return RingColor::EAST;
    }
    if (r > 180 && r - g > 50 && r - b > 50){
        return RingColor::SOUTH;
    }
    if (r > 190 && g > 190 && b < 140){
        return RingColor::WEST;
    }
    return RingColor::NONE;
}

double wrap_to_circle(double radians){
    radians = std::fmod(radians, 2 * PI);
    return radians < 0 ? radians + 2 * PI : radians;
}

//  From -pi to pi.
double angle_between(double from, double to){
    const double diff = wrap_to_circle(to - from);
    return diff > PI ? diff - 2 * PI : diff;
}

}

double DirectionDetector::direction_from_ring(const ImageViewRGB32& screen){
    //  The ring lies at a fixed place around the radar ball. Each of its four parts is 60 degrees long
    //  and has its middle at its point of the compass.
    const double CENTER_X = 0.9061 * screen.width();
    const double CENTER_Y = 0.8328 * screen.height();
    const double SCALE = screen.height() / 1080.0;
    const std::array<double, 3> RADII{134.5, 136, 137.5};
    const int STEPS = 1440;     //  A quarter of a degree.
    const int PART = STEPS / 6;
    const double STEP = 2 * PI / STEPS;

    std::vector<RingColor> ring(STEPS, RingColor::NONE);
    for (int c = 0; c < STEPS; c++){
        std::array<int, 4> votes{};
        for (double radius : RADII){
            const double x = CENTER_X + radius * SCALE * std::sin(c * STEP);
            const double y = CENTER_Y - radius * SCALE * std::cos(c * STEP);
            if (x < 0 || y < 0 || x + 0.5 >= (double)screen.width() || y + 0.5 >= (double)screen.height()){
                return -1;
            }
            votes[(size_t)ring_color(screen.pixel((size_t)(x + 0.5), (size_t)(y + 0.5)))]++;
        }
        for (RingColor color : {RingColor::EAST, RingColor::SOUTH, RingColor::WEST}){
            if (votes[(size_t)color] >= 2){
                ring[c] = color;
            }
        }
    }

    //  The longest piece of each color, over small gaps. A part that something lies over is too short: it counts
    //  only when it is seen whole, since the middle of a piece of it is not its point of the compass.
    std::vector<double> norths;
    for (RingColor color : {RingColor::EAST, RingColor::SOUTH, RingColor::WEST}){
        const int MAX_GAP = STEPS / 180;
        int best_length = 0;
        int best_start = 0;
        for (int start = 0; start < STEPS; start++){
            if (ring[start] != color || ring[(start + STEPS - 1) % STEPS] == color){
                continue;
            }
            int length = 1;
            for (int c = 1, gap = 0; c < STEPS && gap <= MAX_GAP; c++){
                if (ring[(start + c) % STEPS] == color){
                    length = c + 1;
                    gap = 0;
                }else{
                    gap++;
                }
            }
            if (length > best_length){
                best_length = length;
                best_start = start;
            }
        }
        if (best_length < PART * 0.94 || best_length > PART * 1.08){
            continue;
        }
        const double middle = (best_start + (best_length - 1) / 2.0) * STEP;
        const double point = color == RingColor::EAST ? PI / 2 : color == RingColor::SOUTH ? PI : 3 * PI / 2;
        norths.emplace_back(wrap_to_circle(middle - point));
    }
    if (norths.size() < 2){
        return -1;
    }

    double sum = 0;
    for (double north : norths){
        const double diff = angle_between(norths[0], north);
        if (std::abs(diff) > 0.05){
            return -1;
        }
        sum += diff;
    }
    return wrap_to_circle(norths[0] + sum / (double)norths.size());
}

double DirectionDetector::get_current_direction(VideoStream& stream, const ImageViewRGB32& screen) const{
    return get_current_direction(stream.logger(), screen);
}
double DirectionDetector::get_current_direction(Logger& logger, const ImageViewRGB32& screen) const{
    std::pair<double, double> north_location = locate_north(logger, screen);
    if (north_location.first == 0 && north_location.second == 0){ // unable to locate north
        const double direction = direction_from_ring(screen);
        if (direction >= 0){
            logger.log("The N symbol is covered. The rest of the ring around the minimap tells where north is.");
        }
        return direction;
    }
    double direction = std::atan2(north_location.first, north_location.second);  // swap x and y to use north-clockwise convention
    // std::cout << std::to_string(direction) << std::endl;
    direction = (direction < 0) ? (direction + 2 * PI) : direction; // change (-pi, pi] to [0, 2pi)
    // std::cout << "current_direction: " << std::to_string(direction) << std::endl;
    return direction;
}

// return true if the given direction is pointing north
bool is_pointing_north(double direction){
    return (direction < 0.1 && direction >= 0.0) || (direction <= 2 * PI && direction > 2 * PI - 0.1);
}

// return true if current_direction is pointing north
// if the above applies, the minimap might be locked. but we will need is_minimap_definitely_locked() to confirm.
bool DirectionDetector::is_minimap_possibly_locked(double current_direction) const{
    return is_pointing_north(current_direction);
}

// - push the joystick to change its position. if still pointing North, then we know it's locked.
bool DirectionDetector::is_minimap_definitely_locked(VideoStream& stream, ProControllerContext& context, double current_direction) const {
    bool pointing_north = is_pointing_north(current_direction);
    if (!pointing_north){
        return false;
    }
    pbf_move_right_joystick(context, {-1, 0}, 800ms, 160ms);
    context.wait_for_all_requests();
    double new_direction = get_current_direction(stream, stream.video().snapshot());

    return is_pointing_north(new_direction);
}

void DirectionDetector::change_direction(
    const ProgramInfo& info,
    VideoStream& stream,
    ProControllerContext& context,
    double direction,
    bool throw_if_fail
) const{
    size_t i = 0;
    size_t MAX_ATTEMPTS = 20;
    bool is_minimap_definitely_unlocked = false;
    double scale_factor = 640;
    double push_magnitude_scale_factor = 1;
    while (i < MAX_ATTEMPTS){ // 10 attempts to move the direction to the target
        context.wait_for_all_requests();
        VideoSnapshot screen = stream.video().snapshot();
        double current = get_current_direction(stream, screen);
        if (current < 0){
            if (throw_if_fail){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "change_direction(): Unable to detect current direction.",
                    stream
                );
            }else{
                stream.log("change_direction(): Unable to detect current direction.");
            }
        }
        double target = std::fmod(direction, (2 * PI));

        // try to find the shortest path around the circle
        double diff = target - current;
        if(diff > PI){
            diff -= (2 * PI);
        }
        if(diff <= -PI){
            diff += (2 * PI);
        }
        double abs_diff = std::abs(diff);
        stream.log("current direction: " +  std::to_string(current));
        stream.log("target: " +  std::to_string(target) + ", diff: " + std::to_string(diff));

        if (!is_minimap_definitely_unlocked && is_minimap_possibly_locked(current)){
            stream.log("Minimap may be locked. Check if definitely locked.");
            if (is_minimap_definitely_locked(stream, context, current)){
                stream.log("Minimap locked. Try to unlock the minimap. Then try again.");
                open_map_from_overworld(info, stream, context);
                pbf_press_button(context, BUTTON_RCLICK, 160ms, 160ms);
                pbf_press_button(context, BUTTON_RCLICK, 160ms, 160ms);
                pbf_press_button(context, BUTTON_B, 160ms, 800ms);
                press_Bs_to_back_to_overworld(info, stream, context, 7);
            }else{
                stream.log("Minimap not locked. Try again");
            }
            
            is_minimap_definitely_unlocked = true;
            i = 0; // even if not locked, we reset the attempt counter since the first attempt is most impactful in terms of cursor movement
            continue;            
        }
        is_minimap_definitely_unlocked = true;

        if (abs_diff < 0.0105){
            // return when we're close enough to the target
            return;
        }        

        
        if (scale_factor > 320 && abs_diff < 0.05){
            scale_factor = 320;
        }

        if (abs_diff < 0.05){
            push_magnitude_scale_factor = 0.5;
        }

        Milliseconds push_duration = std::max(
            Milliseconds((int64_t)std::abs(diff * scale_factor)),
            64ms
        );
        int16_t push_direction = (diff > 0) ? -1 : 1;
        double push_magnitude = std::max(push_magnitude_scale_factor / (i + 1), 0.117); // push less with each iteration/attempt
        double push_x_float = std::max(std::min(push_direction * push_magnitude, +1.0), -1.0);
        stream.log(
            "push magnitude: " + std::to_string(push_x_float) +
            ", push duration: " +  std::to_string(push_duration.count()) + "ms"
        );
        pbf_move_right_joystick(context, {push_x_float, 0}, push_duration, 800ms);
        i++;
    }
    
}


//  AIPlaysAll: north from the rest of the ring is the north of the N symbol, also with a flag over that symbol.
//  `north` is where locate_north() finds the symbol on the picture as it is.
class Test_DirectionDetector_Ring : public ImageUnitTest{
public:
    Test_DirectionDetector_Ring(const std::string& image, double north)
        : ImageUnitTest("PokemonSV::DirectionDetector - north without the N - " + image, {image})
        , m_north(north)
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;
    }

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        const DirectionDetector detector;
        //  A flag of a marker over the N symbol.
        ImageRGB32 covered = images[0].copy();
        const double scale = covered.height() / 1080.0;
        const double flag_x = 0.9061 * covered.width() + 128 * scale * std::sin(m_north);
        const double flag_y = 0.8328 * covered.height() - 128 * scale * std::cos(m_north);
        for (size_t y = 0; y < covered.height(); y++){
            for (size_t x = 0; x < covered.width(); x++){
                if (std::hypot((double)x - flag_x, (double)y - flag_y) < 38 * scale){
                    covered.pixel(x, y) = 0xfffa9614;
                }
            }
        }
        const std::pair<double, double> hidden = detector.locate_north(logger, covered);
        if (hidden.first != 0 || hidden.second != 0){
            return "The N symbol is still found.";
        }
        const double direction = detector.get_current_direction(logger, covered);
        const double diff = angle_between(m_north, direction);
        logger.log("North: " + std::to_string(m_north) + ", from the ring: " + std::to_string(direction));
        if (direction < 0 || std::abs(diff) > 0.03){
            return "North is at " + std::to_string(m_north) + ", and the ring says " + std::to_string(direction) + ".";
        }

        //  Without a minimap there is no direction.
        covered.fill(0xff404040);
        return detector.get_current_direction(logger, covered) == -1;
    }

private:
    const double m_north;
};

void add_tests_DirectionDetector(UnitTestDatabase& database){
    database.add<Test_DirectionDetector_Ring>("PokemonSV/OverworldDetector/ZeroGateDay_2_True.png", 4.922);
    database.add<Test_DirectionDetector_Ring>("PokemonSV/OverworldDetector/ZeroGateDay_True.png", 0.019);
    database.add<Test_DirectionDetector_Ring>("PokemonSV/OverworldDetector/ZeroGateNight_True.png", 6.283);
    database.add<Test_DirectionDetector_Ring>("PokemonSV/OverworldDetector/ZeroGateNightBike_1_True.png", 5.006);
    database.add<Test_DirectionDetector_Ring>("PokemonSV/OverworldDetector/ZeroGateNightBike_2_True.png", 5.129);
    database.add<Test_DirectionDetector_Ring>("PokemonSV/DestinationMarkerDetector/yellow-radar-minimap-destination.png", 0.033);
}




}
}
}
