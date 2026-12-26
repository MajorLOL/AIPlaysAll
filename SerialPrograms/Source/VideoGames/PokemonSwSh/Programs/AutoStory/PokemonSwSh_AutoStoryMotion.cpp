/*  PokemonSwSh AutoStory: how the ground moves under the player
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <opencv2/imgproc.hpp>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "PokemonSwSh_AutoStoryMotion.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{


//  The ground around and below the player, as parts of the frame.
const ImageFloatBox GROUND(0.05, 0.55, 0.90, 0.35);

//  The ground is compared at a quarter of 1080p, in 3 x 2 cells.
constexpr int GROUND_WIDTH = 432;
constexpr int GROUND_HEIGHT = 95;
constexpr int CELL_COLUMNS = 3;
constexpr int CELL_ROWS = 2;
constexpr int CELL_WIDTH = GROUND_WIDTH / CELL_COLUMNS;
constexpr int CELL_HEIGHT = GROUND_HEIGHT / CELL_ROWS;
constexpr size_t CELLS = CELL_COLUMNS * CELL_ROWS;
//  The whole frame at that size.
constexpr double FRAME_WIDTH = 1920 / 4.;
constexpr double FRAME_HEIGHT = 1080 / 4.;

constexpr double MIN_FRAME_GAP_MS = 60;

double median(std::array<double, CELLS> values){
    std::sort(values.begin(), values.end());
    return (values[CELLS / 2 - 1] + values[CELLS / 2]) / 2;
}

double normalized(double degrees){
    const double ret = std::fmod(degrees, 360.);
    return ret < 0 ? ret + 360. : ret;
}


//  The walk's limits.
constexpr double MIN_RESPONSE = 0.25;
constexpr double MIN_SPEED = 0.02;
//  The player starts to walk only a moment after the stick.
constexpr double GRACE_MS = 150;
constexpr double STALL_MS = 300;
constexpr double SLIDE_MS = 400;
constexpr double SLIDE_ANGLE = 45;
//  Further off than this is no way forward.
constexpr double BACKWARD_ANGLE = 90;


}   //  namespace


struct GroundMotionReader::Data{
    cv::Mat window;
    cv::Mat previous;
    double previous_ms = 0;
};

GroundMotionReader::GroundMotionReader()
    : m_data(std::make_unique<Data>())
{
    cv::createHanningWindow(m_data->window, cv::Size(CELL_WIDTH, CELL_HEIGHT), CV_32F);
}
GroundMotionReader::~GroundMotionReader() = default;

bool GroundMotionReader::too_soon(double at_ms) const{
    return !m_data->previous.empty() && at_ms - m_data->previous_ms < MIN_FRAME_GAP_MS;
}

std::optional<GroundMotion> GroundMotionReader::read(const ImageViewRGB32& frame, double at_ms){
    if (!frame || too_soon(at_ms)){
        return std::nullopt;
    }

    const ImageViewRGB32 ground = extract_box_reference(frame, GROUND);
    if (ground.width() < CELL_COLUMNS || ground.height() < CELL_ROWS){
        return std::nullopt;
    }
    //  OpenCV only reads from it.
    const cv::Mat pixels(
        (int)ground.height(), (int)ground.width(), CV_8UC4,
        const_cast<uint32_t*>(ground.data()), ground.bytes_per_row()
    );
    cv::Mat grey;
    cv::cvtColor(pixels, grey, cv::COLOR_BGRA2GRAY);
    cv::Mat small;
    cv::resize(grey, small, cv::Size(GROUND_WIDTH, GROUND_HEIGHT), 0, 0, cv::INTER_AREA);
    cv::Mat current;
    small.convertTo(current, CV_32F);

    const cv::Mat previous = m_data->previous;
    const double gap_ms = at_ms - m_data->previous_ms;
    m_data->previous = current;
    m_data->previous_ms = at_ms;
    if (previous.empty()){
        return std::nullopt;
    }

    std::array<double, CELLS> x;
    std::array<double, CELLS> y;
    std::array<double, CELLS> length;
    std::array<double, CELLS> response;
    for (size_t c = 0; c < CELLS; c++){
        const cv::Rect cell(
            (int)(c % CELL_COLUMNS) * CELL_WIDTH, (int)(c / CELL_COLUMNS) * CELL_HEIGHT,
            CELL_WIDTH, CELL_HEIGHT
        );
        double match = 0;
        const cv::Point2d shift = cv::phaseCorrelate(previous(cell), current(cell), m_data->window, &match);
        x[c] = std::isfinite(shift.x) ? shift.x / FRAME_WIDTH : 0;
        y[c] = std::isfinite(shift.y) ? shift.y / FRAME_HEIGHT : 0;
        length[c] = std::hypot(x[c], y[c]);
        response[c] = std::isfinite(match) ? std::clamp(match, 0., 1.) : 0;
    }

    GroundMotion ret;
    ret.response = median(response);
    ret.speed = median(length) * 1000 / gap_ms;
    const double dx = median(x);
    const double dy = median(y);
    if (std::hypot(dx, dy) >= 1e-9){
        //  The ground goes down when the player goes up.
        ret.heading = normalized(std::atan2(-dx, dy) * 180 / std::numbers::pi);
    }
    return ret;
}


double angle_between(double degrees0, double degrees1){
    const double apart = normalized(degrees0 - degrees1);
    return std::min(apart, 360. - apart);
}


bool WalkMonitor::add(double at_ms, const std::optional<GroundMotion>& motion){
    if (!m_first){
        m_first = at_ms;
        m_last = at_ms;
    }
    const double gap_ms = std::max(0., at_ms - m_last);
    //  Only the time after the grace counts for standing still and sliding.
    const double counted_ms = std::max(0., at_ms - std::max(m_last, *m_first + GRACE_MS));
    m_last = at_ms;
    m_elapsed_ms = std::max(0., at_ms - *m_first);

    if (m_elapsed_ms < GRACE_MS){
        m_moved_ms += gap_ms;
        return false;
    }
    //  Not to be read (a flash, a cut): nothing is known, so nothing changes.
    if (!motion || motion->response < MIN_RESPONSE){
        return false;
    }

    if (motion->speed < MIN_SPEED){
        m_stalled_ms += counted_ms;
        return m_stall_check && m_stalled_ms >= STALL_MS;
    }
    m_stalled_ms = 0;

    double apart = 0;
    if (motion->heading && !m_free_camera){
        apart = angle_between(*motion->heading, m_heading);
        if (apart <= SLIDE_ANGLE){
            m_sliding_ms = 0;
            m_sliding = false;
        }else{
            m_sliding_ms += counted_ms;
            if (m_sliding_ms >= SLIDE_MS && !m_sliding){
                m_sliding = true;
                m_slide_heading = motion->heading;
            }
        }
    }
    m_forward = apart <= BACKWARD_ANGLE;
    if (m_forward){
        m_moved_ms += gap_ms;
    }
    return false;
}

bool WalkMonitor::finish(double duration_ms){
    if (!m_first){
        return false;
    }
    const double rest_ms = std::max(0., duration_ms - m_elapsed_ms);
    m_elapsed_ms += rest_ms;
    if (m_stalled_ms > 0){
        m_stalled_ms += rest_ms;
        return m_stall_check && m_stalled_ms >= STALL_MS;
    }
    if (m_forward){
        m_moved_ms += rest_ms;
    }
    return false;
}



}
}
}
