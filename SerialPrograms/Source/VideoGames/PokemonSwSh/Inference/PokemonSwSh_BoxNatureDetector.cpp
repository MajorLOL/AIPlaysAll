/*  Box Nature Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "PokemonSwSh_BoxNatureDetector.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

BoxNatureDetector::BoxNatureDetector(VideoOverlay& overlay)
    : m_box_atk(overlay, { 0.689, 0.198 + 1 * 0.0515, 0.084, 0.047})
    , m_box_def(overlay, { 0.689, 0.198 + 2 * 0.0515, 0.084, 0.047})
    , m_box_spatk(overlay, { 0.689, 0.198 + 3 * 0.0515, 0.084, 0.047})
    , m_box_spdef(overlay, { 0.689, 0.198 + 4 * 0.0515, 0.084, 0.047})
    , m_box_spd(overlay, { 0.689, 0.198 + 5 * 0.0515, 0.084, 0.047})
{}

NaturePlusMinus BoxNatureDetector::read(Logger& logger, const ImageViewRGB32& frame, const ImageFloatBox& box){
    //  AIPlaysAll: count the pixels that have a color: the label of the stat that the nature raises
    //  is pink and that of the one that it lowers is blue. The others are black on grey. That grey is
    //  not equally bright on every capture card, so it can't be left out by its brightness.
    const ImageViewRGB32 label = extract_box_reference(frame, box);
    size_t red = 0;
    size_t blue = 0;
    for (size_t y = 0; y < label.height(); y++){
        for (size_t x = 0; x < label.width(); x++){
            const Color color(label.pixel(x, y));
            const int r = color.red();
            const int g = color.green();
            const int b = color.blue();
            if (std::max({r, g, b}) - std::min({r, g, b}) <= 70){
                continue;
            }
            if (r > b){
                red++;
            }else{
                blue++;
            }
        }
    }

    //  The letters are 6 to 14% of the label.
    const size_t threshold = label.width() * label.height() / 50;
    if (blue > threshold && blue > red){
        return NaturePlusMinus::MINUS;
    }else if (red > threshold && red > blue){
        return NaturePlusMinus::PLUS;
    }
    return NaturePlusMinus::NEUTRAL;
}

NatureReader::Results BoxNatureDetector::read(Logger& logger, const ImageViewRGB32& frame){
    NatureReader::Results results;
    NaturePlusMinus stats[5];
    int statPlus = -1;
    int statMinus = -1;

    stats[0] = read(logger, frame, m_box_atk);
    stats[1] = read(logger, frame, m_box_def);
    stats[2] = read(logger, frame, m_box_spatk);
    stats[3] = read(logger, frame, m_box_spdef);
    stats[4] = read(logger, frame, m_box_spd);

    for (int i = 0; i < 5; i++){
        if (stats[i] == NaturePlusMinus::PLUS){
            statPlus = i;
        }else if (stats[i] == NaturePlusMinus::MINUS){
            statMinus = i;
        }
    }

    results.nature = NatureCheckerValue_helphinder_to_enum(std::make_pair(statPlus, statMinus));
    return results;
}


bool box_nature_matches(
    Logger& logger, VideoOverlay& overlay,
    const ImageViewRGB32& frame, NatureCheckerFilter filter
){
    if (filter == NatureCheckerFilter::Any){
        return true;
    }
    const NatureReader::Results nature = BoxNatureDetector(overlay).read(logger, frame);
    logger.log("Nature: " + nature.to_string());
    if (nature.nature == NatureCheckerValue::UnableToDetect){
        logger.log("The nature could not be read. It can be the right one.", COLOR_RED);
        return true;
    }
    return NatureChecker_filter_match(filter, nature.nature);
}


}
}
}

